// SteamRepairVR - Editor builder for the main menu level and the VR menu / turn input.
//
// Console commands (editor: Window -> Output Log -> "Cmd" box):
//   Repair.BuildMenuLevel : creates /Game/Maps/L_MainMenu from scratch (steampunk room, lights,
//                           post process, 3D title, Start / Settings / Quit buttons on a brass
//                           lectern, settings panel, main menu logic, player start, VR game mode),
//                           the menu materials (/Game/Maps/MainMenu) and the music sound class
//                           (/Game/Audio/SC_Music). An existing L_MainMenu is NOT overwritten.
//   Repair.SetupVRInput   : creates IA_RepairTurn + IA_RepairMenu and edits IMC_Default:
//                           left stick X -> our turn (snap / smooth from the settings),
//                           right stick click -> in-game menu, template turn and B / Y menu off.

#pragma once

#include "CoreMinimal.h"

namespace RepairMenuBuilder
{
	void BuildMenuLevel();
	void SetupVRInput();
}
