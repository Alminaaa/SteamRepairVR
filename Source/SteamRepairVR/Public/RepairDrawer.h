// SteamRepairVR - Drawer (pulled with one hand).
//
// The Slider (drawer box + handle) moves along the actor's +X axis (towards the player)
// between 0 and MaxPullDistance. It stays where it is left.
// Orientation: the actor's +X (red arrow) must point TOWARDS THE PLAYER.
//
//   VR : hold the handle and pull (timer only while held).
//   FP : grab the drawer (left click) and use the mouse wheel (down = open, up = close).
//
// Spare parts of the day (from the day plan) appear at SpareSpawnPoint, attached to the
// drawer (they move with it, no physics until picked up). They are dropped onto the
// drawer's inner floor (found with a trace on the drawer mesh), not left in the air.
// VR: the drawer is only grabbed near its Handle, so the parts inside are easy to take.
// Note: other items dropped into the drawer are carried by physics only; very fast pulls
// can leave them behind.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairDrawer.generated.h"

class UStaticMeshComponent;
class USoundBase;
class URepairHandComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairDrawer : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairDrawer();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Drawer")
	TObjectPtr<USceneComponent> Root;

	/** Everything under this moves with the drawer. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Drawer")
	TObjectPtr<USceneComponent> Slider;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Drawer")
	TObjectPtr<UStaticMeshComponent> DrawerMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Drawer")
	TObjectPtr<UStaticMeshComponent> Handle;

	/** Spare parts appear around here (move it to the drawer's inner floor, a bit above). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Drawer")
	TObjectPtr<USceneComponent> SpareSpawnPoint;

	/** Distance between spare parts in the grid (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer")
	float SpareSpacing = 10.f;

	/** Spare parts per row (across the drawer, along Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer", meta = (ClampMin = "1"))
	int32 SparesPerRow = 3;

	/** Places a spare part in the drawer (next free grid spot), attached to the drawer. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Drawer")
	void StoreSpare(AActor* Spare);

	/** Put spare parts on the drawer's inner floor (trace down from SpareSpawnPoint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer")
	bool bPlaceSparesOnFloor = true;

	/** VR: the hand must be this close to the Handle to grab the drawer (cm). Parts inside win otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer", meta = (ClampMin = "1.0"))
	float VRHandleGrabDistance = 15.f;

	/** How far the drawer can be pulled out (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer", meta = (ClampMin = "1.0"))
	float MaxPullDistance = 35.f;

	/** FP: cm of movement per wheel degree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer")
	float FPWheelScale = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer")
	float VRUpdateInterval = 1.f / 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer")
	float VRReleaseDistance = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer|Audio")
	TArray<TObjectPtr<USoundBase>> OpenSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Drawer|Audio")
	TArray<TObjectPtr<USoundBase>> CloseSounds;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Drawer|State")
	float PullDistance = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Drawer|State")
	TObjectPtr<URepairHandComponent> HoldingHand;

	UFUNCTION(BlueprintCallable, Category = "Repair|Drawer")
	void SetPullDistance(float NewDistance);

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	float GetHandX() const;
	void VRUpdate();

	FTimerHandle VRTimer;
	int32 SparesStored = 0;
	float GrabOffset = 0.f;
	bool bWasOpen = false;
};
