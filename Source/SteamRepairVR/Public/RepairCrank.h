// SteamRepairVR - Hand crank.
//
// A crank mounted in a slot of a repairable object. Grabbing a mounted crank does not
// remove it, the hand just holds it; rotation input turns it around the slot's Z axis
// and is forwarded to the object (HandleCrankInput). Machines use it to run.
// When not mounted it is a normal part that can be carried around.
//
// FP: look at the crank, left click (hold) -> mouse wheel to turn -> left click (let go).
// VR: grip the crank and move the hand in a circle around its axis. The crank is released
//     if the hand moves too far. Hand tracking runs on a timer ONLY while held in VR.
// Default look: 30 cm bar, the AttachPoint (rotation centre) at one end.
// The crank slot's Z axis is the rotation axis (should point out of the object's side).

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairCrank.generated.h"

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

	/** VR hand tracking interval (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	float VRUpdateInterval = 1.f / 45.f;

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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateVisual();
	void TurnBy(float DeltaDegrees);

	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	bool GetHandReference(FVector& OutRef) const;

	FTransform SeatedRelativeTransform = FTransform::Identity;
	FTimerHandle VRTimer;
	FVector PrevHandReference = FVector::ZeroVector;
	bool bHasHandReference = false;
};
