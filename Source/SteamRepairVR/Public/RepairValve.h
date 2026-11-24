// SteamRepairVR - Valve (removable part that is "interacted", not turned).
//
// While mounted on a repairable object:
//   - A short grab-and-release (tap) ACTIVATES the object (RepairableBase::HandleActivate).
//   - Grabbing and moving the hand away (more than RemoveDistance) REMOVES it like a normal part.
// When not mounted it is a normal part.
// The hand movement is checked by a timer that only runs during the grab (no Tick).
//
// FP: left click + left click again = tap (activate). Left click and turn the camera = remove.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairValve.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairValve : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairValve();

	/** Moving the hand this far while holding removes the valve instead of activating it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve", meta = (ClampMin = "1.0"))
	float RemoveDistance = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve")
	float CheckInterval = 1.f / 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Valve|Audio")
	TArray<TObjectPtr<USoundBase>> ActivateSounds;

	UFUNCTION(BlueprintPure, Category = "Repair|Valve")
	bool IsMounted() const { return CurrentSlot != nullptr; }

	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void CheckPull();
	void StopCheck();

	bool bPendingTap = false;
	FVector GrabStartLocation = FVector::ZeroVector;
	FTimerHandle CheckTimer;
};
