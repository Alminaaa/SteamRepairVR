// SteamRepairVR - Hand crank.

#include "RepairCrank.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"
#include "RepairableBase.h"

ARepairCrank::ARepairCrank()
{
	// Default look: 3 x 30 x 3 cm bar (cube mesh from ARepairPart).
	PartMesh->SetRelativeScale3D(FVector(0.03f, 0.3f, 0.03f));

	// Rotation centre at one end of the bar (cube -Y face = -50 units).
	AttachPoint->SetRelativeLocation(FVector(0.f, -50.f, 0.f));
}

void ARepairCrank::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVRMode();
	Super::EndPlay(EndPlayReason);
}

void ARepairCrank::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);
	SeatedRelativeTransform = GetRootComponent()->GetRelativeTransform();
	SeatedPivotLocal = AttachPoint
		? GetActorTransform().InverseTransformPosition(AttachPoint->GetComponentLocation())
		: FVector::ZeroVector;
	CrankAngle = 0.f;
}

static FVector CrankLocalAxis(ECrankTurnAxis Axis)
{
	switch (Axis)
	{
	case ECrankTurnAxis::PartX: return FVector::ForwardVector;
	case ECrankTurnAxis::PartY: return FVector::RightVector;
	default: return FVector::UpVector;
	}
}

FVector ARepairCrank::GetTurnAxisWorld() const
{
	if (TurnAxis == ECrankTurnAxis::SlotZ || !IsMounted())
	{
		return CurrentSlot ? CurrentSlot->GetUpVector() : GetActorUpVector();
	}
	// The axis does not move while turning around itself.
	return GetActorTransform().TransformVectorNoScale(CrankLocalAxis(TurnAxis)).GetSafeNormal();
}

FVector ARepairCrank::GetPivotWorld() const
{
	if (TurnAxis == ECrankTurnAxis::SlotZ || !IsMounted())
	{
		return CurrentSlot ? CurrentSlot->GetComponentLocation() : GetActorLocation();
	}
	return GetActorTransform().TransformPosition(SeatedPivotLocal);
}

void ARepairCrank::UpdateVisual()
{
	if (!IsMounted())
	{
		return;
	}
	const float Rad = FMath::DegreesToRadians(CrankAngle);

	if (TurnAxis == ECrankTurnAxis::SlotZ)
	{
		// Rotate around the slot's Z axis, around the slot centre (AttachPoint).
		SetActorRelativeTransform(SeatedRelativeTransform * FTransform(FQuat(FVector::UpVector, Rad)));
		return;
	}

	// Rotate around the crank's own local axis, through the AttachPoint (like a key).
	const FQuat Q(CrankLocalAxis(TurnAxis), Rad);
	const FTransform LocalSpin(Q, SeatedPivotLocal - Q.RotateVector(SeatedPivotLocal));
	SetActorRelativeTransform(LocalSpin * SeatedRelativeTransform);
}

bool ARepairCrank::CanGrab_Implementation(URepairHandComponent* Hand)
{
	// Mounted: can always be held (it does not come off).
	return IsMounted() ? !IsHeld() : Super::CanGrab_Implementation(Hand);
}

void ARepairCrank::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleGrab_Implementation(Hand);
		return;
	}

	// Mounted crank: stays in place, the hand just holds it.
	HoldingHand = Hand;
	bHasBeenHandled = true;
	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		StartVRMode();
		return;
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, TEXT("[Crank] held - turn with the mouse wheel, click again to let go"));
	}
}

void ARepairCrank::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleRelease_Implementation(Hand);
		return;
	}
	StopVRMode();
	HoldingHand = nullptr;
}

void ARepairCrank::ApplyRotation_Implementation(float DeltaDegrees)
{
	TurnBy(DeltaDegrees);
}

void ARepairCrank::TurnBy(float DeltaDegrees)
{
	if (!IsMounted())
	{
		return;
	}

	CrankAngle = FMath::Fmod(CrankAngle + DeltaDegrees, 360.f);
	UpdateVisual();

	if (ARepairableBase* Base = FindOwningRepairable())
	{
		Base->HandleCrankInput(DeltaDegrees);
	}
}

// ------------------------------------------------------------
// VR: angle of the hand around the crank axis
// ------------------------------------------------------------
void ARepairCrank::StartVRMode()
{
	// Wrist twist: use the hand axis that is most perpendicular to the crank axis.
	if (bTurnByWristTwist && HoldingHand && CurrentSlot)
	{
		const FVector Axis = GetTurnAxisWorld();
		const FVector HandAxes[3] = { HoldingHand->GetForwardVector(), HoldingHand->GetRightVector(), HoldingHand->GetUpVector() };
		float BestDot = 2.f;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float Dot = FMath::Abs(FVector::DotProduct(HandAxes[Index], Axis));
			if (Dot < BestDot)
			{
				BestDot = Dot;
				TwistHandAxis = Index;
			}
		}
	}
	bHasHandReference = GetHandReference(PrevHandReference);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(VRTimer, this, &ARepairCrank::VRUpdate, VRUpdateInterval, true);
	}
}

void ARepairCrank::StopVRMode()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bHasHandReference = false;
}

bool ARepairCrank::GetHandReference(FVector& OutRef) const
{
	if (!HoldingHand || !CurrentSlot)
	{
		return false;
	}
	const FVector Pivot = GetPivotWorld();
	const FVector Axis = GetTurnAxisWorld();

	if (bTurnByWristTwist)
	{
		// Key: the hand's own rotation around the crank axis.
		const FVector HandAxis = TwistHandAxis == 0 ? HoldingHand->GetForwardVector()
			: TwistHandAxis == 1 ? HoldingHand->GetRightVector()
			: HoldingHand->GetUpVector();
		OutRef = FVector::VectorPlaneProject(HandAxis, Axis);
		if (OutRef.SizeSquared() < 0.01f)
		{
			return false;
		}
		return OutRef.Normalize();
	}

	// Crank: the hand's position around the axis (hand moves in a circle).
	OutRef = FVector::VectorPlaneProject(HoldingHand->GetComponentLocation() - Pivot, Axis);
	// Too close to the axis: the angle is not reliable.
	if (OutRef.SizeSquared() < 4.f)
	{
		return false;
	}
	return OutRef.Normalize();
}

void ARepairCrank::VRUpdate()
{
	if (!HoldingHand || !CurrentSlot)
	{
		StopVRMode();
		return;
	}

	// Hand too far: let go of the crank.
	if (FVector::Dist(HoldingHand->GetComponentLocation(), GetPivotWorld()) > VRReleaseDistance)
	{
		HoldingHand->Release(); // -> HandleRelease -> StopVRMode
		return;
	}

	FVector CurrentRef;
	if (!GetHandReference(CurrentRef))
	{
		return;
	}
	if (!bHasHandReference)
	{
		PrevHandReference = CurrentRef;
		bHasHandReference = true;
		return;
	}

	const FVector Axis = GetTurnAxisWorld();
	const float SignedRad = FMath::Atan2(
		FVector::DotProduct(FVector::CrossProduct(PrevHandReference, CurrentRef), Axis),
		FVector::DotProduct(PrevHandReference, CurrentRef));
	PrevHandReference = CurrentRef;

	const float Degrees = FMath::RadiansToDegrees(SignedRad);
	if (FMath::Abs(Degrees) > 0.1f)
	{
		const float AngleBefore = CrankAngle;
		TurnBy(Degrees);

		// Haptic tick while it really turns (a valve at its stop does not tick).
		if (HapticStepDegrees > 0.f && !FMath::IsNearlyEqual(AngleBefore, CrankAngle) && HoldingHand)
		{
			HapticTurnAccum += FMath::Abs(Degrees);
			if (HapticTurnAccum >= HapticStepDegrees)
			{
				HapticTurnAccum = FMath::Fmod(HapticTurnAccum, HapticStepDegrees);
				HoldingHand->PlayHaptic(0.25f);
			}
		}
	}
}
