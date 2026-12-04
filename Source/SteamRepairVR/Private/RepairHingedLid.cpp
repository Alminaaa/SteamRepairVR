// SteamRepairVR - Hinged lid.

#include "RepairHingedLid.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairAudio.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"

ARepairHingedLid::ARepairHingedLid()
{
}

void ARepairHingedLid::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVR();
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------
// Seating / geometry
// ------------------------------------------------------------
void ARepairHingedLid::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);
	SeatedRelativeTransform = GetRootComponent()->GetRelativeTransform();
	SeatedPivotLocal = AttachPoint
		? GetActorTransform().InverseTransformPosition(AttachPoint->GetComponentLocation())
		: FVector::ZeroVector;
	OpenAngle = 0.f;
	bWasOpen = false;
}

FVector ARepairHingedLid::GetLocalAxis() const
{
	switch (HingeAxis)
	{
	case ELidHingeAxis::PartX: return FVector::ForwardVector;
	case ELidHingeAxis::PartZ: return FVector::UpVector;
	default: return FVector::RightVector;
	}
}

FVector ARepairHingedLid::GetHingeAxisWorld() const
{
	// The hinge axis does not move while the lid turns around it.
	return GetActorTransform().TransformVectorNoScale(GetLocalAxis()).GetSafeNormal();
}

FVector ARepairHingedLid::GetPivotWorld() const
{
	return GetActorTransform().TransformPosition(SeatedPivotLocal);
}

void ARepairHingedLid::SetOpenAngle(float NewAngle)
{
	if (!IsMounted())
	{
		return;
	}

	const bool bWasClosed = IsClosed();
	OpenAngle = FMath::Clamp(NewAngle, 0.f, MaxOpenAngle);

	// Turn around the hinge axis through the AttachPoint.
	const float Sign = bInvertOpenDirection ? -1.f : 1.f;
	const FQuat Q(GetLocalAxis(), Sign * FMath::DegreesToRadians(OpenAngle));
	const FTransform LocalSpin(Q, SeatedPivotLocal - Q.RotateVector(SeatedPivotLocal));
	SetActorRelativeTransform(LocalSpin * SeatedRelativeTransform);

	const bool bNowOpen = IsOpen();
	if (bNowOpen != bWasOpen)
	{
		bWasOpen = bNowOpen;
		if (bNowOpen)
		{
			RepairAudio::PlayRandomAt(this, OpenSounds, GetActorLocation());
		}
	}

	if (bWasClosed != IsClosed())
	{
		if (IsClosed())
		{
			RepairAudio::PlayRandomAt(this, CloseSounds, GetActorLocation());
		}
		NotifyAssemblyChanged(); // the object re-checks its repair state (lid must be closed)
	}
}

// ------------------------------------------------------------
// Locks
// ------------------------------------------------------------
FString ARepairHingedLid::GetLockReason() const
{
	if (!IsMounted())
	{
		return Super::GetLockReason();
	}

	FName Blocker;
	if (CurrentSlot->IsBlockedBy(Blocker))
	{
		return FString::Printf(TEXT("blocked while %s is attached"), *Blocker.ToString());
	}

	// Screws only hold the lid shut while it is closed.
	if (IsClosed() && HasFastenerAttached())
	{
		return TEXT("remove its screws first");
	}
	return FString();
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
bool ARepairHingedLid::CanGrab_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		return Super::CanGrab_Implementation(Hand);
	}
	return !IsHeld() && GetLockReason().IsEmpty();
}

void ARepairHingedLid::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleGrab_Implementation(Hand);
		return;
	}

	// Mounted: the lid stays on its hinge, the hand only swings it.
	HoldingHand = Hand;
	bHasBeenHandled = true;

	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		bHasHandRef = GetHandReference(PrevHandRef);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(VRTimer, this, &ARepairHingedLid::VRUpdate, VRUpdateInterval, true);
		}
	}
	else if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan,
			FString::Printf(TEXT("[%s] held - wheel DOWN to open, UP to close, click to let go"), *GetName()));
	}
}

void ARepairHingedLid::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleRelease_Implementation(Hand);
		return;
	}

	StopVR();
	HoldingHand = nullptr;

	// Almost closed -> close fully.
	if (OpenAngle < SnapClosedAngle)
	{
		SetOpenAngle(0.f);
	}
}

void ARepairHingedLid::ApplyRotation_Implementation(float DeltaDegrees)
{
	if (IsMounted() && HoldingHand)
	{
		// FP wheel: down (negative) opens.
		SetOpenAngle(OpenAngle - DeltaDegrees * FPWheelScale);
	}
}

// ------------------------------------------------------------
// VR hand tracking
// ------------------------------------------------------------
void ARepairHingedLid::StopVR()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bHasHandRef = false;
}

bool ARepairHingedLid::GetHandReference(FVector& OutRef) const
{
	if (!HoldingHand)
	{
		return false;
	}
	OutRef = FVector::VectorPlaneProject(HoldingHand->GetComponentLocation() - GetPivotWorld(), GetHingeAxisWorld());
	// Too close to the hinge: the angle is not reliable.
	if (OutRef.SizeSquared() < 4.f)
	{
		return false;
	}
	return OutRef.Normalize();
}

void ARepairHingedLid::VRUpdate()
{
	if (!HoldingHand || !IsMounted())
	{
		StopVR();
		return;
	}

	if (FVector::Dist(HoldingHand->GetComponentLocation(), GetPivotWorld()) > VRReleaseDistance)
	{
		HoldingHand->Release(); // -> HandleRelease -> StopVR
		return;
	}

	FVector CurrentRef;
	if (!GetHandReference(CurrentRef))
	{
		return;
	}
	if (!bHasHandRef)
	{
		PrevHandRef = CurrentRef;
		bHasHandRef = true;
		return;
	}

	const FVector Axis = GetHingeAxisWorld();
	const float SignedRad = FMath::Atan2(
		FVector::DotProduct(FVector::CrossProduct(PrevHandRef, CurrentRef), Axis),
		FVector::DotProduct(PrevHandRef, CurrentRef));
	PrevHandRef = CurrentRef;

	const float Sign = bInvertOpenDirection ? -1.f : 1.f;
	const float Degrees = FMath::RadiansToDegrees(SignedRad) * Sign;
	if (FMath::Abs(Degrees) > 0.1f)
	{
		SetOpenAngle(OpenAngle + Degrees);
	}
}
