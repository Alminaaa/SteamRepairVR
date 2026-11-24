// SteamRepairVR - Screw bucket.
//
// - A tool with a screw on its tip enters the bucket -> the screw drops into the bucket.
// - A free screw falls / is released into the bucket -> it is stored there.
// Stored screws have no physics (they never roll away) and can be taken one by one.
// No tick: overlap events only.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairScrewBucket.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class USoundBase;
class ARepairScrew;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrewBucket : public AActor
{
	GENERATED_BODY()

public:
	ARepairScrewBucket();

	/** Inside of the bucket: screws / tool tips entering this box are detected. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<UBoxComponent> Trigger;

	/** Look only (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<UStaticMeshComponent> BucketMesh;

	/** Where stored screws are placed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<USceneComponent> StorePoint;

	/** Radius around StorePoint the screws are spread in (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Bucket")
	float StoreRadius = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Bucket|Audio")
	TArray<TObjectPtr<USoundBase>> StoreSounds;

	/** Put a screw into the bucket. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Bucket")
	void StoreScrew(ARepairScrew* Screw);

	UFUNCTION(BlueprintPure, Category = "Repair|Bucket")
	int32 GetStoredCount() const;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
