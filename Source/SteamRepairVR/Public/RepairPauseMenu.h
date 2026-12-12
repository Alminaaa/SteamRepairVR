// SteamRepairVR - In-game menu (VR: right stick click).
//
// Opens in front of the player (a bit below the eyes, within arm's reach) and stays
// there in the world. Buttons: Resume, Restart Day, Main Menu, Settings.
//   Restart Day : the same day starts again (progress of the day is lost, play time kept).
//   Main Menu   : opens MainMenuLevel.
//   Settings    : the same settings panel as the main menu (smaller).
// The stick click again (or Resume) closes it. Spawned by RepairVRInputComponent.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairPauseMenu.generated.h"

class APawn;
class ARepairMenuButton;
class ARepairSettingsPanel;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairPauseMenu : public AActor
{
	GENERATED_BODY()

public:
	ARepairPauseMenu();

	/** Level opened by "Main Menu". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSoftObjectPtr<UWorld> MainMenuLevel;

	/** Distance in front of the head (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float DistanceFromHead = 45.f;

	/** How far below the eyes (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float BelowEyes = 18.f;

	/** Size of the buttons (1 = main menu size). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float MenuScale = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float FadeDuration = 0.8f;

	/** Button Blueprint used for the menu and its settings (default: the plain brass button). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSubclassOf<ARepairMenuButton> ButtonClass;

	/** Places the menu in front of this pawn's head and builds the buttons. */
	void OpenFor(APawn* Pawn);

	/** Removes the menu and its buttons. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void CloseMenu();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ARepairMenuButton* AddButton(const FString& Text, float Z, int32 ActionValue);
	void ShowMain(bool bShow);
	void LeaveTo(bool bRestartDay);
	void FinishLeave();

	UFUNCTION()
	void HandleButton(ARepairMenuButton* Button);

	UFUNCTION()
	void HandleSettingsBack();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairMenuButton>> MainButtons;

	UPROPERTY(Transient)
	TObjectPtr<ARepairSettingsPanel> SettingsPanel;

	FTimerHandle LeaveTimer;
	bool bLeaving = false;
	bool bLeaveRestart = false;
};
