// SteamRepairVR - Vida kovası
//
// - Ucunda vida olan tornavidanın ucu kovanın içine girince vida kovaya düşer.
// - Serbest bırakılan vida kovanın içine düşerse kovada saklanır.
// Kovadaki vidalar fizik kullanmaz (yuvarlanıp kaybolmasın), elle tek tek alınabilir.
// Tick yok: sadece overlap event'i.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairScrewBucket.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class ARepairScrew;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrewBucket : public AActor
{
	GENERATED_BODY()

public:
	ARepairScrewBucket();

	/** Kovanın "içi": bu kutuya giren vida / tornavida ucu algılanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<UBoxComponent> Trigger;

	/** Sadece görünüm (collision yok). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<UStaticMeshComponent> BucketMesh;

	/** Vidaların dizileceği nokta (kovanın tabanı / üstü). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Bucket")
	TObjectPtr<USceneComponent> StorePoint;

	/** Vidaların StorePoint etrafına dağılacağı yarıçap (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Bucket")
	float StoreRadius = 6.f;

	/** Vidayı kovaya koy. */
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
