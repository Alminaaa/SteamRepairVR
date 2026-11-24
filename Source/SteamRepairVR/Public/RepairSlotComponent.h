// SteamRepairVR - Attach point for parts (slot).
//
// A sphere component: drawn as an orange sphere in the editor, the sphere radius is
// the snap distance ("Sphere Radius"). Invisible in game, no collision, no cost.
// It is only queried when a part is released.
//
// Add as many as you like to any actor (repairable object, cover, another part).
// The actor that owns the slot must use the RepairPart collision object type.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "GameplayTagContainer.h"
#include "RepairSlotComponent.generated.h"

class ARepairPart;
class URepairSlotComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRepairSlotChangedSignature, URepairSlotComponent*, Slot, ARepairPart*, Part);

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent), hidecategories = (Collision, Physics, Navigation, HLOD, Lighting, Cooking))
class STEAMREPAIRVR_API URepairSlotComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	URepairSlotComponent();

	// ---------- Settings ----------

	/** Which parts physically fit here (must equal the part's FitTag). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	FGameplayTag AcceptedFitTag;

	/** The CORRECT part for this slot (repair check). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	FGameplayTag CorrectPartID;

	/** Must this slot hold the correct part for the object to count as repaired? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	bool bIsRequired = true;

	/**
	 * While ANY of these slots is occupied, this slot cannot be used (no attach, no detach).
	 * Write the NAMES of slot components on the same actor. Example: the cover slot "Slot_Cover".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	TArray<FName> BlockedBySlots;

	/** Part that is already installed here when the game starts (e.g. a broken cog). Empty = starts empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Slot")
	TSubclassOf<ARepairPart> InitialPartClass;

	/**
	 * Is this a tool tip slot? (set by the tool, do not change by hand)
	 * A tool tip ignores FitTag and only accepts screws that this tool can drive.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Slot")
	bool bIsToolTip = false;

	/** Tool tip only: the tool tag of the owner tool. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Slot")
	FGameplayTag ToolTipToolTag;

	/** Print attach / detach messages on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot|Debug")
	bool bDebugMessages = true;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair Slot|State")
	TObjectPtr<ARepairPart> CurrentPart;

	// ---------- Events ----------

	/** A part was attached. */
	UPROPERTY(BlueprintAssignable, Category = "Repair Slot")
	FRepairSlotChangedSignature PartAttached;

	/** A part was detached. */
	UPROPERTY(BlueprintAssignable, Category = "Repair Slot")
	FRepairSlotChangedSignature PartDetached;

	// ---------- Functions ----------

	/** Snap distance = sphere radius. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	float GetSnapRadius() const { return GetUnscaledSphereRadius(); }

	/** Is the slot free, unlocked, and does the part physically fit? */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool CanAccept(const ARepairPart* Part) const;

	/** Is one of the BlockedBySlots occupied? Writes the first blocker's name into OutBlocker. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsBlockedBy(FName& OutBlocker) const;

	bool IsBlocked() const { FName Unused; return IsBlockedBy(Unused); }

	/** Is the attached part correct, not broken and fully installed (screw tightened)? */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsCorrect() const;

	/** Short text describing the problem (repair report). Empty if fine. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	FString GetProblemText() const;

	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsOccupied() const { return CurrentPart != nullptr; }

	/** Attach the part with every check. True on success. */
	UFUNCTION(BlueprintCallable, Category = "Repair Slot")
	bool AttachPart(ARepairPart* Part);

	/** Attach while skipping lock and fit checks (start-up parts). Still fails if occupied. */
	bool ForceAttachPart(ARepairPart* Part);

	/** Detach the current part from the slot (does not move the part). */
	UFUNCTION(BlueprintCallable, Category = "Repair Slot")
	void DetachPart();

protected:
	virtual void BeginPlay() override;

private:
	void FinishAttach(ARepairPart* Part);
	void NotifyOwnerAssemblyChanged() const;
};
