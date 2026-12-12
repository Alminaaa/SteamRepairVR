// SteamRepairVR - 3D menu button (main menu, in-game menu, settings).
//
// Make Blueprints from this class and put your own meshes in them:
//   - Add your Static Meshes UNDER "PushRoot": they move in a little when pressed.
//   - Size "PressArea" (the box) around the button: that is where the hand presses / grabs.
//     (Untick Auto Press Area first, otherwise it follows Button Size.)
//   - Untick Show Plate (the default brass plate) and Show Text if your mesh has its own look.
//   - Set Action (Start Game, Settings, Quit, the settings actions...).
// Pressing it:
//   VR : push the hand into PressArea, or grip it.
//   FP : left click.
// Blueprint events: On Button Pressed, On Hover Changed, On Label Changed (for your own text).
// The menu that owns the button listens to OnPressed and does the Action.
// Put the actor's +X towards the player. No tick: a short touch timer runs only while visible.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairMenuButton.generated.h"

class UBoxComponent;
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
	CycleSpeed,
	/** Not pressable: shows "Master Volume: 80%". */
	MasterLabel,
	/** Not pressable: shows "Music Volume: 70%". */
	MusicLabel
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

	/** Everything under this moves in a little when the button is pressed. Put your meshes here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TObjectPtr<USceneComponent> PushRoot;

	/** Where the hand presses / grabs and the FP click hits. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TObjectPtr<UBoxComponent> PressArea;

	/** Default brass plate (turn off with Show Plate when you use your own mesh). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** [0] = front layer, the rest go backwards for the 3D look. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Menu")
	TArray<TObjectPtr<UTextRenderComponent>> TextLayers;

	// ---------- Look ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FText Label = FText::FromString(TEXT("Button"));

	/** Settings values: text written before the value (empty = default, e.g. "Master Volume: "). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FString LabelPrefix;

	/** Plate size in cm: X = thickness, Y = width, Z = height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FVector ButtonSize = FVector(4.f, 40.f, 12.f);

	/** PressArea follows Button Size. Untick to size the PressArea box yourself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bAutoPressArea = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bShowPlate = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bShowText = true;

	/** Letter height (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TextSize = 7.f;

	/** How deep the 3D letters are (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TextDepth = 1.2f;

	/** Text position (cm) relative to the button centre (X towards the player). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FVector TextOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor TextColor = FColor(255, 214, 140);

	/** Colour of the letter sides (back layers). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor TextSideColor = FColor(120, 72, 28);

	/** Text colour while a hand is on the button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	FColor HoverColor = FColor(255, 245, 210);

	/** Plate material (default: brass made by Repair.BuildMenuLevel, if it exists). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	TSoftObjectPtr<UMaterialInterface> PlateMaterial;

	// ---------- Behaviour ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	ERepairMenuAction Action = ERepairMenuAction::None;

	/** Off = only a label (cannot be pressed). Value labels are never pressable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bPressable = true;

	/** VR: press by pushing the hand into the PressArea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	bool bTouchToPress = true;

	/** Extra room around the PressArea for the touch (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float TouchMargin = 2.f;

	/** How far PushRoot moves in when pressed (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float PressDepth = 1.f;

	/** Seconds before it can be pressed again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu")
	float PressCooldown = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Menu|Audio")
	TArray<TObjectPtr<USoundBase>> PressSounds;

	UPROPERTY(BlueprintAssignable, Category = "Repair|Menu")
	FRepairMenuButtonEvent OnPressed;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Menu|State")
	bool bMenuVisible = true;

	/** Changes the text (all layers) and calls On Label Changed. */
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

	/** True for the actions that can be pressed (value labels are not). */
	bool CanBePressed() const;

	// ---------- Blueprint events ----------

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Menu", meta = (DisplayName = "On Button Pressed"))
	void ReceivePressed();

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Menu", meta = (DisplayName = "On Hover Changed"))
	void ReceiveHoverChanged(bool bIsHovered);

	/** For your own text (e.g. a Text 3D component): the settings write values here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Menu", meta = (DisplayName = "On Label Changed"))
	void ReceiveLabelChanged(const FText& NewLabel);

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
