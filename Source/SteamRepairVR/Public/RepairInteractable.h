// SteamRepairVR - Etkileşim interface'i
//
// El (FP debug eli ya da VR eli) bir objeyle sadece bu fonksiyonlar üzerinden konuşur.
// Böylece tamir mantığı VR'a bağlı olmaz.
// İsim kuralı: "On..." ön eki yok (Actor'ın kendi OnReleased vb. event'leriyle çakışıyor).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RepairInteractable.generated.h"

class URepairHandComponent;

UINTERFACE(MinimalAPI, Blueprintable)
class URepairInteractable : public UInterface
{
	GENERATED_BODY()
};

class STEAMREPAIRVR_API IRepairInteractable
{
	GENERATED_BODY()

public:
	/** Bu el şu an bu objeyi tutabilir mi? (Kilitler vb. burada kontrol edilir) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	bool CanGrab(URepairHandComponent* Hand);

	/** El objeyi tuttu. Obje kendini ele bağlar. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleGrab(URepairHandComponent* Hand);

	/** El objeyi bıraktı. Obje slot arar ya da fizikle düşer. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleRelease(URepairHandComponent* Hand);

	/** Elde tutulurken döndürme girdisi (tornavida, kol vb. için). Derece cinsinden. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void ApplyRotation(float DeltaDegrees);

	/** Elde tutulurken "kullan" tuşu (tetik vb.). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleUse(bool bPressed);
};
