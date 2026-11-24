// SteamRepairVR - Game mode for testing without VR.

#include "RepairDebugGameMode.h"

#include "RepairDebugCharacter.h"

ARepairDebugGameMode::ARepairDebugGameMode()
{
	DefaultPawnClass = ARepairDebugCharacter::StaticClass();
}
