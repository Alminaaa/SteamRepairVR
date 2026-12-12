// SteamRepairVR - Editor-only tools module.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "RepairContentBuilder.h"
#include "RepairMenuBuilder.h"
#include "RepairGrinderBuilder.h"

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

static FAutoConsoleCommand GRepairBuildMenuLevelCommand(
	TEXT("Repair.BuildMenuLevel"),
	TEXT("Creates the main menu level /Game/Maps/L_MainMenu (room, lights, 3D title, Start / Settings / Quit)."),
	FConsoleCommandDelegate::CreateStatic(&RepairMenuBuilder::BuildMenuLevel));

static FAutoConsoleCommand GRepairSetupVRInputCommand(
	TEXT("Repair.SetupVRInput"),
	TEXT("Creates IA_RepairTurn / IA_RepairMenu and edits IMC_Default (our turn, right stick click = in-game menu)."),
	FConsoleCommandDelegate::CreateStatic(&RepairMenuBuilder::SetupVRInput));

static FAutoConsoleCommand GRepairSetupCoffeeGrinderCommand(
	TEXT("Repair.SetupCoffeeGrinder"),
	TEXT("Rebuilds the coffee grinder Blueprints with the CG_ meshes (box, bowl, drawer, mechanism, gears, handle)."),
	FConsoleCommandDelegate::CreateStatic(&RepairGrinderBuilder::SetupCoffeeGrinder));
