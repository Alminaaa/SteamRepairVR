// SteamRepairVR - Editor content builder.
//
// Console commands (editor: Window -> Output Log -> "Cmd" box):
//   Repair.BuildContent : creates the gadget Blueprints (placeholder shapes), shared parts,
//                         the broken placeholder material, fills the day plan, fixes the
//                         goggles lens material, assigns goggles assets, creates the FP
//                         test character + game mode. Existing assets are NOT overwritten.
//   Repair.SetupLevel   : in the open level, links Day Manager / Trash / Return Volume
//                         references and places missing tools at the tool wall.
//   Repair.SetupAll     : both of the above.

#pragma once

#include "CoreMinimal.h"

namespace RepairContentBuilder
{
	void BuildContent();
	void SetupLevel();
}
