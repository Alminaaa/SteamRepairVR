// SteamRepairVR - Editor command that sets up the coffee grinder with the real meshes.
//
//   Repair.SetupCoffeeGrinder
//
// Uses /Game/Game_ReadyAssets/PVR_Manual_Coffee_Grinder/StaticMeshes and rebuilds the
// existing grinder Blueprints in /Game/Gadgets/CoffeeGrinder (their old components are removed):
//   BP_CoffeeGrinder     (machine)  CG_Box + fixed CG_Bowl + fixed CG_Drawer_001, Slot_Mechanism
//   BP_Grinder_Mechanism (part)     CG_Grinder_002 + CG_Crush + good CG_Gear (one piece),
//                                   Slot_Cog (broken gear) + Slot_Crank (handle)
//   BP_Grinder_Cog       (part)     CG_Gear_001 (the spare in the drawer)
//   BP_Grinder_Cog_Broken(part)     CG_Broken_Gear (comes installed)
//   BP_Grinder_Crank     (crank)    CG_handle, stays on, turned in a circle
// BP_Grinder_Bowl / BP_Grinder_Bar are no longer used (delete them by hand). Day 4: one spare gear.
// Every slot / attach point starts at the mesh origin: move them in the Blueprints afterwards.

#pragma once

#include "CoreMinimal.h"

namespace RepairGrinderBuilder
{
	void SetupCoffeeGrinder();
}
