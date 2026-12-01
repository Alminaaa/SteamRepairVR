// SteamRepairVR - Driver tool (screwdriver AND wrench: same mechanic, different ToolTag).
//
// A held tool with a slot on its tip (TipSlot): a screw / bolt sticks there.
// Screwdriver: ToolTag = Tool.Screwdriver. Wrench: ToolTag = Tool.Wrench (different mesh).
// A tool only drives fasteners whose RequiredToolTag matches its ToolTag.
//
// Touch mechanic (no turning):
//   - REMOVE: the empty tip touches a tight screw -> it pops out and sticks to the tip.
//     The player takes it from the tip by hand (or drops it into the bucket).
//   - PUT BACK: the player brings the screw by hand to the hole -> it snaps in loose.
//   - FIX: the tip touches the loose screw -> it sinks in (tight).
//   After a touch the tool must move away from that hole before it acts on it again.
//   A screw on the tip is never driven into a hole by the tool (take it by hand first).
//   bRemoveOnTouch = false brings back "touch + turn the tool" for removing.
//
// FP debug use:
//   Hold the tool in the RIGHT hand. Look at a screw, press E.
//
// VR use (held by a Proximity hand):
//   Just touch the screw with the tip (any angle). Checks run on a timer only while held.
//
// Tool axis = mesh +Z, the tip is at the +Z end.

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

	/** Touching a tight screw removes it at once. Off: it must be turned (TwistDegreesToAct / VRRemoveAngle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bRemoveOnTouch = true;

	/** (Only with Remove On Touch off) twist that pops a tight screw out (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver", meta = (ClampMin = "0.1"))
	float TwistDegreesToAct = 1.f;

	/** Empty tip picks up FREE screws (desk / bucket) by touch / E. Off: screws go back by hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bPickUpFreeScrews = false;

	/** FP: when engaged, snap the tool onto the screw and hold it there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bSnapToTargetWhenEngaged = true;

	// ---------- VR settings ----------

	/** VR check interval (seconds). Runs only while held in VR. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** Engage when the tip is this close to the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VREngageDistance = 6.f;

	/** Disengage when the tip is this far from the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRDisengageDistance = 10.f;

	/** (Only with Remove On Touch off) VR: turning the tool this much after engaging removes a tight screw. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR", meta = (ClampMin = "1.0"))
	float VRRemoveAngle = 20.f;

	/** Require the tool to point into the hole (old behaviour). Off = any angle works. */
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

	/** Engage with a specific hole. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	bool TryEngageSlot(URepairSlotComponent* Slot);

	UFUNCTION(BlueprintCallable, Category = "Repair|Driver")
	void Disengage();

	/** Rotation input (any direction removes a tight screw). */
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
	void RemoveEngagedScrew();
	void Message(const FString& Text, const FColor& Color = FColor::White) const;

	// --- VR ---
	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	FVector GetToolAxis() const;
	FVector GetTipTargetPoint(const URepairSlotComponent* Slot) const;
	bool GetTwistReference(FVector& OutRef) const;
	bool TryVRMagnet();

	/** Twist collected since engaging (degrees, any direction). */
	float TwistProgress = 0.f;
	/** Tool rotation at the moment it engaged (VR remove check). */
	FQuat EngageRotation = FQuat::Identity;

	bool bVRMode = false;
	FTimerHandle VRTimer;
	FVector PrevTwistReference = FVector::ZeroVector;
	bool bHasTwistReference = false;

	/** The hole we just left: do not re-engage until the tip moves away from it. */
	TWeakObjectPtr<URepairSlotComponent> CooldownSlot;
};
