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

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairSettingsPanel.generated.h"

class ARepairMenuButton;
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
	ARepairMenuButton* AddButton(const FString& Text, const FVector2D& PosYZ, const FVector2D& SizeYZ, int32 ActionValue, bool bPressable);
	void RefreshLabels();

	UFUNCTION()
	void HandleButton(ARepairMenuButton* Button);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ARepairMenuButton>> Buttons;

	UPROPERTY(Transient)
	TObjectPtr<ARepairMenuButton> MasterLabel;

	UPROPERTY(Transient)
	TObjectPtr<ARepairMenuButton> MusicLabel;

	UPROPERTY(Transient)
	TObjectPtr<ARepairMenuButton> TurnButton;

	UPROPERTY(Transient)
	TObjectPtr<ARepairMenuButton> SpeedButton;

	UPROPERTY(Transient)
	TObjectPtr<URepairSettingsSave> Settings;

	bool bShown = false;
};
