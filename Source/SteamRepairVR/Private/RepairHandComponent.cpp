// SteamRepairVR - El

#include "RepairHandComponent.h"

#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "RepairCollision.h"
#include "RepairInteractable.h"
#include "RepairPart.h"

URepairHandComponent::URepairHandComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void URepairHandComponent::BeginPlay()
{
	Super::BeginPlay();
	InitialRelativeRotation = GetRelativeRotation();
}

// ------------------------------------------------------------
// Tutma / bırakma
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

	// Obje diğer eldeyse, o el onu bırakmadan unutsun (el değiştirme).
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

	// İnceleme sırasında döndürülen eli eski haline getir (obje artık bağlı değil).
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
// Hedef bulma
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

	// Kendimizi ve ellerde tutulan objeleri yok say (FP'de diğer eldeki obje ışını kesmesin).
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

	// Kilitli bir parçaya baktıysak sebebini göster.
	if (const ARepairPart* LockedPart = Cast<ARepairPart>(HitActor))
	{
		const FString Reason = LockedPart->GetLockReason();
		if (!Reason.IsEmpty() && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red,
				FString::Printf(TEXT("[%s] kilitli: %s"), *LockedPart->GetName(), *Reason));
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

	AActor* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Candidate = Result.GetActor();
		if (Candidate == HeldActor || !IsGrabbable(Candidate))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(HandLocation, Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}
