// SteamRepairVR - Takılıp çıkarılabilen her şeyin atası
//
// Yapı:
//   PartMesh (root, fizik simüle eden mesh)
//     └─ AttachPoint (parçanın slota oturan noktası; SADECE taşı, döndürme)
//
// Yeni parça yapmak için: bu class'tan Blueprint türet, mesh'i değiştir,
// PartID / FitTag ver, AttachPoint'i doğru yere taşı. İstersen içine
// RepairSlot component'leri ekle (parçanın üstüne başka parça takılabilsin).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "RepairInteractable.h"
#include "RepairPart.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class URepairSlotComponent;
class URepairHandComponent;
class ARepairableBase;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairPart : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairPart();

	// ---------- Component'ler ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<UStaticMeshComponent> PartMesh;

	/** Parçanın slota oturan noktası. Sadece konumunu değiştir, döndürme. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<USceneComponent> AttachPoint;

	// ---------- Ayarlar ----------

	/** Bu parçanın kimliği. Slot'un CorrectPartID'si ile karşılaştırılır (doğru parça mı?). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair")
	FGameplayTag PartID;

	/** Fiziksel uyum etiketi. Slot'un AcceptedFitTag'i ile aynıysa parça oraya OTURUR (yanlış olsa bile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair")
	FGameplayTag FitTag;

	/** Bozuk mu? Bozuk parça takılı olsa da obje tamir sayılmaz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bIsBroken = false;

	/** Bozukken kullanılacak material (pas, çatlak...). Boşsa görünüm değişmez. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	TObjectPtr<UMaterialInterface> BrokenMaterial;

	/**
	 * Sabitleyici mi (vida, pim)? Bir parçanın kendi slotlarında sabitleyici varsa
	 * o parça yerinden çıkarılamaz (ör. vidalı kapak).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bIsFastener = false;

	/** Bırakınca etrafta slot arama yarıçapı (cm). Slotların kendi snap yarıçapından büyük olmalı. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair", meta = (ClampMin = "1.0"))
	float SlotSearchRadius = 30.f;

	// ---------- Durum (sadece okunur) ----------

	/** Şu an takılı olduğu slot (yoksa boş). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	TObjectPtr<URepairSlotComponent> CurrentSlot;

	/** Şu an tutan el (yoksa boş). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	TObjectPtr<URepairHandComponent> HoldingHand;

	UFUNCTION(BlueprintPure, Category = "Repair")
	bool IsHeld() const { return HoldingHand != nullptr; }

	/** Bozuk durumunu değiştir (material da güncellenir). */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	void SetBroken(bool bNewBroken);

	/** Parça yerinden alınamıyorsa sebebi (boşsa alınabilir). */
	UFUNCTION(BlueprintPure, Category = "Repair")
	virtual FString GetLockReason() const;

	/** Bu parçanın (zincirle) takılı olduğu ana obje. Serbestse boş. */
	UFUNCTION(BlueprintPure, Category = "Repair")
	ARepairableBase* FindOwningRepairable() const;

	/** Kendi slotlarından birinde sabitleyici (vida/pim) takılı mı? */
	UFUNCTION(BlueprintPure, Category = "Repair")
	bool HasFastenerAttached() const;

	/**
	 * Parça slotunda "tam takılmış" sayılır mı? Normal parça için her zaman true.
	 * Vida bunu override edip "tam sıkılmış mı" döndürecek.
	 */
	virtual bool IsInstalledCorrectly() const { return true; }

	/**
	 * Elle bırakınca bu slota oturabilir mi? (FindBestSlot içinde kullanılır)
	 * Varsayılan: tornavida ucu hariç her slot. Vida bunu tersine çevirir.
	 */
	virtual bool CanUseSlot(const URepairSlotComponent* Slot) const;

	/** Oyun başında bir slota hazır takılı olarak oluşturulduğunda çağrılır (vida: sıkılmış başlar). */
	virtual void InitializeAsPreinstalled() {}

	/**
	 * Bu parçanın ya da altındaki herhangi bir parçanın slotlarında bir değişiklik oldu.
	 * Varsayılan: haberi takılı olduğu üst parçaya iletir. Ana obje (RepairableBase) burada tamir durumunu hesaplar.
	 */
	virtual void NotifyAssemblyChanged();

	/** Bırakınca slot aramasının sonucunu ekrana yaz (test için). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Debug")
	bool bDebugSlotSearch = true;

	/**
	 * Bırakma anında çağrılır: yakındaki en uygun boş slotu bulur.
	 * ExtraRadius: slotların snap mesafesine eklenen tolerans (elin SnapAssist değeri).
	 */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	URepairSlotComponent* FindBestSlot(float ExtraRadius = 0.f) const;

	/** Slot tarafından çağrılır: parçayı slota yerleştirir. Doğrudan çağırma, Slot->AttachPart kullan. */
	virtual void SnapToSlot(URepairSlotComponent* Slot);

	/** Slottan ayrıldığında slot tarafından çağrılır. */
	void ClearSlot() { CurrentSlot = nullptr; }

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Parçayı serbest, fizikli hale getirir. */
	void MakeFree();

	void ApplyBrokenVisual();
};
