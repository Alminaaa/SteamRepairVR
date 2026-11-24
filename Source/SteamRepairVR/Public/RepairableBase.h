// SteamRepairVR - The object to repair (flashlight, music box, ...).
//
// Derives from RepairPart: it can be held, inspected and placed on the workbench slot.
//
// Job: walks its own slots and the slots of every part attached to them
// (cover -> screws ...) and answers "is it repaired?".
// Recalculated only when something is attached or detached (no Tick).
//
// New object: create a Blueprint child (or use RepairMachine for objects that do
// something when cranked / activated), set a mesh, add slots, give start-up parts
// with InitialPartClass.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairableBase.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRepairStateChangedSignature, bool, bRepaired);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairableBase : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairableBase();

	/** Print the repair state and the missing items on screen when it changes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Debug")
	bool bDebugRepairState = true;

	/** Is it repaired right now? */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	bool bIsRepaired = false;

	/** Fired when the repair state changes. */
	UPROPERTY(BlueprintAssignable, Category = "Repair")
	FRepairStateChangedSignature RepairStateChanged;

	/** Recalculates the repair state. Fires events if it changed. */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	bool EvaluateRepairState();

	/** Everything missing / wrong ("Slot_Cog: broken part" ...). Empty when repaired. */
	UFUNCTION(BlueprintPure, Category = "Repair")
	TArray<FString> GetRepairProblems() const;

	/** All slots of this object and of the parts attached to it (whole chain). */
	UFUNCTION(BlueprintPure, Category = "Repair")
	TArray<URepairSlotComponent*> GetAllSlotsInAssembly() const;

	/** This object plus every part attached to it (whole chain). */
	UFUNCTION(BlueprintPure, Category = "Repair")
	TArray<AActor*> GetAllActorsInAssembly() const;

	virtual void NotifyAssemblyChanged() override;

	/** A crank (RepairCrank) on this object was turned. Machines override this. */
	virtual void HandleCrankInput(float DeltaDegrees);

	/** A one-shot control (RepairValve, button) on this object was used. Machines override this. */
	virtual void HandleActivate();

	/** The repairable object can always be picked up (also from the workbench). */
	virtual FString GetLockReason() const override { return FString(); }

	/** On the workbench: physics off but full collision (parts placed on it do not fall through). */
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;

protected:
	virtual void BeginPlay() override;

	/** For C++ children (machines): the state changed. Call Super. */
	virtual void HandleRepairStateChanged(bool bRepaired);

	/** For Blueprint children: the state changed. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair", meta = (DisplayName = "Receive Repair State Changed"))
	void ReceiveRepairStateChanged(bool bRepaired);

	/** For Blueprint children: a crank was turned. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair", meta = (DisplayName = "Receive Crank Input"))
	void ReceiveCrankInput(float DeltaDegrees);

	/** For Blueprint children: a one-shot control was used. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair", meta = (DisplayName = "Receive Activate"))
	void ReceiveActivate();

private:
	static void GatherSlotsRecursive(const AActor* Actor, TArray<URepairSlotComponent*>& OutSlots, TSet<const AActor*>& Visited);

	bool bHasEvaluatedOnce = false;
};
