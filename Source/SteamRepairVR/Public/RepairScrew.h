// SteamRepairVR - Screw / bolt (any fastener that is driven by a tool).
//
// States:
//   Free     : on the desk / in the bucket / in a hand. Can be grabbed.
//   On tool  : on the tool tip. Can be taken by hand, or dropped into the bucket.
//   In hole  : in a screw slot. CANNOT be grabbed by hand, only removed with the tool.
//              One twist of the tool takes it out / puts it in fully tight
//              (see RepairScrewdriver::TwistDegreesToAct).
//
// A screw released by hand only lands on a tool tip; it never goes into a hole by hand.
// RequiredToolTag decides which tool drives it (screw: Tool.Screwdriver, bolt: Tool.Wrench).
// Orientation: the screw's +Z (head) follows the slot's +Z, the body goes into the hole.
// A screw hole slot's Z axis must point OUT of the surface.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairScrew.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrew : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairScrew();

	/** Tool needed to drive this fastener (Tool.Screwdriver / Tool.Wrench). Empty = any tool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw")
	FGameplayTag RequiredToolTag;

	/** Visual spin of a tight screw (full turns). The tool needs only one twist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "1"))
	int32 RequiredTurns = 1;

	/** How far the head sticks out when loose (cm). Visual only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "0.0"))
	float LooseRaiseDistance = 1.5f;

	/** Length of the screw (cm). Decides where the tool tip waits when inserting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "0.0"))
	float ScrewLength = 4.f;

	/** Played on every completed turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screw|Audio")
	TArray<TObjectPtr<USoundBase>> TurnSounds;

	/** Played when fully tightened. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screw|Audio")
	TArray<TObjectPtr<USoundBase>> TightSounds;

	/** Current rotation while in a hole (degrees). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Screw|State")
	float TurnDegrees = 0.f;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	float GetMaxDegrees() const { return RequiredTurns * 360.f; }

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsInHole() const;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsOnTool() const;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsTight() const { return IsInHole() && TurnDegrees >= GetMaxDegrees() - KINDA_SMALL_NUMBER; }

	/** Completed full turns (0..RequiredTurns). */
	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	int32 GetCompletedTurns() const { return FMath::FloorToInt((TurnDegrees + 0.5f) / 360.f); }

	/** Can a tool with this tag drive this fastener? */
	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool CanBeDrivenBy(const FGameplayTag& ToolTag) const
	{
		return !RequiredToolTag.IsValid() || !ToolTag.IsValid() || ToolTag.MatchesTagExact(RequiredToolTag);
	}

	/** Set the rotation while in a hole (visual + repair state are updated). */
	void SetTurnDegrees(float NewDegrees, bool bSilent = false);

	// ---------- ARepairPart ----------
	virtual bool IsInstalledCorrectly() const override { return IsTight(); }
	virtual FString GetLockReason() const override;
	virtual bool CanUseSlot(const URepairSlotComponent* Slot) const override;
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;
	virtual void InitializeAsPreinstalled() override;

protected:
	virtual void HandleDroppedFree() override;

private:
	void UpdateVisual();

	/** Relative transform at the moment the screw snapped (no rotation, no raise). */
	FTransform SeatedRelativeTransform = FTransform::Identity;
};
