// SteamRepairVR - Settings panel.

#include "RepairSettingsPanel.h"

#include "Engine/World.h"
#include "RepairMenuButton.h"
#include "RepairSettings.h"

ARepairSettingsPanel::ARepairSettingsPanel()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ARepairSettingsPanel::BeginPlay()
{
	Super::BeginPlay();
	Settings = URepairSettingsLibrary::LoadSettings();
	BuildButtons();
	RefreshLabels();
	ShowPanel(!bStartHidden);
}

void ARepairSettingsPanel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (ARepairMenuButton* Button : Buttons)
	{
		if (IsValid(Button))
		{
			Button->Destroy();
		}
	}
	Buttons.Reset();
	Super::EndPlay(EndPlayReason);
}

ARepairMenuButton* ARepairSettingsPanel::AddButton(const FString& Text, const FVector2D& PosYZ, const FVector2D& SizeYZ, int32 ActionValue, bool bPressable)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const float S = PanelScale;
	const FTransform Where = FTransform(FVector(0.f, PosYZ.X * S, PosYZ.Y * S)) * GetActorTransform();

	ARepairMenuButton* Button = World->SpawnActorDeferred<ARepairMenuButton>(ARepairMenuButton::StaticClass(), Where, this);
	if (!Button)
	{
		return nullptr;
	}
	Button->Label = FText::FromString(Text);
	Button->ButtonSize = FVector(3.f * S, SizeYZ.X * S, SizeYZ.Y * S);
	Button->TextSize = 5.5f * S;
	Button->TextDepth = 0.8f * S;
	Button->Action = static_cast<ERepairMenuAction>(ActionValue);
	Button->bPressable = bPressable;
	Button->TouchMargin = 2.f;
	if (!bPressable)
	{
		// Labels: darker plate look by hiding the plate; text only.
		Button->bShowPlate = false;
	}
	Button->FinishSpawning(Where);
	Button->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	if (bPressable)
	{
		Button->OnPressed.AddDynamic(this, &ARepairSettingsPanel::HandleButton);
	}
	Buttons.Add(Button);
	return Button;
}

void ARepairSettingsPanel::BuildButtons()
{
	const float RowH = 17.f;
	const float BtnH = 13.f;

	MasterLabel = AddButton(TEXT("Master Volume"), FVector2D(-9.f, RowH * 2.f), FVector2D(38.f, BtnH), (int32)ERepairMenuAction::None, false);
	AddButton(TEXT("-"), FVector2D(17.f, RowH * 2.f), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MasterDown, true);
	AddButton(TEXT("+"), FVector2D(28.f, RowH * 2.f), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MasterUp, true);

	MusicLabel = AddButton(TEXT("Music Volume"), FVector2D(-9.f, RowH), FVector2D(38.f, BtnH), (int32)ERepairMenuAction::None, false);
	AddButton(TEXT("-"), FVector2D(17.f, RowH), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MusicDown, true);
	AddButton(TEXT("+"), FVector2D(28.f, RowH), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MusicUp, true);

	TurnButton = AddButton(TEXT("Turning"), FVector2D(2.f, 0.f), FVector2D(60.f, BtnH), (int32)ERepairMenuAction::ToggleTurn, true);
	SpeedButton = AddButton(TEXT("Walk Speed"), FVector2D(2.f, -RowH), FVector2D(60.f, BtnH), (int32)ERepairMenuAction::CycleSpeed, true);
	AddButton(TEXT("Back"), FVector2D(2.f, -RowH * 2.f), FVector2D(36.f, BtnH), (int32)ERepairMenuAction::Back, true);
}

void ARepairSettingsPanel::RefreshLabels()
{
	if (!Settings)
	{
		return;
	}
	if (MasterLabel)
	{
		MasterLabel->SetLabel(FText::FromString(FString::Printf(TEXT("Master Volume: %d%%"), FMath::RoundToInt(Settings->MasterVolume * 100.f))));
	}
	if (MusicLabel)
	{
		MusicLabel->SetLabel(FText::FromString(FString::Printf(TEXT("Music Volume: %d%%"), FMath::RoundToInt(Settings->MusicVolume * 100.f))));
	}
	if (TurnButton)
	{
		TurnButton->SetLabel(FText::FromString(Settings->bSmoothTurn ? TEXT("Turning: Smooth") : TEXT("Turning: Snap")));
	}
	if (SpeedButton)
	{
		SpeedButton->SetLabel(FText::FromString(TEXT("Walk Speed: ") + URepairSettingsLibrary::GetWalkSpeedName(Settings->WalkSpeedLevel)));
	}
}

void ARepairSettingsPanel::ShowPanel(bool bShow)
{
	bShown = bShow;
	for (ARepairMenuButton* Button : Buttons)
	{
		if (IsValid(Button))
		{
			Button->SetMenuVisible(bShow);
		}
	}
	if (bShow)
	{
		Settings = URepairSettingsLibrary::LoadSettings();
		RefreshLabels();
	}
}

void ARepairSettingsPanel::HandleButton(ARepairMenuButton* Button)
{
	if (!Button || !Settings)
	{
		return;
	}
	switch (Button->Action)
	{
	case ERepairMenuAction::MasterDown: Settings->MasterVolume = FMath::Clamp(Settings->MasterVolume - VolumeStep, 0.f, 1.f); break;
	case ERepairMenuAction::MasterUp:   Settings->MasterVolume = FMath::Clamp(Settings->MasterVolume + VolumeStep, 0.f, 1.f); break;
	case ERepairMenuAction::MusicDown:  Settings->MusicVolume = FMath::Clamp(Settings->MusicVolume - VolumeStep, 0.f, 1.f); break;
	case ERepairMenuAction::MusicUp:    Settings->MusicVolume = FMath::Clamp(Settings->MusicVolume + VolumeStep, 0.f, 1.f); break;
	case ERepairMenuAction::ToggleTurn: Settings->bSmoothTurn = !Settings->bSmoothTurn; break;
	case ERepairMenuAction::CycleSpeed: Settings->WalkSpeedLevel = (Settings->WalkSpeedLevel + 1) % 3; break;
	case ERepairMenuAction::Back:
		ShowPanel(false);
		OnBack.Broadcast();
		return;
	default:
		return;
	}

	// Round to whole steps (no 0.30000001 %).
	Settings->MasterVolume = FMath::RoundToFloat(Settings->MasterVolume * 100.f) / 100.f;
	Settings->MusicVolume = FMath::RoundToFloat(Settings->MusicVolume * 100.f) / 100.f;

	URepairSettingsLibrary::SaveSettings(Settings);
	URepairSettingsLibrary::ApplyAll(this);
	RefreshLabels();
}
