// SteamRepairVR - Base class for everything that can be attached and detached.
//
// Layout:
//   PartMesh (root, physics simulated mesh)
//     +- AttachPoint (the point that lands on a slot; MOVE it, never rotate it)
//
// New part: create a Blueprint child, swap the mesh, set PartID / FitTag and move
// AttachPoint to the right spot. Add RepairSlot components if other parts should
// attach to this part.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "RepairInteractable.h"
#include "RepairPart.generated.h"

class UStaticMeshComponent;
class UPrimitiveComponent;
class UMaterialInterface;
class USoundBase;
class URepairSlotComponent;
class URepairHandComponent;
class ARepairableBase;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairPart : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairPart();

	// ---------- Components ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<UStaticMeshComponent> PartMesh;

	/** The point that lands on a slot. Only move it, do not rotate it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<USceneComponent> AttachPoint;

	// ---------- Settings ----------

	/** Identity of this part. Compared with the slot's CorrectPartID (is it the right part?). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair")
	FGameplayTag PartID;

	/** Physical fit tag. If it equals the slot's AcceptedFitTag the part SNAPS (even if it is the wrong part). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair")
	FGameplayTag FitTag;

	/** Broken? A broken part in a slot keeps the object unrepaired. Only broken parts are destroyed by the trash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bIsBroken = false;

	/** Material used while broken (rust, darker metal...). Same mesh, only the material changes. Empty = look does not change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<UMaterialInterface> BrokenMaterial;

	/** Needs oil (springs, cogs)? Unoiled, it keeps the object unrepaired. Oil it with the oiler (installed or removed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Oil")
	bool bNeedsOil = false;

	/** Seconds of oil dripping needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oil", meta = (ClampMin = "0.1", EditCondition = "bNeedsOil"))
	float OilRequiredSeconds = 1.5f;

	/** Played when the part is fully oiled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oil")
	TArray<TObjectPtr<USoundBase>> OiledSounds;

	/** Fastener (screw, bolt, pin)? A part with a fastener in one of its own slots cannot be removed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bIsFastener = false;

	/** Fixed part (cage, frame): can be held but stays in its slot (keeps its collision) and never blocks other slots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair")
	bool bCannotBeRemoved = false;

	/** Radius used to look for slots when released (cm). Must be bigger than the slot snap radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair", meta = (ClampMin = "1.0"))
	float SlotSearchRadius = 30.f;

	/** Print the slot search result on screen when released (testing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Debug")
	bool bDebugSlotSearch = true;

	// ---------- Audio (one random entry is played) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Audio")
	TArray<TObjectPtr<USoundBase>> PickupSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Audio")
	TArray<TObjectPtr<USoundBase>> SnapSounds;

	// ---------- State (read only) ----------

	/** Slot this part currently sits in (empty if free). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	TObjectPtr<URepairSlotComponent> CurrentSlot;

	/** Hand currently holding this part (empty if not held). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	TObjectPtr<URepairHandComponent> HoldingHand;

	/** Has the player ever picked this up? (the hatch only accepts handled items) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	bool bHasBeenHandled = false;

	/** Oil received so far (seconds). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	float OilProgress = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	bool bIsOiled = false;

	UFUNCTION(BlueprintPure, Category = "Repair")
	bool IsHeld() const { return HoldingHand != nullptr; }

	/** True if the part does not need oil or is already oiled. */
	UFUNCTION(BlueprintPure, Category = "Repair|Oil")
	bool IsOilOK() const { return !bNeedsOil || bIsOiled; }

	/** Called by the oiler while it drips on this part. Returns true when it just became oiled. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Oil")
	bool AddOil(float Seconds);

	/** Change the broken state (material is updated too). */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	void SetBroken(bool bNewBroken);

	/** Why this part cannot be grabbed right now (empty = it can). */
	UFUNCTION(BlueprintPure, Category = "Repair")
	virtual FString GetLockReason() const;

	/** The repairable object this part is (indirectly) attached to. Empty if free. */
	UFUNCTION(BlueprintPure, Category = "Repair")
	ARepairableBase* FindOwningRepairable() const;

	/** Is there a fastener (screw / bolt / pin) in one of this part's own slots? */
	UFUNCTION(BlueprintPure, Category = "Repair")
	bool HasFastenerAttached() const;

	/**
	 * Called on release: finds the best free slot nearby.
	 * ExtraRadius: tolerance added to every slot's snap radius (the hand's SnapAssist).
	 */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	URepairSlotComponent* FindBestSlot(float ExtraRadius = 0.f) const;

	/** Detach from everything and move to a location as a free physics part. */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	void TeleportPartTo(const FVector& Location);

	/** Every part sitting in this part's own slots is detached and teleported near Location. */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	void ReleaseAttachedPartsTo(const FVector& Location);

	/** Destroys this part and every part attached to it (tools are sent home instead). */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	void DestroyWithAttachedParts();

	/**
	 * Is the part "fully installed" in its slot? Always true for normal parts.
	 * The screw overrides it with "fully tightened".
	 */
	virtual bool IsInstalledCorrectly() const { return true; }

	/**
	 * While this part sits in a slot, does it block the sibling slots that list that slot
	 * in "Blocked By Slots"? Always true for normal parts. The hinged lid: only while closed.
	 */
	virtual bool BlocksSlotAccess() const { return !bCannotBeRemoved; }

	/**
	 * Can the part land on this slot when released by hand? (used by FindBestSlot)
	 * Default: every slot except tool tips. The screw inverts this.
	 */
	virtual bool CanUseSlot(const URepairSlotComponent* Slot) const;

	/** Extra snap distance for this slot when released by hand (cm). The screw uses it for holes. */
	virtual float GetExtraSnapRadius(const URepairSlotComponent* Slot) const { return 0.f; }

	/** Called when the part was spawned pre-installed in a slot at game start (screw: starts tight). */
	virtual void InitializeAsPreinstalled() {}

	/** Called by the slot: places the part on the slot. Do not call directly, use Slot->AttachPart. */
	virtual void SnapToSlot(URepairSlotComponent* Slot);

	/** Called by the slot when the part leaves it. */
	void ClearSlot() { CurrentSlot = nullptr; }

	/** Called by the slot after a player-made snap. */
	void PlaySnapSound() const;

	/**
	 * Something changed in the slots of this part or of a part below it.
	 * Default: forwards the news to the parent part. RepairableBase recalculates its repair state.
	 */
	virtual void NotifyAssemblyChanged();

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Makes the part a free physics object. */
	void MakeFree();

	/**
	 * Extra meshes added in the Blueprint (not PartMesh) follow the part's state: in a slot or
	 * in a hand they stop pushing physics bodies (QueryOnly), free they get their own collision
	 * back. Without this, e.g. the scale's top plate meshes kicked the scale body: it spun and flew.
	 */
	void SetExtraPhysicsCollision(bool bPhysics);

public:
	/** This component's collision is managed by someone else (e.g. the scale needle): never restore it. */
	void ExcludeExtraBody(UPrimitiveComponent* Prim);

protected:

	/** After a release that did not snap: hand the part over to a trash it was dropped into. */
	virtual void HandleDroppedFree();

	void ApplyBrokenVisual();

private:
	void CollectExtraBodies();
	TArray<TWeakObjectPtr<UPrimitiveComponent>> ExtraBodies;
	TArray<TEnumAsByte<ECollisionEnabled::Type>> ExtraOriginalCollision;
	bool bExtraBodiesCollected = false;

protected:
};
