// SteamRepairVR - Duck hunt mini game + the wall screen it is shown on.
//
// Put ONE on the wall of the workshop (+X towards the room). The day manager starts it when
// all orders of a hunt day are done (Duck Hunt Days, default day 2), before the door opens:
//   - the room lights turn red,
//   - the screen shows the splash art of one random duck (of the ducks in the room) and the
//     message "If you don't find me in the room in 1 minute ...",
//   - a countdown at the top centre of the screen: white, red in the last WarningTime seconds.
// The player has TimeLimit seconds to find that duck and click it 3 times (its special
// interaction). Found -> timer stops, lights back, the day goes on (door can be opened).
// Not found -> the day starts again (same day, today's work lost).
// The door stays locked while the hunt runs. No tick: a 0.1 s timer only while it runs.
//
// Setup in the Blueprint / level:
//   ScreenMesh   = the screen model (frame).
//   SplashImage  = a plane on the screen face; its material must have a Texture Parameter
//                  named "SplashArt" (Splash Param Name), e.g. Unlit, Texture -> Emissive.
//   MessageText / TimerText = move them on the screen face.
//   Ducks        = optional: the ducks to choose from (empty = every duck in the level).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairDuckHunt.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;
class ULightComponent;
class USoundBase;
class UAudioComponent;
class ARepairDuck;
class ARepairDayManager;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairDuckHunt : public AActor
{
	GENERATED_BODY()

public:
	ARepairDuckHunt();

	// ---------- Components ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck Hunt")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck Hunt")
	TObjectPtr<UStaticMeshComponent> ScreenMesh;

	/** Shows the duck's splash art (material with a "SplashArt" texture parameter). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck Hunt")
	TObjectPtr<UStaticMeshComponent> SplashImage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck Hunt")
	TObjectPtr<UTextRenderComponent> MessageText;

	/** Countdown, top centre of the screen. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck Hunt")
	TObjectPtr<UTextRenderComponent> TimerText;

	// ---------- Settings ----------

	/** Ducks to choose from. Empty = every duck in the level that Can Be Hunt Target. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Duck Hunt")
	TArray<TObjectPtr<ARepairDuck>> Ducks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt", meta = (ClampMin = "5.0"))
	float TimeLimit = 60.f;

	/** The countdown turns red for the last seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt", meta = (ClampMin = "0.0"))
	float WarningTime = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FText Message = FText::FromString(TEXT("If you don't find me in the room in 1 minute\nyour day progression will be reset"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FText FoundMessage = FText::FromString(TEXT("You found me!"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FText FailMessage = FText::FromString(TEXT("Too late... the day starts again"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FColor TimerColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FColor WarningColor = FColor::Red;

	/** Texture parameter of the SplashImage material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FName SplashParamName = TEXT("SplashArt");

	/** Room lights turn this colour during the hunt (Movable / Stationary lights only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	bool bTurnLightsRed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FLinearColor AlarmLightColor = FLinearColor(1.f, 0.05f, 0.03f);

	/** Lights with this actor tag keep their colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt")
	FName KeepLightTag = TEXT("NoAlarm");

	/** Seconds the result stays on the screen before the day goes on / restarts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt", meta = (ClampMin = "0.0"))
	float ResultTime = 3.f;

	// ---------- Audio ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Audio")
	TArray<TObjectPtr<USoundBase>> StartSounds;

	/** Loops during the hunt (alarm / tension music). Set Looping on the sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Audio")
	TObjectPtr<USoundBase> HuntLoopSound;

	/** When the last WarningTime seconds start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Audio")
	TArray<TObjectPtr<USoundBase>> WarningSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Audio")
	TArray<TObjectPtr<USoundBase>> FoundSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Audio")
	TArray<TObjectPtr<USoundBase>> FailSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck Hunt|State")
	bool bRunning = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck Hunt|State")
	TObjectPtr<ARepairDuck> TargetDuck;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck Hunt|State")
	float TimeLeft = 0.f;

	/** Starts the hunt. The day manager is told the result (can be null for testing). */
	UFUNCTION(BlueprintCallable, Category = "Duck Hunt")
	void StartHunt(ARepairDayManager* InDayManager);

	// ---------- Testing ----------

	/** TEST: start the hunt by itself a few seconds after Play (no need to play to day 2).
	 *  The result does not touch the day (no restart, no door); untick before the final build. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Test")
	bool bTestStartOnPlay = false;

	/** Seconds after Play before the test hunt starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck Hunt|Test", meta = (ClampMin = "0.0"))
	float TestStartDelay = 3.f;

	/** Testing: start it from the Details panel while playing. */
	UFUNCTION(CallInEditor, Category = "Duck Hunt")
	void TestStartHunt() { StartHunt(nullptr); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck Hunt", meta = (DisplayName = "On Hunt Started"))
	void ReceiveHuntStarted(ARepairDuck* Target);

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck Hunt", meta = (DisplayName = "On Hunt Ended"))
	void ReceiveHuntEnded(bool bFound);

private:
	void GatherDucks(TArray<ARepairDuck*>& Out) const;
	void CountdownStep();
	void UpdateTimerText();
	void Finish(bool bFound);
	void ReportResult();
	void SetAlarmLights(bool bOn);
	void ShowScreen(bool bShow);

	UFUNCTION()
	void HandleDuckSpecial(ARepairDuck* Duck);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SplashMID;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopAudio;

	TWeakObjectPtr<ARepairDayManager> DayManager;
	TArray<TWeakObjectPtr<ULightComponent>> AlarmLights;
	TArray<FLinearColor> AlarmLightColors;

	FTimerHandle CountdownTimer;
	FTimerHandle TestStartTimer;
	FTimerHandle ResultTimer;
	bool bWarned = false;
	bool bLastResultFound = false;
	float EndTime = 0.f;
};
