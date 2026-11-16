// SteamRepairVR - Tornavida
//
// Elde tutulan bir alet. Ucunda bir slot var (TipSlot): vida buraya yapışır.
//
// Kullanım (FP debug):
//   Tornavidayı SAĞ elle tut. Bir vidaya (ya da boş vida deliğine) bak, E'ye bas -> kenetlenir.
//   Tekerlek AŞAĞI = gevşet (sök), YUKARI = sık (tak). E'ye tekrar bas -> ayrılır, ele döner.
//   Uç boşken serbest bir vidaya (masada / kovada) bakıp E -> vida uca yapışır.
//
// Kurallar:
//   - Uç boşken delikteki vidaya kenetlenir: sökme. Tur bitince vida uca yapışır.
//   - Uçta vida varken boş deliğe kenetlenir: takma. İlk turda vida deliğe geçer, kalan turlarla sıkılır.
//   - Cırcır: kenetlendikten sonraki ilk dönüş yönü kilitlenir, ters yöndeki dönüş sayılmaz
//     (VR'da bileği geri alıp tekrar çevirebilmek için).
//
// VR (Proximity eli ile tutulunca):
//   Tornavida elde kalır. Uç vidaya/deliğe yaklaşıp eksen hizalanınca kendiliğinden kenetlenir.
//   Bileği tornavida ekseni etrafında çevirmek = döndürme (cırcır geçerli).
//   Uç uzaklaşınca ya da eğilince ayrılır. Uç boşken serbest bir vidaya değince vida uca yapışır.
//   Bu ölçümler SADECE tornavida VR elindeyken çalışan bir timer ile yapılır (Tick yok).
//
// Tornavidanın ekseni = mesh'in +Z'si, uç +Z ucunda.

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairScrewdriver.generated.h"

class ARepairScrew;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScrewdriver : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairScrewdriver();

	/** Ucundaki vida yuvası. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Screwdriver")
	TObjectPtr<URepairSlotComponent> TipSlot;

	/** Bakılan noktanın etrafında hedef (vida / delik) arama yarıçapı (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver")
	float EngageSearchRadius = 10.f;

	/** Cırcır yönünün kilitlenmesi için gereken ilk dönüş miktarı (derece). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver")
	float DirectionLockDegrees = 15.f;

	/** Kenetlenince tornavidayı görsel olarak vidaya hizala ve oraya sabitle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver")
	bool bSnapToTargetWhenEngaged = true;

	// ---------- VR ayarları ----------

	/** VR ölçüm sıklığı (saniye). Sadece VR elindeyken çalışır. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VRUpdateInterval = 1.f / 45.f;

	/** Uç hedefe bu kadar yaklaşınca kenetlenir (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VREngageDistance = 3.f;

	/** Uç hedeften bu kadar uzaklaşınca ayrılır (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VRDisengageDistance = 6.f;

	/** Kenetlenmek için eksen hizası (1 = tam dik). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VREngageAlignment = 0.85f;

	/** Hizalama bunun altına düşünce ayrılır. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VRDisengageAlignment = 0.6f;

	/** Uç boşken serbest vidayı yakalama mesafesi (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Screwdriver|VR")
	float VRMagnetDistance = 3.f;

	// ---------- Durum ----------

	/** Şu an kenetlendiği vida deliği (yoksa boş). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Screwdriver|State")
	TObjectPtr<URepairSlotComponent> EngagedSlot;

	UFUNCTION(BlueprintPure, Category = "Repair|Screwdriver")
	bool IsEngaged() const { return EngagedSlot != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Repair|Screwdriver")
	ARepairScrew* GetTipScrew() const;

	/** Bakılan yerdeki vidaya / deliğe kenetlenmeyi dene. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Screwdriver")
	bool TryEngageFromAim();

	/** Belirli bir deliğe kenetlen (VR'da yakınlıkla çağrılacak). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Screwdriver")
	bool TryEngageSlot(URepairSlotComponent* Slot);

	UFUNCTION(BlueprintCallable, Category = "Repair|Screwdriver")
	void Disengage();

	/** Döndürme girdisi. Pozitif = sık (saat yönü), negatif = gevşet. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Screwdriver")
	void ApplyTurn(float DeltaDegrees);

	/** Uçtaki vidayı bırak (kova çağırır). Bırakılan vidayı döndürür. */
	ARepairScrew* ReleaseTipScrew();

	// ---------- IRepairInteractable ----------
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;
	virtual void HandleUse_Implementation(bool bPressed) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool IsValidTarget(const URepairSlotComponent* Slot) const;

	// --- VR ---
	void StartVRMode();
	void StopVRMode();
	void VRUpdate();
	FVector GetToolAxis() const;
	FVector GetTipTargetPoint(const URepairSlotComponent* Slot) const;
	bool GetTwistReference(FVector& OutRef) const;
	bool TryVRMagnet();

	bool bVRMode = false;
	FTimerHandle VRTimer;
	FVector PrevTwistReference = FVector::ZeroVector;
	bool bHasTwistReference = false;

	/** Az önce ayrıldığımız delik: uç ondan uzaklaşana kadar ona tekrar kenetlenme. */
	TWeakObjectPtr<URepairSlotComponent> CooldownSlot;
	void AlignToEngagedSlot();
	void ReturnToHand();
	void Message(const FString& Text, const FColor& Color = FColor::White) const;

	/** 0 = henüz kilitlenmedi, +1 = sıkma, -1 = gevşetme. */
	int32 LockedDirection = 0;
	float DirectionAccumulator = 0.f;

	/** Uçtaki vidayı deliğe sokarken biriken ilk tur. */
	float PendingInsertDegrees = 0.f;
};
