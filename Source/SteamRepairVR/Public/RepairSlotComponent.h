// SteamRepairVR - Parça takılma noktası (slot)
//
// Bir küre component'i: editörde turuncu küre olarak görünür,
// küre yarıçapı = snap mesafesi ("Sphere Radius"). Oyunda görünmez,
// collision'ı yok, hiçbir maliyeti yok. Sadece parça bırakılınca sorgulanır.
//
// Herhangi bir actor'a (ana obje, kapak, başka bir parça) istediğin kadar ekleyebilirsin.
// Slotu taşıyan actor'ın collision Object Type'ı RepairPart olmalı.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "GameplayTagContainer.h"
#include "RepairSlotComponent.generated.h"

class ARepairPart;
class URepairSlotComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRepairSlotChangedSignature, URepairSlotComponent*, Slot, ARepairPart*, Part);

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent), hidecategories = (Collision, Physics, Navigation, HLOD, Lighting, Cooking))
class STEAMREPAIRVR_API URepairSlotComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	URepairSlotComponent();

	// ---------- Ayarlar ----------

	/** Bu slota fiziksel olarak hangi parçalar oturur (parçanın FitTag'i ile aynı olmalı). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	FGameplayTag AcceptedFitTag;

	/** Bu slotun DOĞRU parçası (tamir kontrolü için). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	FGameplayTag CorrectPartID;

	/** Obje tamir sayılmak için bu slotun dolu ve doğru olması gerekiyor mu? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	bool bIsRequired = true;

	/**
	 * Bu slotlardan herhangi biri DOLUYKEN bu slota erişilemez (parça takılamaz, çıkarılamaz).
	 * Aynı actor'daki slot component'lerinin İSİMLERİNİ yaz. Örnek: kapak slotu "Slot_Cover".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot")
	TArray<FName> BlockedBySlots;

	/** Oyun başlarken bu slotta hazır takılı olacak parça (ör. bozuk ampul). Boşsa slot boş başlar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair Slot")
	TSubclassOf<ARepairPart> InitialPartClass;

	/**
	 * Tornavida ucu slotu mu? (Tornavida kendisi ayarlar, elle değiştirme.)
	 * Uç slotu FitTag'e bakmaz, sadece vida kabul eder.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Slot")
	bool bIsToolTip = false;

	/** Takma/çıkarmada ekrana debug mesajı yaz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Slot|Debug")
	bool bDebugMessages = true;

	// ---------- Durum ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair Slot|State")
	TObjectPtr<ARepairPart> CurrentPart;

	// ---------- Olaylar ----------

	/** Bir parça takıldığında. */
	UPROPERTY(BlueprintAssignable, Category = "Repair Slot")
	FRepairSlotChangedSignature PartAttached;

	/** Bir parça çıkarıldığında. */
	UPROPERTY(BlueprintAssignable, Category = "Repair Slot")
	FRepairSlotChangedSignature PartDetached;

	// ---------- Fonksiyonlar ----------

	/** Snap mesafesi = kürenin yarıçapı. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	float GetSnapRadius() const { return GetUnscaledSphereRadius(); }

	/** Slot boş, kilitsiz ve parça fiziksel olarak uyuyor mu? */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool CanAccept(const ARepairPart* Part) const;

	/** BlockedBySlots'taki slotlardan biri dolu mu? Doluysa ilkinin adını OutBlocker'a yazar. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsBlockedBy(FName& OutBlocker) const;

	bool IsBlocked() const { FName Unused; return IsBlockedBy(Unused); }

	/** Takılı parça doğru, sağlam ve tam takılmış mı (vida ise sıkılmış mı)? */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsCorrect() const;

	/** Slotun durumunu açıklayan kısa metin (tamir raporu için). Sorun yoksa boş. */
	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	FString GetProblemText() const;

	UFUNCTION(BlueprintPure, Category = "Repair Slot")
	bool IsOccupied() const { return CurrentPart != nullptr; }

	/** Parçayı bu slota tak (tüm kontrollerle). Başarılıysa true. */
	UFUNCTION(BlueprintCallable, Category = "Repair Slot")
	bool AttachPart(ARepairPart* Part);

	/** Kilit ve uyum kontrollerini atlayarak tak (başlangıç parçaları için). Slot doluysa yine başarısız. */
	bool ForceAttachPart(ARepairPart* Part);

	/** Slottaki parçayı slottan ayır (parçayı hareket ettirmez). */
	UFUNCTION(BlueprintCallable, Category = "Repair Slot")
	void DetachPart();

protected:
	virtual void BeginPlay() override;

private:
	void FinishAttach(ARepairPart* Part);
	void NotifyOwnerAssemblyChanged() const;
};
