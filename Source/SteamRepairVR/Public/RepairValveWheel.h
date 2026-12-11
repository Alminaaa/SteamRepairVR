// SteamRepairVR - Valve wheel (open / close a flow by turning).
//
// A crank that only turns between "closed" (0) and "open" (OpenDegrees). It stays where it
// is left. Grab it AND turn it: grabbing alone does nothing.
//   - Turned all the way open  -> the machine's SetValveOpen(true)
//   - Turned all the way back  -> SetValveOpen(false)
// The machine (RepairMachine) runs only while the valve is open AND it is repaired:
// a broken machine gives nothing; repairing it with the valve open starts it.
// Use ActivateWhileRunning on the machine for the water Niagara.
//
// Direction: by default the positive turn input opens it (FP: mouse wheel UP, the same
// direction that tightens a screw). Tick bInvertOpenDirection if it opens the wrong way.
// VR: bTurnByWristTwist is on by default (twist the wrist like a tap).
// Setup like any crank: AttachPoint = centre of the wheel, TurnAxis = the wheel's axis.

#pragma once

#include "CoreMinimal.h"
#include "RepairCrank.h"
#include "RepairValveWheel.generated.h"

class USoundBase;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairValveWheel : public ARepairCrank
{
	GENERATED_BODY()

public:
	ARepairValveWheel();

	/** How far it must be turned to open (and back to close), degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve", meta = (ClampMin = "10.0", ClampMax = "720.0"))
	float OpenDegrees = 90.f;

	/**
	 * Turn around the centre of the wheel mesh (its bounds), around its thinnest side.
	 * Use this when the mesh pivot is not in the middle of the wheel. Overrides AttachPoint / TurnAxis
	 * for the turning only (the AttachPoint is still used to snap). Untick to set them by hand.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve")
	bool bAutoCenterWheel = true;

	/** Opens the wrong way? Tick this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve")
	bool bInvertOpenDirection = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve|Audio")
	TArray<TObjectPtr<USoundBase>> OpenSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve|Audio")
	TArray<TObjectPtr<USoundBase>> CloseSounds;

	/** 0 = closed ... OpenDegrees = open. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Valve|State")
	float ValveAngle = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Valve|State")
	bool bOpen = false;

	virtual void SnapToSlot(URepairSlotComponent* Slot) override;

protected:
	virtual void TurnBy(float DeltaDegrees) override;

private:
	void SetOpen(bool bNewOpen);
	void AutoCenterWheel();
};
