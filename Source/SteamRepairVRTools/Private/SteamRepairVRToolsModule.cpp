// SteamRepairVR - Editor-only tools module.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "RepairContentBuilder.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, SteamRepairVRTools);

static FAutoConsoleCommand GRepairBuildContentCommand(
	TEXT("Repair.BuildContent"),
	TEXT("Creates the gadget Blueprints, day plan, goggles setup and FP test character (existing assets are kept)."),
	FConsoleCommandDelegate::CreateStatic(&RepairContentBuilder::BuildContent));

static FAutoConsoleCommand GRepairSetupLevelCommand(
	TEXT("Repair.SetupLevel"),
	TEXT("Links the Day Manager / Trash / Return Volume references in the open level and places missing tools."),
	FConsoleCommandDelegate::CreateStatic(&RepairContentBuilder::SetupLevel));

static void RepairSetupAll()
{
	RepairContentBuilder::BuildContent();
	RepairContentBuilder::SetupLevel();
}

static FAutoConsoleCommand GRepairSetupAllCommand(
	TEXT("Repair.SetupAll"),
	TEXT("Repair.BuildContent + Repair.SetupLevel."),
	FConsoleCommandDelegate::CreateStatic(&RepairSetupAll));
