// SteamRepairVR - Çevirme kolu
//
// Bir ana objenin slotuna takılı kol. Takılıyken tutulunca yerinden çıkmaz,
// el onu "kavrar"; döndürme girdisi kolu slotun Z ekseni etrafında çevirir
// ve ana objeye (HandleCrankInput) iletilir. Lamba bunu ışık için kullanır.
// Takılı değilken normal bir parça gibi taşınabilir.
//
// FP: kola bakıp sol tık (kavra) -> tekerlekle çevir -> sol tık (bırak).
// VR: kolu grip ile tut ve elini kol ekseni etrafında döndür. El çok uzaklaşırsa kol bırakılır.
//     El takibi SADECE kol VR elinde tutulurken çalışan bir timer ile yapılır.
// Varsayılan görünüm: 30 cm'lik çubuk, AttachPoint (dönme merkezi) bir ucunda.
// Kol slotunun Z ekseni dönme ekseni olur (objenin yanından dışarı bakmalı).

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairCrank.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairCrank : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairCrank();

	/** Toplam çevrilme açısı (derece). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Crank|State")
	float CrankAngle = 0.f;

	UFUNCTION(BlueprintPure, Category = "Repair|Crank")
	bool IsMounted() const { return CurrentSlot != nullptr; }

	/** VR el takibi sıklığı (saniye). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** El kol merkezinden bu kadar uzaklaşınca kol bırakılır (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Crank|VR")
	float VRReleaseDistance = 45.f;

	// ---------- ARepairPart / IRepairInteractable ----------
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateVisual();
	void TurnBy(float DeltaDegrees);

	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	bool GetHandReference(FVector& OutRef) const;

	FTimerHandle VRTimer;
	FVector PrevHandReference = FVector::ZeroVector;
	bool bHasHandReference = false;

	FTransform SeatedRelativeTransform = FTransform::Identity;
};
