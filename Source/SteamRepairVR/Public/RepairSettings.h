// SteamRepairVR - Player settings (volume, turning, walking speed).
//
// Saved in their own slot ("TinkerTangleSettings"), separate from the game progress, so
// "Start" (new game) never resets them.
//   - Master volume : every sound (engine Master sound class).
//   - Music volume  : sounds whose Sound Class is /Game/Audio/SC_Music (made by Repair.BuildMenuLevel).
//                     Set SC_Music on the music assets (sound wave / cue -> Sound Class).
//   - Turning       : snap (45 degree steps) or smooth (stick held = keeps turning).
//   - Walk speed    : slow / normal / fast.
// Used by the main menu and the in-game menu (RepairSettingsPanel) and by RepairVRInputComponent.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RepairSettings.generated.h"

UCLASS()
class STEAMREPAIRVR_API URepairSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** 0..1 */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Settings")
	float MasterVolume = 1.f;

	/** 0..1 */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Settings")
	float MusicVolume = 0.8f;

	/** False = snap turn, true = smooth turn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Settings")
	bool bSmoothTurn = false;

	/** 0 = slow, 1 = normal, 2 = fast. */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Settings")
	int32 WalkSpeedLevel = 1;
};

UCLASS()
class STEAMREPAIRVR_API URepairSettingsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Loads the saved settings (or defaults when there is no save). Never null. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Settings")
	static URepairSettingsSave* LoadSettings();

	UFUNCTION(BlueprintCallable, Category = "Repair|Settings")
	static void SaveSettings(URepairSettingsSave* Settings);

	/** Applies the volumes to the game's audio. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Settings", meta = (WorldContext = "WorldContextObject"))
	static void ApplyAudio(const UObject* WorldContextObject, const URepairSettingsSave* Settings);

	/** Applies everything: audio + turning / walking on the player's VR input. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Settings", meta = (WorldContext = "WorldContextObject"))
	static void ApplyAll(const UObject* WorldContextObject);

	/** cm/s for a walk speed level. */
	UFUNCTION(BlueprintPure, Category = "Repair|Settings")
	static float GetWalkSpeed(int32 Level);

	/** "Slow" / "Normal" / "Fast" */
	UFUNCTION(BlueprintPure, Category = "Repair|Settings")
	static FString GetWalkSpeedName(int32 Level);

	static const TCHAR* SlotName() { return TEXT("TinkerTangleSettings"); }
};
