// SteamRepairVR - Main menu logic (main menu level).
//
// Put ONE in the menu level (Repair.BuildMenuLevel does it). It finds the menu buttons of
// the level by their Action and the settings panel:
//   Start    : new game from day 1 (the progress save is deleted; settings are kept),
//              fade out, open GameLevel.
//   Settings : hides the main buttons, shows the settings panel (its Back comes back here).
//   Quit     : closes the game (in the editor: stops Play).
// The player cannot walk in the menu and the in-game menu is off here.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairMainMenu.generated.h"

class ARepairMenuButton;
class ARepairSettingsPanel;
class USoundBase;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairMainMenu : public AActor
{
	GENERATED_BODY()

public:
	ARepairMainMenu();

	/** Level opened by Start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSoftObjectPtr<UWorld> GameLevel;

	/** Progress save slot deleted by Start (same as the day manager's Save Slot Name). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FString ProgressSaveSlot = TEXT("TinkerTangleSave");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float FadeDuration = 1.f;

	/** Menu music etc. is just an Ambient Sound in the level; these play on Start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu|Audio")
	TArray<TObjectPtr<USoundBase>> StartSounds;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ShowMainButtons(bool bShow);
	void LockPlayer();
	void OpenGameLevel();

	UFUNCTION()
	void HandleButton(ARepairMenuButton* Button);

	UFUNCTION()
	void HandleSettingsBack();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairMenuButton>> MainButtons;

	UPROPERTY(Transient)
	TObjectPtr<ARepairSettingsPanel> SettingsPanel;

	FTimerHandle LockTimer;
	FTimerHandle StartTimer;
	int32 LockAttempts = 0;
	bool bStarting = false;
};
