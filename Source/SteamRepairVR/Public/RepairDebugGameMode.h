// SteamRepairVR - Debug (VR'sız) test için GameMode
// Kullanım: test haritasında World Settings -> GameMode Override -> RepairDebugGameMode

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RepairDebugGameMode.generated.h"

UCLASS()
class STEAMREPAIRVR_API ARepairDebugGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARepairDebugGameMode();
};
