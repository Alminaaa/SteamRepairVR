// SteamRepairVR - Workbench.
//
// A table top with a slot. A repairable object released on this slot is fixed to the
// bench so both hands are free. It can be picked up again at any time.
//
// Setup:
//   - BenchSlot Accepted Fit Tag = Fit.Workbench (set it in the Blueprint)
//   - Repairable objects that should sit here use Fit Tag = Fit.Workbench
//   - Their AttachPoint must be at the bottom of the object.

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

	/** Table top (default 120 x 60 x 5 cm). Can be used as the desk itself. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Workbench")
	TObjectPtr<UStaticMeshComponent> TopMesh;

	/** Where the repairable object sits (top surface). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Workbench")
	TObjectPtr<URepairSlotComponent> BenchSlot;
};
