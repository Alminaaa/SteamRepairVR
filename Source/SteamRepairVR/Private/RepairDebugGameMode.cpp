// SteamRepairVR - Debug (VR'sız) test için GameMode

#include "RepairDebugGameMode.h"

#include "RepairDebugCharacter.h"

ARepairDebugGameMode::ARepairDebugGameMode()
{
	DefaultPawnClass = ARepairDebugCharacter::StaticClass();
}
