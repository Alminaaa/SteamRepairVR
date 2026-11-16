// SteamRepairVR - Vida
//
// Durumlar:
//   Serbest      : masada / kovada / elde. Elle tutulabilir.
//   Tornavida ucu: tornavidanın ucunda. Elle alınabilir ya da uç kovaya sokulunca kovaya düşer.
//   Delikte      : bir vida slotunda. ELLE ALINAMAZ, sadece tornavidayla sökülür.
//                  TurnDegrees 0..(RequiredTurns*360). Max'a ulaşınca "sıkı" sayılır.
//
// Elle bırakılan vida sadece tornavida ucuna oturur; deliğe elle takılamaz.
// Yön: vidanın +Z'si (başı) slotun +Z'si yönünde, gövdesi deliğin içine doğru.
// Delik slotunun Z ekseni yüzeyden DIŞARI bakmalı.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairScrew.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrew : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairScrew();

	/** Tamamen sıkmak / sökmek için kaç tam tur gerekiyor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "1"))
	int32 RequiredTurns = 3;

	/** Gevşekken vida başının yüzeyden ne kadar dışarıda durduğu (cm). Sadece görsel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "0.0"))
	float LooseRaiseDistance = 1.5f;

	/** Vidanın boyu (cm). Tornavida takarken ucun nerede duracağını belirler. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Screw", meta = (ClampMin = "0.0"))
	float ScrewLength = 4.f;

	/** Delikteyken ne kadar döndürüldüğü (derece). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Screw|State")
	float TurnDegrees = 0.f;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	float GetMaxDegrees() const { return RequiredTurns * 360.f; }

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsInHole() const;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsOnTool() const;

	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	bool IsTight() const { return IsInHole() && TurnDegrees >= GetMaxDegrees() - KINDA_SMALL_NUMBER; }

	/** Kaç tam tur takılı (0..RequiredTurns). */
	UFUNCTION(BlueprintPure, Category = "Repair|Screw")
	int32 GetCompletedTurns() const { return FMath::FloorToInt((TurnDegrees + 0.5f) / 360.f); }

	/** Delikteyken dönüş miktarını ayarla (görsel + tamir durumu güncellenir). */
	void SetTurnDegrees(float NewDegrees, bool bSilent = false);

	// ---------- ARepairPart ----------
	virtual bool IsInstalledCorrectly() const override { return IsTight(); }
	virtual FString GetLockReason() const override;
	virtual bool CanUseSlot(const URepairSlotComponent* Slot) const override;
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;
	virtual void InitializeAsPreinstalled() override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;

private:
	void UpdateVisual();

	/** Slota oturduğu andaki (dönüşsüz, yükseltmesiz) göreli transform. */
	FTransform SeatedRelativeTransform = FTransform::Identity;
};
