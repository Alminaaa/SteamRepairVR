// SteamRepairVR - Main menu logic.

#include "RepairMainMenu.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "RepairAudio.h"
#include "RepairMenuButton.h"
#include "RepairSettings.h"
#include "RepairSettingsPanel.h"
#include "RepairVRInputComponent.h"

ARepairMainMenu::ARepairMainMenu()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	GameLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_MainLevel.L_MainLevel")));
}

void ARepairMainMenu::BeginPlay()
{
	Super::BeginPlay();

	for (TActorIterator<ARepairMenuButton> It(GetWorld()); It; ++It)
	{
		ARepairMenuButton* Button = *It;
		const ERepairMenuAction Action = Button->Action;
		if (Action == ERepairMenuAction::StartGame || Action == ERepairMenuAction::Settings || Action == ERepairMenuAction::Quit)
		{
			Button->OnPressed.AddDynamic(this, &ARepairMainMenu::HandleButton);
			MainButtons.Add(Button);
		}
	}
	for (TActorIterator<ARepairSettingsPanel> It(GetWorld()); It; ++It)
	{
		SettingsPanel = *It;
		SettingsPanel->OnBack.AddDynamic(this, &ARepairMainMenu::HandleSettingsBack);
		break;
	}
	if (MainButtons.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MainMenu] no Start / Settings / Quit buttons in the level"));
	}

	URepairSettingsLibrary::ApplyAll(this);

	// The pawn may not exist yet: try a few times.
	LockPlayer();

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(1.f, 0.f, FadeDuration, FLinearColor::Black, false, false);
	}
}

void ARepairMainMenu::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LockTimer);
	GetWorldTimerManager().ClearTimer(StartTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairMainMenu::LockPlayer()
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	URepairVRInputComponent* VRInput = Pawn ? Pawn->FindComponentByClass<URepairVRInputComponent>() : nullptr;
	if (VRInput)
	{
		VRInput->SetMovementLocked(true);
		VRInput->bPauseMenuEnabled = false;
		return;
	}
	if (Pawn || ++LockAttempts > 40)
	{
		return; // FP pawn (no VR input) or no pawn at all
	}
	GetWorldTimerManager().SetTimer(LockTimer, this, &ARepairMainMenu::LockPlayer, 0.25f, false);
}

void ARepairMainMenu::ShowMainButtons(bool bShow)
{
	for (ARepairMenuButton* Button : MainButtons)
	{
		if (IsValid(Button))
		{
			Button->SetMenuVisible(bShow);
		}
	}
}

void ARepairMainMenu::HandleButton(ARepairMenuButton* Button)
{
	if (!Button || bStarting)
	{
		return;
	}
	switch (Button->Action)
	{
	case ERepairMenuAction::StartGame:
	{
		bStarting = true;
		ShowMainButtons(false);
		// New game: day 1, play time from zero. Settings stay.
		if (UGameplayStatics::DoesSaveGameExist(ProgressSaveSlot, 0))
		{
			UGameplayStatics::DeleteGameInSlot(ProgressSaveSlot, 0);
		}
		RepairAudio::PlayRandom2D(this, StartSounds);
		if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Camera->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
		}
		GetWorldTimerManager().SetTimer(StartTimer, this, &ARepairMainMenu::OpenGameLevel, FadeDuration + 0.1f, false);
		break;
	}
	case ERepairMenuAction::Settings:
		if (SettingsPanel)
		{
			ShowMainButtons(false);
			SettingsPanel->ShowPanel(true);
		}
		break;
	case ERepairMenuAction::Quit:
		UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
		break;
	default:
		break;
	}
}

void ARepairMainMenu::HandleSettingsBack()
{
	ShowMainButtons(true);
}

void ARepairMainMenu::OpenGameLevel()
{
	if (!GameLevel.IsNull() && FPackageName::DoesPackageExist(GameLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, GameLevel);
		return;
	}
	UE_LOG(LogTemp, Error, TEXT("[MainMenu] Game Level is not set or does not exist"));
	bStarting = false;
	ShowMainButtons(true);
	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(1.f, 0.f, 0.3f, FLinearColor::Black, false, false);
	}
}
