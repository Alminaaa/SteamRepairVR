// SteamRepairVR - End of the game ("Shift Complete").
//
// Place ONE in the level, somewhere away from the workshop (e.g. a dark empty area).
// It is hidden during play. After the last day the day manager fades out, moves the
// player to PlayerPoint, shows the message and the "Main Menu" button, and fades in.
// Grabbing the button (grip / left click) opens MainMenuLevel (empty = restart from day 1).
// TimeText shows the total play time (all days); it is only visible here, never during play.
// The player cannot walk while the end screen is shown (grabbing the button still works).
//
// Layout (actor origin = floor under the screen, text faces the actor's +X):
//   MessageText / SubText : the message, at head height
//   Button + ButtonLabel  : the "Main Menu" button
//   PlayerPoint           : where the player stands (in front, +X), facing the text

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairEndScreen.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UArrowComponent;
class USoundBase;
class URepairHandComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairEndScreen : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairEndScreen();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UTextRenderComponent> MessageText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UTextRenderComponent> SubText;

	/** "Your time: ..." */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UTextRenderComponent> TimeText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UStaticMeshComponent> Button;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UTextRenderComponent> ButtonLabel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|End")
	TObjectPtr<UArrowComponent> PlayerPoint;

	/** Level opened by the Main Menu button (default L_MainMenu). Empty = reload this level (starts again from day 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|End")
	TSoftObjectPtr<UWorld> MainMenuLevel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|End")
	float FadeDuration = 1.f;

	/** Text before the time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|End")
	FString TimePrefix = TEXT("Your time: ");

	/** Total play time in seconds (set by the day manager). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|End|State")
	float PlaySeconds = 0.f;

	/** Writes the play time on the screen ("Your time: 12:34" or "1:02:03"). */
	UFUNCTION(BlueprintCallable, Category = "Repair|End")
	void SetPlayTime(float Seconds);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|End|Audio")
	TArray<TObjectPtr<USoundBase>> ShowSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|End|Audio")
	TArray<TObjectPtr<USoundBase>> ButtonSounds;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|End|State")
	bool bShown = false;

	/** Moves the player here and shows the screen. */
	UFUNCTION(BlueprintCallable, Category = "Repair|End")
	void ShowEndScreen();

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override { return bShown && !bLeaving; }
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override {}
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|End", meta = (DisplayName = "Receive End Screen Shown"))
	void ReceiveEndScreenShown();

private:
	void OpenMenu();

	bool bLeaving = false;
	FTimerHandle LeaveTimer;
};
