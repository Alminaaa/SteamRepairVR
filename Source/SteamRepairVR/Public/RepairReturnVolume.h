// SteamRepairVR - Geri getirme alanı
//
// Yere (bu kutunun içine) düşen tamir parçaları ReturnPoint'e ışınlanır,
// vidalar ise (ScrewBucket seçiliyse) kovaya konur. Tick yok: sadece overlap.
//
// Kurulum: kutuyu zemine yay (masanın altı / etrafı), ReturnPoint'i masanın üstüne taşı,
// Details'ta Screw Bucket olarak sahnedeki kovayı seç.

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

	/** Düşen parçaların ışınlanacağı nokta. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Return")
	TObjectPtr<USceneComponent> ReturnPoint;

	/** Düşen vidalar bu kovaya gider (boşsa vidalar da ReturnPoint'e). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Repair|Return")
	TObjectPtr<ARepairScrewBucket> ScrewBucket;

	/** Işınlanan parçalar üst üste binmesin diye rastgele dağılma yarıçapı (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Return")
	float ReturnScatter = 15.f;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
