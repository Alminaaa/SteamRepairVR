// SteamRepairVR - Tezgâh
//
// Üstünde bir slot olan masa. Ana obje (RepairableBase) bu slota bırakılınca
// tezgâha sabitlenir, iki el serbest kalır. İstenirse tekrar ele alınabilir.
//
// Kurulum:
//   - BenchSlot'un Accepted Fit Tag'i = Fit.Workbench (Blueprint'te ver)
//   - Tezgâha oturacak ana objelerin Fit Tag'i = Fit.Workbench
//   - Ana objelerin AttachPoint'i objenin tabanında olmalı.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairWorkbench.generated.h"

class UStaticMeshComponent;
class URepairSlotComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairWorkbench : public AActor
{
	GENERATED_BODY()

public:
	ARepairWorkbench();

	/** Masanın üst tablası (varsayılan 120 x 60 x 5 cm). Masa olarak da kullanılabilir. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Workbench")
	TObjectPtr<UStaticMeshComponent> TopMesh;

	/** Ana objenin oturduğu nokta (tablanın üst yüzeyi). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Workbench")
	TObjectPtr<URepairSlotComponent> BenchSlot;
};
