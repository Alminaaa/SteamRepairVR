// SteamRepairVR - Collision definitions for the repair system.
//
// Channel numbers MUST match Config/DefaultEngine.ini.
// GameTraceChannel1 is used by the VR template ("3DWidget"), do not touch it.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

// Object channel: repair parts and every actor that owns slots must use this type.
#define ECC_RepairPart ECC_GameTraceChannel2

// Trace channel: "what can the player grab" query.
#define ECC_Interact ECC_GameTraceChannel3

namespace RepairCollision
{
	// Free part, physics simulated (also used for static repair furniture: bench, hatch...).
	inline FName FreeProfile()     { static const FName Name(TEXT("RepairPart"));          return Name; }
	// Part held in a hand (pushes nothing).
	inline FName HeldProfile()     { static const FName Name(TEXT("RepairPart_Held"));     return Name; }
	// Part sitting in a slot (no physics fight with its parent).
	inline FName AttachedProfile() { static const FName Name(TEXT("RepairPart_Attached")); return Name; }
}
