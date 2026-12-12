// SteamRepairVR - Save data (written at the end of every day).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RepairSaveGame.generated.h"

UCLASS()
class STEAMREPAIRVR_API URepairSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** The day that starts next time the game is opened (1-based). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	int32 CurrentDay = 1;

	/** Repaired and handed-in objects over the whole game. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	int32 TotalRepaired = 0;

	/** Play time of the finished days (seconds). Shown on the end screen, never during play. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Save")
	float TotalPlaySeconds = 0.f;
};
