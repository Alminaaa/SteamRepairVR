// SteamRepairVR - Kolla çalışan lamba
//
// Tamir edilmişse, kol çevrildiği sürece ışık yanar; kol durduktan
// LightHoldTime saniye sonra söner. Bozukken kol döner ama ışık yanmaz.
// Tick yok: her kol girdisi bir zamanlayıcıyı yeniler.
//
// Işığın yeri: Light component'ini Blueprint'te ampulün olacağı yere taşı.
// Ampul parlasın istersen Blueprint'te "Receive Light State Changed" event'ini kullan.

#pragma once

#include "CoreMinimal.h"
#include "RepairableBase.h"
#include "RepairLamp.generated.h"

class UPointLightComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairLamp : public ARepairableBase
{
	GENERATED_BODY()

public:
	ARepairLamp();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Lamp")
	TObjectPtr<UPointLightComponent> Light;

	/** Kol durduktan kaç saniye sonra ışık sönsün. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Lamp", meta = (ClampMin = "0.05"))
	float LightHoldTime = 0.6f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Lamp|State")
	bool bLightOn = false;

	virtual void HandleCrankInput(float DeltaDegrees) override;

protected:
	virtual void HandleRepairStateChanged(bool bRepaired) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Işık açılıp kapandığında (Blueprint'te ampul material'i vb. için). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Lamp", meta = (DisplayName = "Receive Light State Changed"))
	void ReceiveLightStateChanged(bool bOn);

private:
	void SetLightOn(bool bOn);
	void TurnLightOff() { SetLightOn(false); }

	FTimerHandle LightOffTimer;
	double LastBrokenMessageTime = -100.0;
};
