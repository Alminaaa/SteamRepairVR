// SteamRepairVR - Day manager.

#include "RepairDayManager.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "RepairAudio.h"
#include "RepairDayPlan.h"
#include "RepairDrawer.h"
#include "RepairEndScreen.h"
#include "RepairExitDoor.h"
#include "RepairDuckHunt.h"
#include "EngineUtils.h"
#include "RepairHatch.h"
#include "RepairInteractButton.h"
#include "RepairSaveGame.h"
#include "RepairTool.h"
#include "RepairableBase.h"

ARepairDayManager::ARepairDayManager()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ARepairDayManager::BeginPlay()
{
	Super::BeginPlay();

	LoadProgress();
	ApplyToolLocks();
	DayStartTime = GetWorld()->GetTimeSeconds();

	if (Hatch)
	{
		Hatch->HatchClosed.AddDynamic(this, &ARepairDayManager::HandleHatchClosed);
	}
	else
	{
		Message(TEXT("No Hatch selected on the day manager!"), FColor::Red);
	}

	if (ExitDoor)
	{
		ExitDoor->Activated.AddDynamic(this, &ARepairDayManager::HandleExitDoor);
	}
	else
	{
		Message(TEXT("No Exit Door selected on the day manager!"), FColor::Red);
	}

	// Fade in from black.
	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(1.f, 0.f, FadeDuration, FLinearColor::Black, false, false);
	}

	RepairAudio::PlayRandom2D(this, DayStartSounds);
	Message(FString::Printf(TEXT("Day %d started - %d orders today"), CurrentDay, GetItemsTotalToday()), FColor::Cyan);
	if (!DayPlan)
	{
		Message(TEXT("No Day Plan selected on the day manager!"), FColor::Red);
	}
	ReceiveDayStarted(CurrentDay);

	if (GetItemsTotalToday() == 0)
	{
		CompleteDay();
	}
	else
	{
		GetWorldTimerManager().SetTimer(ItemTimer, this, &ARepairDayManager::SpawnNextItem, FadeDuration + DelayBeforeFirstItem, false);
	}
}

void ARepairDayManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ItemTimer);
	GetWorldTimerManager().ClearTimer(EndTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairDayManager::Message(const FString& Text, const FColor& Color) const
{
	UE_LOG(LogTemp, Log, TEXT("[Day] %s"), *Text);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, FString::Printf(TEXT("[Day] %s"), *Text));
	}
}

// ------------------------------------------------------------
// Plan / save
// ------------------------------------------------------------
const FRepairDayDefinition* ARepairDayManager::GetToday() const
{
	return DayPlan ? DayPlan->GetDay(CurrentDay) : nullptr;
}

int32 ARepairDayManager::GetItemsTotalToday() const
{
	const FRepairDayDefinition* Today = GetToday();
	return Today ? Today->Items.Num() : 0;
}

bool ARepairDayManager::IsLastDay() const
{
	return !DayPlan || CurrentDay >= DayPlan->GetNumDays();
}

void ARepairDayManager::LoadProgress()
{
	CurrentDay = 1;
	TotalRepairedSaved = 0;
	TotalPlaySecondsSaved = 0.f;

	if (bResetSaveOnStart)
	{
		ResetProgress();
		return;
	}

	if (UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0))
	{
		if (const URepairSaveGame* Save = Cast<URepairSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, 0)))
		{
			CurrentDay = FMath::Max(1, Save->CurrentDay);
			TotalRepairedSaved = Save->TotalRepaired;
			TotalPlaySecondsSaved = Save->TotalPlaySeconds;
		}
	}

	// An old save past the end of the plan: play the last day.
	if (DayPlan && DayPlan->GetNumDays() > 0)
	{
		CurrentDay = FMath::Clamp(CurrentDay, 1, DayPlan->GetNumDays());
	}
}

void ARepairDayManager::SaveProgress(int32 NextDay)
{
	URepairSaveGame* Save = Cast<URepairSaveGame>(UGameplayStatics::CreateSaveGameObject(URepairSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->CurrentDay = NextDay;
	Save->TotalRepaired = TotalRepairedSaved + RepairedToday;
	Save->TotalPlaySeconds = GetTotalPlaySeconds();
	UGameplayStatics::SaveGameToSlot(Save, SaveSlotName, 0);
}

void ARepairDayManager::RestartDay()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;

	// Same day again; today's repairs do not count, the time spent does.
	URepairSaveGame* Save = Cast<URepairSaveGame>(UGameplayStatics::CreateSaveGameObject(URepairSaveGame::StaticClass()));
	if (Save)
	{
		Save->CurrentDay = CurrentDay;
		Save->TotalRepaired = TotalRepairedSaved;
		Save->TotalPlaySeconds = GetTotalPlaySeconds();
		UGameplayStatics::SaveGameToSlot(Save, SaveSlotName, 0);
	}

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
	}
	FTimerDelegate Reload = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
		UGameplayStatics::OpenLevel(this, FName(*LevelName));
	});
	GetWorldTimerManager().SetTimer(EndTimer, Reload, FadeDuration + 0.2f, false);
}

float ARepairDayManager::GetTotalPlaySeconds() const
{
	const UWorld* World = GetWorld();
	const float Today = World ? FMath::Max(0.f, World->GetTimeSeconds() - DayStartTime) : 0.f;
	return TotalPlaySecondsSaved + Today;
}

void ARepairDayManager::ResetProgress()
{
	if (UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0))
	{
		UGameplayStatics::DeleteGameInSlot(SaveSlotName, 0);
	}
	CurrentDay = 1;
	TotalRepairedSaved = 0;
	TotalPlaySecondsSaved = 0.f;
	UE_LOG(LogTemp, Log, TEXT("[Day] save reset"));
}

void ARepairDayManager::ApplyToolLocks()
{
	// Tools introduced on any day up to today are available; the rest are hidden.
	const bool bAllTools = !DayPlan || !DayPlan->UsesToolUnlocks();
	const FGameplayTagContainer Available = DayPlan ? DayPlan->GetToolsAvailableOnDay(CurrentDay) : FGameplayTagContainer();

	for (TActorIterator<ARepairTool> It(GetWorld()); It; ++It)
	{
		ARepairTool* Tool = *It;
		const bool bUnlocked = bAllTools || !Tool->ToolTag.IsValid() || Available.HasTagExact(Tool->ToolTag);
		Tool->SetToolLocked(!bUnlocked);
	}

	if (const FRepairDayDefinition* Today = GetToday())
	{
		if (!Today->NewTools.IsEmpty())
		{
			Message(FString::Printf(TEXT("New tool today: %s"), *Today->NewTools.ToStringSimple()), FColor::Cyan);
		}
	}
}

// ------------------------------------------------------------
// Orders
// ------------------------------------------------------------
void ARepairDayManager::SpawnNextItem()
{
	const FRepairDayDefinition* Today = GetToday();
	if (!Today || bDayComplete || CurrentItem.IsValid())
	{
		return;
	}
	if (!Today->Items.IsValidIndex(NextItemIndex))
	{
		return;
	}

	const FRepairDayItem& Order = Today->Items[NextItemIndex];
	TSubclassOf<ARepairableBase> ItemClass = Order.Item;
	++NextItemIndex;

	ARepairableBase* Item = nullptr;
	if (Hatch)
	{
		Item = Hatch->SpawnItem(ItemClass);
	}
	else if (ItemClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Item = GetWorld()->SpawnActor<ARepairableBase>(ItemClass, GetActorTransform(), Params);
	}

	if (!Item)
	{
		Message(TEXT("Order could not be spawned (empty class in the day plan?) - skipped"), FColor::Red);
		++ItemsDeliveredToday;
		if (ItemsDeliveredToday >= GetItemsTotalToday())
		{
			CompleteDay();
		}
		else
		{
			GetWorldTimerManager().SetTimer(ItemTimer, this, &ARepairDayManager::SpawnNextItem, DelayBetweenItems, false);
		}
		return;
	}

	CurrentItem = Item;
	SpawnSpareParts(Order.SpareParts);
	const FVector SoundLocation = Hatch ? Hatch->GetActorLocation() : GetActorLocation();
	RepairAudio::PlayRandomAt(this, ItemArrivedSounds, SoundLocation);
	Message(FString::Printf(TEXT("New order in the hatch: %s (%d / %d)"), *Item->GetName(), NextItemIndex, GetItemsTotalToday()), FColor::Cyan);
	ReceiveItemArrived(Item);
}

void ARepairDayManager::SpawnSpareParts(const TArray<TSubclassOf<ARepairPart>>& Spares)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	int32 Index = 0;
	for (const TSubclassOf<ARepairPart>& SpareClass : Spares)
	{
		if (!SpareClass)
		{
			continue;
		}

		FVector Location = GetActorLocation() + FVector(0.f, Index * 10.f, 0.f);
		if (!SpareDrawer && Hatch)
		{
			Location = Hatch->GetActorLocation() + Hatch->GetActorRightVector() * (40.f + Index * 10.f) + FVector(0.f, 0.f, 20.f);
		}
		++Index;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ARepairPart* Spare = World->SpawnActor<ARepairPart>(SpareClass, FTransform(Location), Params);
		if (Spare && SpareDrawer)
		{
			SpareDrawer->StoreSpare(Spare);
		}
	}

	if (Index > 0)
	{
		Message(FString::Printf(TEXT("%d spare part(s) in the drawer"), Index), FColor::Cyan);
	}
}

void ARepairDayManager::HandleHatchClosed()
{
	if (!Hatch || bEnding)
	{
		return;
	}

	const TArray<ARepairableBase*> Delivered = Hatch->GetDeliverableItems();
	if (Delivered.Num() == 0)
	{
		return;
	}

	for (ARepairableBase* Item : Delivered)
	{
		const bool bRepaired = Item->bIsRepaired;
		++ItemsDeliveredToday;
		if (bRepaired)
		{
			++RepairedToday;
		}

		Message(FString::Printf(TEXT("Handed in: %s (%s)"), *Item->GetName(), bRepaired ? TEXT("repaired") : TEXT("NOT repaired - not counted")),
			bRepaired ? FColor::Green : FColor::Orange);
		RepairAudio::PlayRandomAt(this, bRepaired ? ApprovedSounds : RejectedSounds, Hatch->GetActorLocation());
		ReceiveItemDelivered(Item, bRepaired);

		if (CurrentItem.Get() == Item)
		{
			CurrentItem = nullptr;
		}
		Item->DestroyWithAttachedParts();
	}

	if (ItemsDeliveredToday >= GetItemsTotalToday())
	{
		CompleteDay();
	}
	else if (!CurrentItem.IsValid())
	{
		GetWorldTimerManager().SetTimer(ItemTimer, this, &ARepairDayManager::SpawnNextItem, DelayBetweenItems, false);
	}
}

void ARepairDayManager::CompleteDay()
{
	if (bDayComplete || bDuckHuntRunning)
	{
		return;
	}

	// Hunt day: the duck hunt comes first, the door stays locked until the duck is found.
	if (!bDuckHuntDone && DuckHuntDays.Contains(CurrentDay))
	{
		if (!DuckHunt)
		{
			for (TActorIterator<ARepairDuckHunt> It(GetWorld()); It; ++It)
			{
				DuckHunt = *It;
				break;
			}
		}
		if (DuckHunt)
		{
			bDuckHuntRunning = true;
			Message(TEXT("Duck hunt!"), FColor::Red);
			DuckHunt->StartHunt(this);
			return;
		}
	}

	bDayComplete = true;
	if (ARepairExitDoor* SubDoor = Cast<ARepairExitDoor>(ExitDoor))
	{
		SubDoor->SetCanOpen(true); // the wheel can be turned now
	}
	RepairAudio::PlayRandom2D(this, DayCompleteSounds);
	Message(FString::Printf(TEXT("Day %d done: %d / %d repaired. Use the door to %s."), CurrentDay, RepairedToday, GetItemsTotalToday(),
		IsLastDay() ? TEXT("finish the shift") : TEXT("end the day")), FColor::Yellow);
	ReceiveDayCompleted(CurrentDay, RepairedToday, GetItemsTotalToday());
}

void ARepairDayManager::OnDuckHuntFinished(bool bFound)
{
	bDuckHuntRunning = false;
	if (bFound)
	{
		bDuckHuntDone = true;
		CompleteDay(); // bell, door can be opened
	}
	else
	{
		RestartDay(); // same day again
	}
}

// ------------------------------------------------------------
// End of day
// ------------------------------------------------------------
void ARepairDayManager::HandleExitDoor(ARepairInteractButton* Button)
{
	if (bEnding)
	{
		return;
	}
	if (!bDayComplete)
	{
		RepairAudio::PlayRandomAt(this, DoorLockedSounds, Button ? Button->GetActorLocation() : GetActorLocation());
		Message(FString::Printf(TEXT("Not done yet (%d / %d handed in)"), ItemsDeliveredToday, GetItemsTotalToday()), FColor::Orange);
		return;
	}
	EndDay();
}

void ARepairDayManager::EndDay()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;

	RepairAudio::PlayRandom2D(this, DayEndSounds);
	ReceiveDayEnding(CurrentDay);
	Message(FString::Printf(TEXT("Day %d over"), CurrentDay), FColor::Cyan);

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
	}
	GetWorldTimerManager().SetTimer(EndTimer, this, &ARepairDayManager::FinishDayTransition, FadeDuration + 0.2f, false);
}

void ARepairDayManager::FinishDayTransition()
{
	if (IsLastDay())
	{
		// The week is over: next start = day 1, show the end screen.
		const int32 Total = TotalRepairedSaved + RepairedToday;
		const float PlaySeconds = GetTotalPlaySeconds();
		ResetProgress();
		Message(FString::Printf(TEXT("Shift complete - %d objects repaired in total"), Total), FColor::Green);
		ReceiveGameFinished(Total);
		if (EndScreen)
		{
			EndScreen->SetPlayTime(PlaySeconds);
			EndScreen->ShowEndScreen();
			return;
		}
		Message(TEXT("No End Screen selected on the day manager - restarting"), FColor::Orange);
		const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
		UGameplayStatics::OpenLevel(this, FName(*LevelName));
		return;
	}

	SaveProgress(CurrentDay + 1);

	// Reload the same level: everything starts clean for the next day.
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}
