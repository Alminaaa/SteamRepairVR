// SteamRepairVR - Return volume (floor safety net).
//
// Repair parts that fall into this box (the floor) are teleported to ReturnPoint,
// screws go into the selected bucket and tools go back to their home spot.
// No tick: overlap only.
//
// Setup: stretch the box over the floor (under / around the desk), move ReturnPoint
// onto the desk, pick the bucket in the level as Screw Bucket.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairReturnVolume.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class ARepairScrewBucket;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairReturnVolume : public AActor
{
	GENERATED_BODY()

public:
	ARepairReturnVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Return")
	TObjectPtr<UBoxComponent> Trigger;

	/** Where fallen parts are teleported. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Return")
	TObjectPtr<USceneComponent> ReturnPoint;

	/** Fallen screws go into this bucket (empty = screws go to ReturnPoint too). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Repair|Return")
	TObjectPtr<ARepairScrewBucket> ScrewBucket;

	/** Random spread so returned parts do not stack inside each other (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Return")
	float ReturnScatter = 15.f;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
