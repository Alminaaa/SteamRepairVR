// SteamRepairVR - Hand crank.
//
// A crank mounted in a slot of a repairable object. Grabbing a mounted crank does not
// remove it, the hand just holds it; rotation input turns it around the slot's Z axis
// and is forwarded to the object (HandleCrankInput). Machines use it to run.
// When not mounted it is a normal part that can be carried around.
//
// FP: look at the crank, left click (hold) -> mouse wheel to turn -> left click (let go).
// VR: grip the crank and move the hand in a circle around its axis (bTurnByWristTwist off),
//     or twist the wrist like turning a key (bTurnByWristTwist on). The crank is released
//     if the hand moves too far. Hand tracking runs on a timer ONLY while held in VR.
// Key-like crank: point the slot's Z axis along the handle's own length and turn on
// bTurnByWristTwist.
// Default look: 30 cm bar, the AttachPoint (rotation centre) at one end.
// TurnAxis picks the rotation axis: SlotZ = the crank slot's Z axis (old behaviour),
// PartX / PartY / PartZ = the crank's own local axis (red / green / blue arrow in the
// crank Blueprint), always through the AttachPoint. The slot rotation does not matter then.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairCrank.generated.h"

UENUM(BlueprintType)
enum class ECrankTurnAxis : uint8
{
	SlotZ UMETA(DisplayName = "Slot Z (blue arrow of the slot)"),
	PartX UMETA(DisplayName = "Part X (red arrow of the crank)"),
	PartY UMETA(DisplayName = "Part Y (green arrow of the crank)"),
	PartZ UMETA(DisplayName = "Part Z (blue arrow of the crank)")
};

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairCrank : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairCrank();

	/** Total crank angle (degrees). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Crank|State")
	float CrankAngle = 0.f;

	UFUNCTION(BlueprintPure, Category = "Repair|Crank")
	bool IsMounted() const { return CurrentSlot != nullptr; }

	/** Axis the crank turns around (always through the AttachPoint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank")
	ECrankTurnAxis TurnAxis = ECrankTurnAxis::SlotZ;

	/** VR hand tracking interval (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** VR: turn by twisting the wrist around the axis (like a key) instead of moving the hand in a circle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	bool bTurnByWristTwist = false;

	/** VR: a small vibration every this many degrees turned (0 = off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR", meta = (ClampMin = "0.0"))
	float HapticStepDegrees = 30.f;

	/** The crank is released when the hand is this far from its centre (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	float VRReleaseDistance = 45.f;

	// ---------- ARepairPart / IRepairInteractable ----------
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;

protected:
	/** Turning centre in actor space (AttachPoint at the moment of seating). Subclasses may move it. */
	FVector SeatedPivotLocal = FVector::ZeroVector;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void UpdateVisual();
	/** Turn input (FP wheel or VR hand). Subclasses (valve wheel) change what it does. */
	virtual void TurnBy(float DeltaDegrees);

private:

	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	bool GetHandReference(FVector& OutRef) const;
	FVector GetTurnAxisWorld() const;
	FVector GetPivotWorld() const;

	FTransform SeatedRelativeTransform = FTransform::Identity;
	FTimerHandle VRTimer;
	FVector PrevHandReference = FVector::ZeroVector;
	bool bHasHandReference = false;
	float HapticTurnAccum = 0.f;
	/** Wrist twist: which hand axis is used as the reference (0 = forward, 1 = right, 2 = up). */
	int32 TwistHandAxis = 1;
};
