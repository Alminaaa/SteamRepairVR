// SteamRepairVR - Hinged lid (a cover that never comes off).
//
// Sits in a slot like any part, usually held shut by screws. When all of its screws are
// removed the player can swing it open around the hinge, but it stays attached.
//   - While CLOSED it blocks the slots that list its slot in "Blocked By Slots"
//     (e.g. Slot_Mechanism is blocked by Slot_Lid). Opened past OpenThreshold, it does not.
//   - The object only counts as repaired when the lid is closed (and its screws are tight).
//   - Screws can only lock it while it is closed.
//
// Setup in the lid Blueprint:
//   AttachPoint = a point ON the hinge line (it is the rotation centre).
//   Hinge Axis  = the lid's own axis that runs along the hinge (red / green / blue arrow).
//   Invert Open Direction if it opens the wrong way (into the box).
//
// VR: hold the lid and move the hand around the hinge (timer only while held).
// FP: grab it (left click), mouse wheel DOWN opens, UP closes, click again to let go.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairHingedLid.generated.h"

UENUM(BlueprintType)
enum class ELidHingeAxis : uint8
{
	PartX UMETA(DisplayName = "Part X (red arrow)"),
	PartY UMETA(DisplayName = "Part Y (green arrow)"),
	PartZ UMETA(DisplayName = "Part Z (blue arrow)")
};

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairHingedLid : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairHingedLid();

	// ---------- Settings ----------

	/** The lid's own axis that runs along the hinge. The lid turns around it through the AttachPoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid")
	ELidHingeAxis HingeAxis = ELidHingeAxis::PartY;

	/** Opens the wrong way (into the object)? Tick this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid")
	bool bInvertOpenDirection = false;

	/** Fully open angle (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid", meta = (ClampMin = "10.0", ClampMax = "180.0"))
	float MaxOpenAngle = 100.f;

	/** Released below this angle -> it closes fully. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid")
	float SnapClosedAngle = 10.f;

	/** Above this angle the parts behind the lid can be reached. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid")
	float OpenThreshold = 30.f;

	/** FP: lid degrees per mouse wheel degree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid")
	float FPWheelScale = 0.33f;

	/** VR: hand tracking interval while held (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** VR: the hand lets go when it is this far from the hinge (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid|VR")
	float VRReleaseDistance = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid|Audio")
	TArray<TObjectPtr<USoundBase>> OpenSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lid|Audio")
	TArray<TObjectPtr<USoundBase>> CloseSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Lid|State")
	float OpenAngle = 0.f;

	UFUNCTION(BlueprintPure, Category = "Repair|Lid")
	bool IsClosed() const { return OpenAngle <= 0.5f; }

	UFUNCTION(BlueprintPure, Category = "Repair|Lid")
	bool IsOpen() const { return OpenAngle >= OpenThreshold; }

	UFUNCTION(BlueprintCallable, Category = "Repair|Lid")
	void SetOpenAngle(float NewAngle);

	// ---------- ARepairPart ----------
	virtual FString GetLockReason() const override;
	virtual bool IsInstalledCorrectly() const override { return IsClosed(); }
	virtual bool BlocksSlotAccess() const override { return !IsOpen(); }
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool IsMounted() const { return CurrentSlot != nullptr; }
	FVector GetLocalAxis() const;
	FVector GetHingeAxisWorld() const;
	FVector GetPivotWorld() const;
	bool GetHandReference(FVector& OutRef) const;
	void StopVR();
	void VRUpdate();

	FTransform SeatedRelativeTransform = FTransform::Identity;
	FVector SeatedPivotLocal = FVector::ZeroVector;

	FTimerHandle VRTimer;
	FVector PrevHandRef = FVector::ZeroVector;
	bool bHasHandRef = false;
	bool bWasOpen = false;
};
