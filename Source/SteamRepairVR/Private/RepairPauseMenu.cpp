// SteamRepairVR - In-game menu.

#include "RepairPauseMenu.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "RepairDayManager.h"
#include "RepairMenuButton.h"
#include "RepairSettingsPanel.h"

ARepairPauseMenu::ARepairPauseMenu()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	MainMenuLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu")));
	ButtonClass = ARepairMenuButton::StaticClass();
}

void ARepairPauseMenu::OpenFor(APawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}

	// In front of the head, horizontal direction only, facing the player (+X towards them).
	const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	const FVector Eyes = Camera ? Camera->GetComponentLocation() : Pawn->GetActorLocation();
	const float Yaw = Camera ? Camera->GetComponentRotation().Yaw : Pawn->GetActorRotation().Yaw;
	const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
	SetActorLocationAndRotation(Eyes + Forward * DistanceFromHead - FVector(0.f, 0.f, BelowEyes), FRotator(0.f, Yaw + 180.f, 0.f));

	const float Row = 17.f * MenuScale;
	AddButton(TEXT("Resume"), Row * 1.5f, (int32)ERepairMenuAction::Resume);
	AddButton(TEXT("Restart Day"), Row * 0.5f, (int32)ERepairMenuAction::RestartDay);
	AddButton(TEXT("Main Menu"), -Row * 0.5f, (int32)ERepairMenuAction::MainMenu);
	AddButton(TEXT("Settings"), -Row * 1.5f, (int32)ERepairMenuAction::Settings);

	// Settings panel at the same spot, hidden until "Settings".
	if (UWorld* World = GetWorld())
	{
		ARepairSettingsPanel* Panel = World->SpawnActorDeferred<ARepairSettingsPanel>(ARepairSettingsPanel::StaticClass(), GetActorTransform(), this);
		if (Panel)
		{
			Panel->PanelScale = MenuScale;
			Panel->ButtonClass = ButtonClass;
			Panel->bStartHidden = true;
			Panel->FinishSpawning(GetActorTransform());
			Panel->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
			Panel->OnBack.AddDynamic(this, &ARepairPauseMenu::HandleSettingsBack);
			SettingsPanel = Panel;
		}
	}
}

ARepairMenuButton* ARepairPauseMenu::AddButton(const FString& Text, float Z, int32 ActionValue)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const FTransform Where = FTransform(FVector(0.f, 0.f, Z)) * GetActorTransform();
	UClass* Class = ButtonClass ? ButtonClass.Get() : ARepairMenuButton::StaticClass();
	ARepairMenuButton* Button = World->SpawnActorDeferred<ARepairMenuButton>(Class, Where, this);
	if (!Button)
	{
		return nullptr;
	}
	Button->Label = FText::FromString(Text);
	Button->ButtonSize = FVector(3.f, 44.f, 13.f) * FVector(1.f, MenuScale, MenuScale);
	Button->TextSize = 6.5f * MenuScale;
	Button->TextDepth = 0.8f * MenuScale;
	Button->Action = static_cast<ERepairMenuAction>(ActionValue);
	Button->TouchMargin = 2.f;
	Button->FinishSpawning(Where);
	Button->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Button->OnPressed.AddDynamic(this, &ARepairPauseMenu::HandleButton);
	MainButtons.Add(Button);
	return Button;
}

void ARepairPauseMenu::ShowMain(bool bShow)
{
	for (ARepairMenuButton* Button : MainButtons)
	{
		if (IsValid(Button))
		{
			Button->SetMenuVisible(bShow);
		}
	}
}

void ARepairPauseMenu::HandleButton(ARepairMenuButton* Button)
{
	if (!Button || bLeaving)
	{
		return;
	}
	switch (Button->Action)
	{
	case ERepairMenuAction::Resume:
		CloseMenu();
		break;
	case ERepairMenuAction::Settings:
		ShowMain(false);
		if (SettingsPanel)
		{
			SettingsPanel->ShowPanel(true);
		}
		break;
	case ERepairMenuAction::RestartDay:
		LeaveTo(true);
		break;
	case ERepairMenuAction::MainMenu:
		LeaveTo(false);
		break;
	default:
		break;
	}
}

void ARepairPauseMenu::HandleSettingsBack()
{
	ShowMain(true);
}

void ARepairPauseMenu::LeaveTo(bool bRestartDay)
{
	bLeaving = true;
	bLeaveRestart = bRestartDay;
	ShowMain(false);

	// Restart: the day manager does its own fade + reload (and keeps the play time).
	if (bRestartDay)
	{
		for (TActorIterator<ARepairDayManager> It(GetWorld()); It; ++It)
		{
			It->RestartDay();
			return;
		}
	}

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
	}
	GetWorldTimerManager().SetTimer(LeaveTimer, this, &ARepairPauseMenu::FinishLeave, FadeDuration + 0.1f, false);
}

void ARepairPauseMenu::FinishLeave()
{
	if (!bLeaveRestart && !MainMenuLevel.IsNull()
		&& FPackageName::DoesPackageExist(MainMenuLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, MainMenuLevel);
		return;
	}
	// No day manager / no menu level: reload this level.
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void ARepairPauseMenu::CloseMenu()
{
	if (bLeaving)
	{
		return; // the level is about to change
	}
	Destroy();
}

void ARepairPauseMenu::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LeaveTimer);
	for (ARepairMenuButton* Button : MainButtons)
	{
		if (IsValid(Button))
		{
			Button->Destroy();
		}
	}
	MainButtons.Reset();
	if (IsValid(SettingsPanel))
	{
		SettingsPanel->Destroy();
	}
	SettingsPanel = nullptr;
	Super::EndPlay(EndPlayReason);
}
