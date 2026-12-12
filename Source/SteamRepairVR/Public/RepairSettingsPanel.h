// SteamRepairVR - Settings panel (3D buttons).
//
//   Master Volume: 80%   [-] [+]
//   Music Volume: 70%    [-] [+]
//   Turning: Snap / Smooth          (press = switch)
//   Walk Speed: Normal              (press = slow / normal / fast)
//   Back
//
// Used by the main menu (placed in the level) and by the in-game menu (spawned, smaller).
// Every change is saved right away and applied (volume, turning, walk speed).
// Put the actor's +X towards the player; the panel is centred on the actor.
//
// Your own buttons: place RepairMenuButton Blueprints in the level and ATTACH them to this
// panel (drag them onto it in the Outliner). Give them the settings actions:
//   Master Label / Music Label (shows the value), Master Down / Up, Music Down / Up,
//   Toggle Turn (Snap / Smooth), Cycle Speed (Slow / Normal / Fast), Back.
// If no button is attached, the panel builds its own default buttons (the in-game menu does this).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairMenuButton.h"
#include "RepairSettingsPanel.generated.h"

class URepairSettingsSave;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FRepairSettingsBack);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairSettingsPanel : public AActor
{
	GENERATED_BODY()

public:
	ARepairSettingsPanel();

	/** Size of the whole panel (1 = main menu size, about 60 x 90 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float PanelScale = 1.f;

	/** Volume change per press (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float VolumeStep = 0.1f;

	/** Class of the default buttons (when no button is attached). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSubclassOf<ARepairMenuButton> ButtonClass;

	/** Hidden at start (the menu shows it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bStartHidden = true;

	UPROPERTY(BlueprintAssignable, Category = "Repair|Menu")
	FRepairSettingsBack OnBack;

	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void ShowPanel(bool bShow);

	UFUNCTION(BlueprintPure, Category = "Repair|Menu")
	bool IsPanelShown() const { return bShown; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BuildButtons();
	bool CollectAttachedButtons();
	void RegisterButton(ARepairMenuButton* Button);
	static bool IsSettingsAction(ERepairMenuAction Action);
	ARepairMenuButton* AddButton(const FString& Text, const FVector2D& PosYZ, const FVector2D& SizeYZ, int32 ActionValue, bool bPressable);
	void RefreshLabels();

	UFUNCTION()
	void HandleButton(ARepairMenuButton* Button);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairMenuButton>> Buttons;

	/** Spawned by this panel (destroyed with it); attached level buttons are not. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairMenuButton>> SpawnedButtons;

	UPROPERTY(Transient)
	TObjectPtr<URepairSettingsSave> Settings;

	bool bShown = false;
};
