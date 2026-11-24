// SteamRepairVR - Driver tool (screwdriver AND wrench: same mechanic, different ToolTag).
//
// A held tool with a slot on its tip (TipSlot): a screw / bolt sticks there.
// Screwdriver: ToolTag = Tool.Screwdriver. Wrench: ToolTag = Tool.Wrench (different mesh).
// A tool only drives fasteners whose RequiredToolTag matches its ToolTag.
//
// FP debug use:
//   Hold the tool in the RIGHT hand. Look at a screw (or an empty hole), press E -> engage.
//   Mouse wheel DOWN = loosen (remove), UP = tighten (insert). Press E again -> disengage.
//   Empty tip + look at a free screw (desk / bucket) + E -> the screw sticks to the tip.
//
// VR use (held by a Proximity hand):
//   The tool stays in the hand. Bring the tip to a screw / hole with the axis aligned ->
//   engages automatically. Twisting the wrist around the tool axis turns the screw
//   (ratchet). Moving away / tilting disengages. Empty tip touching a free screw -> picks it.
//   These checks only run on a timer WHILE the tool is held in VR (no Tick).
//
// Rules:
//   - Empty tip on a screw in a hole: remove. When done the screw sticks to the tip.
//   - Screw on tip + empty hole: insert. After one turn it enters the hole, the rest tightens.
//   - Ratchet: the first turn direction after engaging is locked, the other direction is ignored.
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

	/** First rotation needed to lock the ratchet direction (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	float DirectionLockDegrees = 15.f;

	/** FP: when engaged, snap the tool onto the screw and hold it there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver")
	bool bSnapToTargetWhenEngaged = true;

	// ---------- VR settings ----------

	/** VR check interval (seconds). Runs only while held in VR. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** Engage when the tip is this close to the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VREngageDistance = 3.f;

	/** Disengage when the tip is this far from the target (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRDisengageDistance = 6.f;

	/** Axis alignment needed to engage (1 = perfectly straight). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VREngageAlignment = 0.85f;

	/** Disengage when the alignment drops below this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRDisengageAlignment = 0.6f;

	/** Empty tip picks a free screw within this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Driver|VR")
	float VRMagnetDistance = 3.f;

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

	/** Rotation input. Positive = tighten (clockwise), negative = loosen. */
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

	/** 0 = not locked yet, +1 = tighten, -1 = loosen. */
	int32 LockedDirection = 0;
	float DirectionAccumulator = 0.f;

	/** First turn collected while inserting the tip screw. */
	float PendingInsertDegrees = 0.f;

	bool bVRMode = false;
	FTimerHandle VRTimer;
	FVector PrevTwistReference = FVector::ZeroVector;
	bool bHasTwistReference = false;

	/** The hole we just left: do not re-engage until the tip moves away from it. */
	TWeakObjectPtr<URepairSlotComponent> CooldownSlot;
};
