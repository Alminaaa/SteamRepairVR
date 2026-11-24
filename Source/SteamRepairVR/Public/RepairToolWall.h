// SteamRepairVR - Tool wall area.
//
// An invisible box around the tool wall (the bags). A tool released inside this box
// goes back to its own home spot. Size the box to cover the bags.
// No tick, no cost: the tool checks the overlap once when it is released.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairToolWall.generated.h"

class UBoxComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairToolWall : public AActor
{
	GENERATED_BODY()

public:
	ARepairToolWall();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ToolWall")
	TObjectPtr<UBoxComponent> Area;
};
