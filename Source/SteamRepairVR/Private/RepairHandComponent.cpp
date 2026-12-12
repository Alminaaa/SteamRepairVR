// SteamRepairVR - Hand.

#include "RepairHandComponent.h"

#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Haptics/HapticFeedbackEffect_Base.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairInteractable.h"
#include "RepairPart.h"

URepairHandComponent::URepairHandComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UHapticFeedbackEffect_Base> HapticFinder(TEXT("/Game/XRFramework/Haptics/GrabHapticEffect.GrabHapticEffect"));
	if (HapticFinder.Succeeded())
	{
		HapticEffect = HapticFinder.Object;
	}
}

// ------------------------------------------------------------
// Haptics
// ------------------------------------------------------------
static APlayerController* GetHandPlayerController(const USceneComponent* Hand)
{
	const APawn* Pawn = Hand ? Cast<APawn>(Hand->GetOwner()) : nullptr;
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

void URepairHandComponent::PlayHaptic(float Scale, bool bLoop)
{
	if (!bHapticsEnabled || GrabMode != ERepairGrabMode::Proximity || !HapticEffect || Scale <= 0.f)
	{
		return;
	}
	if (APlayerController* PC = GetHandPlayerController(this))
	{
		PC->PlayHapticEffect(HapticEffect, HapticHand, FMath::Clamp(Scale * HapticStrength, 0.f, 5.f), bLoop);
	}
}

void URepairHandComponent::StopHaptic()
{
	if (GrabMode != ERepairGrabMode::Proximity)
	{
		return;
	}
	if (APlayerController* PC = GetHandPlayerController(this))
	{
		PC->StopHapticEffect(HapticHand);
	}
}

void URepairHandComponent::BeginPlay()
{
	Super::BeginPlay();
	InitialRelativeRotation = GetRelativeRotation();
}

// ------------------------------------------------------------
// Grab / release
// ------------------------------------------------------------
bool URepairHandComponent::TryGrab()
{
	if (IsHolding())
	{
		return false;
	}

	AActor* Target = FindTarget();
	if (!Target)
	{
		return false;
	}

	// If the other hand holds it, that hand forgets it (hand-to-hand transfer).
	if (AActor* OwnerActor = GetOwner())
	{
		TInlineComponentArray<URepairHandComponent*> Hands(OwnerActor);
		for (URepairHandComponent* OtherHand : Hands)
		{
			if (OtherHand && OtherHand != this && OtherHand->HeldActor == Target)
			{
				OtherHand->ForgetHeld();
			}
		}
	}

	HeldActor = Target;
	IRepairInteractable::Execute_HandleGrab(Target, this);
	PlayHaptic(GrabHapticScale);
	return true;
}

void URepairHandComponent::Release()
{
	if (!IsHolding())
	{
		HeldActor = nullptr;
		return;
	}

	AActor* Released = HeldActor;
	HeldActor = nullptr;
	IRepairInteractable::Execute_HandleRelease(Released, this);

	// Undo the inspect rotation (the object is no longer attached).
	SetRelativeRotation(InitialRelativeRotation);
}

void URepairHandComponent::ToggleGrab()
{
	if (IsHolding())
	{
		Release();
	}
	else
	{
		TryGrab();
	}
}

void URepairHandComponent::RotateHeld(FRotator DeltaRotation)
{
	if (IsHolding())
	{
		AddLocalRotation(DeltaRotation);
	}
}

void URepairHandComponent::ApplyRotationToHeld(float DeltaDegrees)
{
	if (IsHolding())
	{
		IRepairInteractable::Execute_ApplyRotation(HeldActor, DeltaDegrees);
	}
}

void URepairHandComponent::UseHeld(bool bPressed)
{
	if (IsHolding())
	{
		IRepairInteractable::Execute_HandleUse(HeldActor, bPressed);
	}
}

// ------------------------------------------------------------
// Target search
// ------------------------------------------------------------
bool URepairHandComponent::IsGrabbable(AActor* Actor) const
{
	return IsValid(Actor)
		&& Actor->Implements<URepairInteractable>()
		&& IRepairInteractable::Execute_CanGrab(Actor, const_cast<URepairHandComponent*>(this));
}

void URepairHandComponent::GatherOtherHandsHeldActors(TArray<AActor*>& OutActors) const
{
	if (AActor* OwnerActor = GetOwner())
	{
		TInlineComponentArray<URepairHandComponent*> Hands(OwnerActor);
		for (URepairHandComponent* Hand : Hands)
		{
			if (Hand && Hand->IsHolding())
			{
				OutActors.Add(Hand->HeldActor);
			}
		}
	}
}

void URepairHandComponent::GetAimRay(FVector& OutStart, FVector& OutDirection) const
{
	const USceneComponent* Origin = TraceOrigin ? TraceOrigin.Get() : this;
	OutStart = Origin->GetComponentLocation();
	OutDirection = Origin->GetForwardVector();
}

AActor* URepairHandComponent::FindTarget() const
{
	return GrabMode == ERepairGrabMode::Trace ? FindTargetByTrace() : FindTargetByProximity();
}

AActor* URepairHandComponent::FindTargetByTrace() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FVector Start, Direction;
	GetAimRay(Start, Direction);
	const FVector End = Start + Direction * TraceDistance;

	// Ignore ourselves and held objects (in FP the other hand's object must not block the ray).
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairHandTrace), false, GetOwner());
	TArray<AActor*> HeldActors;
	GatherOtherHandsHeldActors(HeldActors);
	Params.AddIgnoredActors(HeldActors);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Interact, Params);

	if (bDrawDebug)
	{
		DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, 1.f, 0, 0.5f);
	}

	AActor* HitActor = bHit ? Hit.GetActor() : nullptr;
	if (IsGrabbable(HitActor))
	{
		return HitActor;
	}

	// Looking at a locked part: show why.
	if (const ARepairPart* LockedPart = Cast<ARepairPart>(HitActor))
	{
		const FString Reason = LockedPart->GetLockReason();
		if (!Reason.IsEmpty() && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red,
				FString::Printf(TEXT("[%s] locked: %s"), *LockedPart->GetName(), *Reason));
		}
	}
	return nullptr;
}

AActor* URepairHandComponent::FindTargetByProximity() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const FVector HandLocation = GetComponentLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairHandProximity), false, GetOwner());
	World->OverlapMultiByObjectType(
		Overlaps,
		HandLocation,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart),
		FCollisionShape::MakeSphere(GrabRadius),
		Params);

	if (bDrawDebug)
	{
		DrawDebugSphere(World, HandLocation, GrabRadius, 12, FColor::Yellow, false, 1.f);
	}

	// Pick the object whose touched component is closest to the hand.
	AActor* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Candidate = Result.GetActor();
		if (Candidate == HeldActor || !IsGrabbable(Candidate))
		{
			continue;
		}

		const UPrimitiveComponent* Comp = Result.GetComponent();
		FVector ClosestPoint = Candidate->GetActorLocation();
		if (Comp)
		{
			FVector PointOnBody;
			if (Comp->GetClosestPointOnCollision(HandLocation, PointOnBody) >= 0.f)
			{
				ClosestPoint = PointOnBody;
			}
		}
		const float DistSq = FVector::DistSquared(HandLocation, ClosestPoint);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}
