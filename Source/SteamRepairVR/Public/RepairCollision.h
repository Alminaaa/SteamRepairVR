// SteamRepairVR - Tamir sistemi collision tanımları
//
// Kanal numaraları Config/DefaultEngine.ini ile eşleşmek ZORUNDA.
// GameTraceChannel1 VR template'inin "3DWidget" kanalı, ona dokunmuyoruz.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

// Object channel: tamir parçaları ve slot taşıyan her şey bu tipte olmalı.
#define ECC_RepairPart ECC_GameTraceChannel2

// Trace channel: oyuncunun "neyi tutabilirim" araması.
#define ECC_Interact ECC_GameTraceChannel3

namespace RepairCollision
{
	// Serbest duran, fizikli parça
	inline FName FreeProfile()     { static const FName Name(TEXT("RepairPart"));          return Name; }
	// Elde tutulan parça (hiçbir şeyi itmez)
	inline FName HeldProfile()     { static const FName Name(TEXT("RepairPart_Held"));     return Name; }
	// Slota takılı parça (ebeveyniyle fizik kavgası yapmaz)
	inline FName AttachedProfile() { static const FName Name(TEXT("RepairPart_Attached")); return Name; }
}
