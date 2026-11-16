// SteamRepairVR - Tamir edilecek ana obje (lamba, saat, ...)
//
// RepairPart'tan türer: yani kendisi de tutulabilir, incelenebilir,
// ileride tezgâhtaki bir slota da oturabilir.
//
// Görevi: kendi slotlarını ve onlara takılı parçaların slotlarını (kapak -> vidalar ...)
// zincir halinde tarar ve "tamir edildi mi?" sorusunu cevaplar.
// Hesap sadece bir şey takılıp çıkarıldığında yapılır (Tick yok).
//
// Yeni obje: bu class'tan Blueprint türet, mesh ver, slot ekle, slotlara
// InitialPartClass ile başlangıç parçalarını ver. Tamir olunca ne olacağını
// Blueprint'te "Receive Repair State Changed" event'inde ya da C++ child'da yaz.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairableBase.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRepairStateChangedSignature, bool, bRepaired);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairableBase : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairableBase();

	/** Tamir durumu değiştiğinde ekrana yaz, eksikleri listele. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Debug")
	bool bDebugRepairState = true;

	/** Şu an tamir edilmiş mi? */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|State")
	bool bIsRepaired = false;

	/** Tamir durumu değiştiğinde (dışarıdan dinlemek için). */
	UPROPERTY(BlueprintAssignable, Category = "Repair")
	FRepairStateChangedSignature RepairStateChanged;

	/** Tamir durumunu baştan hesaplar. Durum değiştiyse event'leri tetikler. */
	UFUNCTION(BlueprintCallable, Category = "Repair")
	bool EvaluateRepairState();

	/** Eksik/yanlış olan her şeyin listesi ("Slot_Bulb: bozuk parca" ...). Tamirse boş. */
	UFUNCTION(BlueprintPure, Category = "Repair")
	TArray<FString> GetRepairProblems() const;

	/** Bu objedeki ve ona takılı parçalardaki tüm slotlar (zincir halinde). */
	UFUNCTION(BlueprintPure, Category = "Repair")
	TArray<URepairSlotComponent*> GetAllSlotsInAssembly() const;

	virtual void NotifyAssemblyChanged() override;

	/** Objeye takılı bir kol (RepairCrank) çevrildi. Lamba vb. bunu override eder. */
	virtual void HandleCrankInput(float DeltaDegrees);

	/** Ana obje tezgâhtan her zaman alınabilir. */
	virtual FString GetLockReason() const override { return FString(); }

	/** Tezgâha oturunca fizik kapanır ama collision açık kalır (üstüne parça konabilsin). */
	virtual void SnapToSlot(URepairSlotComponent* Slot) override;

protected:
	virtual void BeginPlay() override;

	/** C++ child'lar (lamba vb.) için: durum değişti. Super'ı çağırmayı unutma. */
	virtual void HandleRepairStateChanged(bool bRepaired);

	/** Blueprint child'lar için: kol çevrildi. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair", meta = (DisplayName = "Receive Crank Input"))
	void ReceiveCrankInput(float DeltaDegrees);

	/** Blueprint child'lar için: durum değişti. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair", meta = (DisplayName = "Receive Repair State Changed"))
	void ReceiveRepairStateChanged(bool bRepaired);

private:
	static void GatherSlotsRecursive(const AActor* Actor, TArray<URepairSlotComponent*>& OutSlots, TSet<const AActor*>& Visited);

	bool bHasEvaluatedOnce = false;
};
