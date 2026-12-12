// SteamRepairVR - 3D menu button (main menu, in-game menu, settings).
//
// A brass plate with raised 3D text (several text layers stacked in depth).
// Pressing it:
//   VR : push it with the hand (touch), or grip it.
//   FP : left click.
// What it does is decided by whoever listens to OnPressed (the menu); Action tells the
// menu which button it is. Text faces the actor's +X (put +X towards the player).
// No tick: a short touch timer runs only while the button is visible.
//
// Also used as a plain 3D text (bPressable off, bShowPlate off) for titles and labels.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairMenuButton.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;
class USoundBase;
class URepairHandComponent;
class ARepairMenuButton;

UENUM(BlueprintType)
enum class ERepairMenuAction : uint8
{
	None,
	StartGame,
	Settings,
	Quit,
	Resume,
	RestartDay,
	MainMenu,
	Back,
	MasterDown,
	MasterUp,
	MusicDown,
	MusicUp,
	ToggleTurn,
	CycleSpeed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRepairMenuButtonEvent, ARepairMenuButton*, Button);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairMenuButton : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairMenuButton();

	/** Number of stacked text layers (front + depth). */
	static constexpr int32 NumTextLayers = 6;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** [0] = front layer, the rest go backwards for the 3D look. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TArray<TObjectPtr<UTextRenderComponent>> TextLayers;

	// ---------- Look ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FText Label = FText::FromString(TEXT("Button"));

	/** Plate size in cm: X = thickness, Y = width, Z = height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FVector ButtonSize = FVector(4.f, 40.f, 12.f);

	/** Letter height (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TextSize = 7.f;

	/** How deep the 3D letters are (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TextDepth = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor TextColor = FColor(255, 214, 140);

	/** Colour of the letter sides (back layers). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor TextSideColor = FColor(120, 72, 28);

	/** Text colour while a hand is on the button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor HoverColor = FColor(255, 245, 210);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bShowPlate = true;

	/** Plate material (default: brass made by Repair.BuildMenuLevel). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSoftObjectPtr<UMaterialInterface> PlateMaterial;

	// ---------- Behaviour ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	ERepairMenuAction Action = ERepairMenuAction::None;

	/** Off = only a label (cannot be pressed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bPressable = true;

	/** VR: press by pushing the hand into the button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bTouchToPress = true;

	/** Extra room around the plate for the touch (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TouchMargin = 3.f;

	/** Seconds before it can be pressed again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float PressCooldown = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu|Audio")
	TArray<TObjectPtr<USoundBase>> PressSounds;

	UPROPERTY(BlueprintAssignable, Category = "Repair|Menu")
	FRepairMenuButtonEvent OnPressed;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Menu|State")
	bool bMenuVisible = true;

	/** Changes the text (all layers). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void SetLabel(const FText& NewLabel);

	/** Shows / hides the button (hidden = no collision, no touch). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void SetMenuVisible(bool bVisible);

	/** Presses the button (sound, little push, OnPressed). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void Press();

	/** Applies size / text / colours to the components (also called in the editor). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Menu")
	void RefreshLook();

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override {}
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateTouchTimer();
	void TouchCheck();
	bool IsHandInside(const URepairHandComponent* Hand) const;
	void SetTextColor(const FColor& Front);
	void EndPushAnim();

	FTimerHandle TouchTimer;
	FTimerHandle PushTimer;
	float LastPressTime = -100.f;
	bool bLeftInside = true;
	bool bRightInside = true;
	bool bHovered = false;
};
