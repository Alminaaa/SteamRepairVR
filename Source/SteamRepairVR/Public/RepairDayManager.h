// SteamRepairVR - Day manager (place ONE in the workshop level).
//
// Day flow:
//   screen fades in -> (delay) ding -> an order appears in the hatch
//   -> the player opens the hatch, repairs the object, puts it back, CLOSES the hatch
//   (the order's spare parts appear in the Spare Drawer at the same time)
//   -> handed in: approved sound if repaired (counted), rejected sound if not (not counted)
//   -> next order with a ding ... -> all orders of the day handed in -> bell -> exit door
//   (a RepairExitDoor: turn the wheel, then pull the door open; it only turns after the bell)
//   -> door: day end sound, screen fades out, progress is saved, the level reloads (next day).
//   After the LAST day the door shows the End Screen instead and the save is reset.
//
// Tools: a tool is available from the day the plan introduces it (hidden before that).
//
// Setup: pick the Day Plan asset, the Hatch, the Exit Door (a RepairInteractButton),
// the Spare Drawer and the End Screen in the details panel. Sounds are optional lists.
// "Reset Save On Start" starts from day 1 every time (testing).
// No Tick: everything is timers and events.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairDayManager.generated.h"

class URepairDayPlan;
class ARepairHatch;
class ARepairInteractButton;
class ARepairableBase;
class ARepairDrawer;
class ARepairEndScreen;
class ARepairPart;
class ARepairDuckHunt;
class USoundBase;
struct FRepairDayDefinition;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairDayManager : public AActor
{
	GENERATED_BODY()

public:
	ARepairDayManager();

	// ---------- References ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<URepairDayPlan> DayPlan;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<ARepairHatch> Hatch;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<ARepairInteractButton> ExitDoor;

	/** Spare parts of each order appear in this drawer. Empty = next to the hatch. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<ARepairDrawer> SpareDrawer;

	/** Shown after the last day. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<ARepairEndScreen> EndScreen;

	/** Duck hunt screen (empty = the one in the level, if any). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Repair|Day")
	TObjectPtr<ARepairDuckHunt> DuckHunt;

	/** Days that end with the duck hunt (after the last order, before the door opens). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day")
	TArray<int32> DuckHuntDays = { 2 };

	// ---------- Settings ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Day")
	FString SaveSlotName = TEXT("TinkerTangleSave");

	/** Testing: ignore the save and start from day 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day")
	bool bResetSaveOnStart = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day")
	float FadeDuration = 1.5f;

	/** Wait after the fade in before the first order arrives (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day")
	float DelayBeforeFirstItem = 2.f;

	/** Wait after a hand-in before the next order arrives (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day")
	float DelayBetweenItems = 2.f;

	// ---------- Audio ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> DayStartSounds;

	/** "Ding": a new order is in the hatch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> ItemArrivedSounds;

	/** Handed in repaired. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> ApprovedSounds;

	/** Handed in NOT repaired. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> RejectedSounds;

	/** Bell: all work of the day is done. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> DayCompleteSounds;

	/** The door was used to end the day. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> DayEndSounds;

	/** The door was used too early. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Day|Audio")
	TArray<TObjectPtr<USoundBase>> DoorLockedSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Day|State")
	int32 CurrentDay = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Day|State")
	int32 ItemsDeliveredToday = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Day|State")
	int32 RepairedToday = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Day|State")
	bool bDayComplete = false;

	// ---------- Functions ----------

	UFUNCTION(BlueprintPure, Category = "Repair|Day")
	int32 GetItemsTotalToday() const;

	/** Is today the last day of the plan? */
	UFUNCTION(BlueprintPure, Category = "Repair|Day")
	bool IsLastDay() const;

	/** Deletes the save (next start = day 1). */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Repair|Day")
	void ResetProgress();

	/** In-game menu: start today again (today's work is lost, play time is kept). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Day")
	void RestartDay();

	/** Ends the day right away (testing / scripted use). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Day")
	void EndDay();

	/** Called by the duck hunt: found = the day goes on, not found = the day starts again. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Day")
	void OnDuckHuntFinished(bool bFound);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---------- Blueprint events ----------

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Day Started"))
	void ReceiveDayStarted(int32 Day);

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Item Arrived"))
	void ReceiveItemArrived(ARepairableBase* Item);

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Item Delivered"))
	void ReceiveItemDelivered(ARepairableBase* Item, bool bWasRepaired);

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Day Completed"))
	void ReceiveDayCompleted(int32 Day, int32 Repaired, int32 Total);

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Day Ending"))
	void ReceiveDayEnding(int32 Day);

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Day", meta = (DisplayName = "Receive Game Finished"))
	void ReceiveGameFinished(int32 TotalRepaired);

private:
	const FRepairDayDefinition* GetToday() const;
	void LoadProgress();
	void SaveProgress(int32 NextDay);
	void ApplyToolLocks();
	void SpawnNextItem();
	void SpawnSpareParts(const TArray<TSubclassOf<ARepairPart>>& Spares);
	void CompleteDay();
	void FinishDayTransition();
	void Message(const FString& Text, const FColor& Color = FColor::White) const;

	UFUNCTION()
	void HandleHatchClosed();

	UFUNCTION()
	void HandleExitDoor(ARepairInteractButton* Button);

	/** Play time so far (finished days + this day), seconds. */
	float GetTotalPlaySeconds() const;

	int32 NextItemIndex = 0;
	int32 TotalRepairedSaved = 0;
	float TotalPlaySecondsSaved = 0.f;
	float DayStartTime = 0.f;
	bool bEnding = false;
	bool bDuckHuntRunning = false;
	bool bDuckHuntDone = false;

	/** The order currently on the table (not yet handed in). */
	TWeakObjectPtr<ARepairableBase> CurrentItem;

	FTimerHandle ItemTimer;
	FTimerHandle EndTimer;
};
