// SteamRepairVR - Driver tool (screwdriver AND wrench: same mechanic, different ToolTag).
//
// A held tool with a slot on its tip (TipSlot): a screw / bolt sticks there.
// Screwdriver: ToolTag = Tool.Screwdriver. Wrench: ToolTag = Tool.Wrench (different mesh).
// A tool only drives fasteners whose RequiredToolTag matches its ToolTag.
//
// Simple mechanic: ONE twist is enough (TwistDegreesToAct, default 90 degrees).
// Twisting back and forth does not cancel: each direction is counted on its own.
//   - Empty tip on a screw in a hole + one twist counter-clockwise: the screw comes out and
//     sticks to the tip. The player takes it from the tip by hand (or drops it in the bucket).
//   - Empty tip on a LOOSE screw (placed by hand) + one twist clockwise: tightened.
//   - Screw on the tip + empty hole + one twist clockwise: the screw goes in, fully tight.
//
// FP debug use:
//   Hold the tool in the RIGHT hand. Look at a screw (or an empty hole), press E -> engage.
//   One mouse wheel notch DOWN = remove, UP = insert. Press E again -> disengage.
//   Empty tip + look at a free screw (desk / bucket) + E -> the screw sticks to the tip.
//
// VR use (held by a Proximity hand):
//   The tool stays in the hand. Bring the tip to a screw / hole (any angle) -> engages
//   automatically. One wrist twist around the tool's own axis does the job.
//   Trigger = engage the closest screw / hole near the tip (and tells the distance if none).
//   Moving away / tilting disengages. Empty tip touching a free screw -> picks it.
//   These checks only run on a timer WHILE the tool is held in VR (no Tick).
//
// Tool axis = from the mesh pivot towards the TipSlot (works with any mesh orientation).
// bAutoOrientTip turns the TipSlot so a screw on the tip has its head towards the handle.

#pragma once

#include "CoreMinimal.h"
#include "RepairTool.h"
#include "RepairScrewdriver.generated.h"

class ARepairScrew;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrewdriver : public ARepairTool
{
	GENERATED_BODY()

public:
	ARepairScrewdriver();

	/** Slot on the tip. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Driver")
	TObjectPtr<URepairSlotComponent> TipSlot;

	/** FP: search radius around the aimed point for a screw / hole (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	float EngageSearchRadius = 10.f;

	/** One twist of this many degrees removes / inserts the screw. Lower = easier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver", meta = (ClampMin = "5.0"))
	float TwistDegreesToAct = 90.f;

	/** FP: when engaged, snap the tool onto the screw and hold it there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bSnapToTargetWhenEngaged = true;

	/**
	 * Wrench: the tool swings AROUND THE BOLT (the bolt's axis), not around its own axis.
	 * The turn is measured from the handle direction (pivot -> TipSlot) around the bolt axis.
	 * The TipSlot keeps the rotation set in the Blueprint (auto orient is skipped):
	 * point its blue arrow the way the bolt sticks out of the jaw.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bWrenchStyle = false;

	/** On start, turn the TipSlot so its Z points back to the handle (screw head towards the handle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bAutoOrientTip = true;

	/** Screw on the tip still upside down? Tick this to turn it 180 degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bFlipTipScrew = false;

	/** VR: twist steps smaller than this per update are ignored (hand shake), degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRTwistDeadZone = 0.2f;

	// ---------- VR settings ----------

	/** VR check interval (seconds). Runs only while held in VR. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** Engage when the tip is this close to the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VREngageDistance = 5.f;

	/** Disengage when the tip is this far from the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRDisengageDistance = 9.f;

	/** Require the tool to point into the hole to engage / stay engaged. Off = any angle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	bool bVRRequireAlignment = false;

	/** Axis alignment needed to engage when Require Alignment is on (1 = perfectly straight). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VREngageAlignment = 0.7f;

	/** Disengage when the alignment drops below this (only when Require Alignment is on). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRDisengageAlignment = 0.45f;

	/** Empty tip picks a free screw within this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRMagnetDistance = 5.f;

	/** VR: a small vibration every this many degrees of twist (0 = off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR", meta = (ClampMin = "0.0"))
	float HapticStepDegrees = 20.f;

	// ---------- Audio ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|Audio")
	TArray<TObjectPtr<USoundBase>> EngageSounds;

	// ---------- State ----------

	/** Screw hole the tool is engaged with (empty if none). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Driver|State")
	TObjectPtr<URepairSlotComponent> EngagedSlot;

	UFUNCTION(BlueprintPure, Category = "Repair|Driver")
	bool IsEngaged() const { return EngagedSlot != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Repair|Driver")
	ARepairScrew* GetTipScrew() const;

	/** FP: engage with the screw / hole the hand is aiming at. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	bool TryEngageFromAim();
	bool TryEngageNearTip();
	FVector GetTwistAxis() const;

	/** Engage with a specific hole. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	bool TryEngageSlot(URepairSlotComponent* Slot);

	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	void Disengage();

	/** Rotation input. Positive = tighten / insert (clockwise), negative = remove. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	void ApplyTurn(float DeltaDegrees);

	/** Release the screw on the tip (used by the bucket). Returns the released screw. */
	ARepairScrew* ReleaseTipScrew();

	// ---------- IRepairInteractable ----------
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;
	virtual void HandleUse_Implementation(bool bPressed) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PrepareForReturnHome() override;

private:
	bool IsValidTarget(const URepairSlotComponent* Slot) const;
	void AlignToEngagedSlot();
	void ReturnToHand();
	void Message(const FString& Text, const FColor& Color = FColor::White) const;

	// --- VR ---
	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	FVector GetToolAxis() const;
	FVector GetTipTargetPoint(const URepairSlotComponent* Slot) const;
	bool GetTwistReference(FVector& OutRef) const;
	bool TryVRMagnet();

	/** Twist collected since engaging, per direction (degrees). */
	float ClockwiseTwist = 0.f;
	float CounterClockwiseTwist = 0.f;
	float HapticTwistAccum = 0.f;

	bool bVRMode = false;
	FTimerHandle VRTimer;
	FVector PrevTwistReference = FVector::ZeroVector;
	bool bHasTwistReference = false;

	/** Tool axis (pivot -> tip) in mesh space, measured at BeginPlay. */
	FVector ToolAxisLocal = FVector::UpVector;

	/** The hole we just left: do not re-engage until the tip moves away from it. */
	TWeakObjectPtr<URepairSlotComponent> CooldownSlot;
};
