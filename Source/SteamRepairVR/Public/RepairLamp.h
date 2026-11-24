// SteamRepairVR - Crank lamp / flashlight.
//
// Kept for compatibility with existing Blueprints (BP_Lamp). It is a RepairMachine
// with the light switched on by default: the light is on while the crank turns.
// New machines can use RepairMachine directly.

#pragma once

#include "CoreMinimal.h"
#include "RepairMachine.h"
#include "RepairLamp.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairLamp : public ARepairMachine
{
	GENERATED_BODY()

public:
	ARepairLamp()
	{
		bUseLight = true;
	}
};
