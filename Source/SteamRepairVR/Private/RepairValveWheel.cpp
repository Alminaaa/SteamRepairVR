// SteamRepairVR - Valve wheel.

#include "RepairValveWheel.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "RepairAudio.h"
#include "RepairHandComponent.h"
#include "RepairMachine.h"

ARepairValveWheel::ARepairValveWheel()
{
	// Default look: a flat 12 cm square "wheel", rotation centre in its middle.
	PartMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.03f));
	AttachPoint->SetRelativeLocation(FVector::ZeroVector);

	// A tap is turned with the wrist.
	bTurnByWristTwist = true;
}

void ARepairValveWheel::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);
	ValveAngle = 0.f;
	bOpen = false;

	if (bAutoCenterWheel)
	{
		AutoCenterWheel();
	}
}

void ARepairValveWheel::AutoCenterWheel()
{
	const UStaticMesh* WheelMesh = PartMesh ? PartMesh->GetStaticMesh() : nullptr;
	if (!WheelMesh)
	{
		return;
	}

	// PartMesh is the root, so mesh space = actor space. Centre of the bounds = turning point.
	const FBox LocalBox = WheelMesh->GetBoundingBox();
	const FVector Extent = LocalBox.GetExtent() * GetActorScale3D().GetAbs();

	// Thinnest side of the wheel = the axis it turns around.
	int32 ThinAxis = 0;
	if (Extent.Y < Extent[ThinAxis]) { ThinAxis = 1; }
	if (Extent.Z < Extent[ThinAxis]) { ThinAxis = 2; }

	TurnAxis = ThinAxis == 0 ? ECrankTurnAxis::PartX : ThinAxis == 1 ? ECrankTurnAxis::PartY : ECrankTurnAxis::PartZ;
	SeatedPivotLocal = LocalBox.GetCenter();
}

void ARepairValveWheel::TurnBy(float DeltaDegrees)
{
	if (!IsMounted())
	{
		return;
	}

	const float Dir = bInvertOpenDirection ? -1.f : 1.f;
	const float NewAngle = FMath::Clamp(ValveAngle + DeltaDegrees * Dir, 0.f, OpenDegrees);
	if (FMath::IsNearlyEqual(NewAngle, ValveAngle))
	{
		return; // at a stop
	}
	ValveAngle = NewAngle;

	// Visual: the crank turns the wheel by CrankAngle.
	CrankAngle = ValveAngle * Dir;
	UpdateVisual();

	// Small margin so it does not flicker right at the stop.
	if (!bOpen && ValveAngle >= OpenDegrees - 1.f)
	{
		SetOpen(true);
	}
	else if (bOpen && ValveAngle <= 1.f)
	{
		SetOpen(false);
	}
}

void ARepairValveWheel::SetOpen(bool bNewOpen)
{
	bOpen = bNewOpen;
	RepairAudio::PlayRandomAt(this, bOpen ? OpenSounds : CloseSounds, GetActorLocation());
	if (HoldingHand)
	{
		HoldingHand->PlayHaptic(0.8f); // end stop
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan,
			FString::Printf(TEXT("[Valve] %s"), bOpen ? TEXT("open") : TEXT("closed")));
	}

	if (ARepairMachine* Machine = Cast<ARepairMachine>(FindOwningRepairable()))
	{
		Machine->SetValveOpen(bOpen);
	}
}
