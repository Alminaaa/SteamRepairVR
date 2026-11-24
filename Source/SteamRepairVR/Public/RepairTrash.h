// SteamRepairVR - Trash bin (under the desk).
//
// Only BROKEN parts are destroyed. Everything else is sent back so the player can
// never lock themselves out of a repair:
//   - tool               -> its home spot on the tool wall
//   - repairable object  -> the order hatch (if set) or the return point
//   - healthy part       -> the return point on the desk
// Parts attached to a destroyed broken part are released to the return point first.
// No tick: overlap event + a check when a part is released inside it.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairTrash.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class USoundBase;
class ARepairPart;
class ARepairHatch;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairTrash : public AActor
{
	GENERATED_BODY()

public:
	ARepairTrash();

	/** Inside of the bin. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Trash")
	TObjectPtr<UBoxComponent> Trigger;

	/** Look only (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Trash")
	TObjectPtr<UStaticMeshComponent> BinMesh;

	/** Healthy parts thrown in are sent here (move it onto the desk). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Trash")
	TObjectPtr<USceneComponent> ReturnPoint;

	/** Repairable objects thrown in go back to this hatch (optional). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Repair|Trash")
	TObjectPtr<ARepairHatch> Hatch;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Trash|Audio")
	TArray<TObjectPtr<USoundBase>> DestroySounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Trash|Audio")
	TArray<TObjectPtr<USoundBase>> RejectSounds;

	/** Decide what happens to a part that ended up in the bin. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Trash")
	void ProcessPart(ARepairPart* Part);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
