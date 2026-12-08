// SteamRepairVR - Order hatch (part of the wall in front of the desk).
//
// The door is hinged at the BOTTOM. Grab it near the top (handle) and pull it down
// towards yourself to open it. It stays at the angle you leave it.
// Orders appear inside on the shelf (ItemSpawnPoint). To hand an item back: put it
// inside and CLOSE the door. The day manager listens to HatchClosed.
//
// Orientation: the actor's +X (red arrow) must point TOWARDS THE PLAYER.
//
// HINGE: a separate marker. Put the "Hinge" component on the hinge line (bottom edge of the
// door) and point its GREEN arrow (Y) along that line. Moving it does NOT move the door.
// The door (DoorPivot + Door + Handle) stays exactly where it is placed in the Blueprint;
// the code swings it around the Hinge. DoorPivot may be moved / rotated freely now.
//
//   VR : hold the door and move the hand down / towards you (timer only while held).
//   FP : grab the door (left click) and use the mouse wheel (down = open, up = close).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairHatch.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USoundBase;
class URepairHandComponent;
class ARepairableBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRepairHatchSignature);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairHatch : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairHatch();

	// ---------- Components ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<USceneComponent> Root;

	/** Shelf inside the hatch where orders appear. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<UStaticMeshComponent> Shelf;

	/** Hinge line: the door swings around this component's Y axis (green arrow). Does not move the door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<USceneComponent> Hinge;

	/** The moving door frame (Door + Handle are under it). Its Blueprint pose = closed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<USceneComponent> DoorPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<UStaticMeshComponent> Door;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<UStaticMeshComponent> Handle;

	/** Where a new order is spawned. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<USceneComponent> ItemSpawnPoint;

	/** Items inside this box when the door closes are handed in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Hatch")
	TObjectPtr<UBoxComponent> InsideVolume;

	// ---------- Settings ----------

	/** Fully open angle (degrees). 90 = door lies flat towards the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch", meta = (ClampMin = "10.0", ClampMax = "120.0"))
	float MaxOpenAngle = 90.f;

	/** Released below this angle -> closes fully. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch")
	float SnapClosedAngle = 10.f;

	/** Counts as "open" above this angle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch")
	float OpenThreshold = 20.f;

	/** FP: degrees of door movement per wheel degree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch")
	float FPWheelScale = 0.33f;

	/** VR: hand tracking interval while held (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch")
	float VRUpdateInterval = 1.f / 45.f;

	/** VR: the hand lets go when it moves this far from the handle (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch")
	float VRReleaseDistance = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch|Audio")
	TArray<TObjectPtr<USoundBase>> OpenSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Hatch|Audio")
	TArray<TObjectPtr<USoundBase>> CloseSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Hatch|State")
	float OpenAngle = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Hatch|State")
	bool bIsOpen = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Hatch|State")
	TObjectPtr<URepairHandComponent> HoldingHand;

	// ---------- Events ----------

	UPROPERTY(BlueprintAssignable, Category = "Repair|Hatch")
	FRepairHatchSignature HatchOpened;

	UPROPERTY(BlueprintAssignable, Category = "Repair|Hatch")
	FRepairHatchSignature HatchClosed;

	// ---------- Functions ----------

	UFUNCTION(BlueprintPure, Category = "Repair|Hatch")
	bool IsClosed() const { return !bIsOpen; }

	UFUNCTION(BlueprintCallable, Category = "Repair|Hatch")
	void SetOpenAngle(float NewAngle);

	/** Spawn an order on the shelf. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Hatch")
	ARepairableBase* SpawnItem(TSubclassOf<ARepairableBase> ItemClass);

	/** Repairable objects inside the hatch that the player has handled (ready to hand in). */
	UFUNCTION(BlueprintPure, Category = "Repair|Hatch")
	TArray<ARepairableBase*> GetDeliverableItems() const;

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	float GetHandAngle() const;
	void VRUpdate();

	void CaptureClosedPose();

	FTimerHandle VRTimer;
	float GrabAngleOffset = 0.f;

	/** DoorPivot pose in the Blueprint (closed), relative to Root. */
	FTransform DoorClosedPose = FTransform::Identity;
	bool bClosedPoseCaptured = false;
};
