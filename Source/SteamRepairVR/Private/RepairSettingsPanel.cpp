// SteamRepairVR - Settings panel.

#include "RepairSettingsPanel.h"

#include "Engine/World.h"
#include "RepairMenuButton.h"
#include "RepairSettings.h"

ARepairSettingsPanel::ARepairSettingsPanel()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	ButtonClass = ARepairMenuButton::StaticClass();
}

bool ARepairSettingsPanel::IsSettingsAction(ERepairMenuAction Action)
{
	switch (Action)
	{
	case ERepairMenuAction::MasterDown: case ERepairMenuAction::MasterUp:
	case ERepairMenuAction::MusicDown:  case ERepairMenuAction::MusicUp:
	case ERepairMenuAction::ToggleTurn: case ERepairMenuAction::CycleSpeed:
	case ERepairMenuAction::Back:
	case ERepairMenuAction::MasterLabel: case ERepairMenuAction::MusicLabel:
		return true;
	default:
		return false;
	}
}

void ARepairSettingsPanel::RegisterButton(ARepairMenuButton* Button)
{
	if (!Button || Buttons.Contains(Button))
	{
		return;
	}
	if (Button->CanBePressed())
	{
		Button->OnPressed.AddDynamic(this, &ARepairSettingsPanel::HandleButton);
	}
	Buttons.Add(Button);
}

bool ARepairSettingsPanel::CollectAttachedButtons()
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	for (AActor* Actor : Attached)
	{
		ARepairMenuButton* Button = Cast<ARepairMenuButton>(Actor);
		if (Button && IsSettingsAction(Button->Action))
		{
			RegisterButton(Button);
		}
	}
	return Buttons.Num() > 0;
}

void ARepairSettingsPanel::BeginPlay()
{
	Super::BeginPlay();
	Settings = URepairSettingsLibrary::LoadSettings();
	if (!CollectAttachedButtons())
	{
		BuildButtons();
	}
	RefreshLabels();
	ShowPanel(!bStartHidden);
}

void ARepairSettingsPanel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (ARepairMenuButton* Button : SpawnedButtons)
	{
		if (IsValid(Button))
		{
			Button->Destroy();
		}
	}
	SpawnedButtons.Reset();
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

	UClass* Class = ButtonClass ? ButtonClass.Get() : ARepairMenuButton::StaticClass();
	ARepairMenuButton* Button = World->SpawnActorDeferred<ARepairMenuButton>(Class, Where, this);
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
	SpawnedButtons.Add(Button);
	RegisterButton(Button);
	return Button;
}

void ARepairSettingsPanel::BuildButtons()
{
	const float RowH = 17.f;
	const float BtnH = 13.f;

	AddButton(TEXT("Master Volume"), FVector2D(-9.f, RowH * 2.f), FVector2D(38.f, BtnH), (int32)ERepairMenuAction::MasterLabel, false);
	AddButton(TEXT("-"), FVector2D(17.f, RowH * 2.f), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MasterDown, true);
	AddButton(TEXT("+"), FVector2D(28.f, RowH * 2.f), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MasterUp, true);

	AddButton(TEXT("Music Volume"), FVector2D(-9.f, RowH), FVector2D(38.f, BtnH), (int32)ERepairMenuAction::MusicLabel, false);
	AddButton(TEXT("-"), FVector2D(17.f, RowH), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MusicDown, true);
	AddButton(TEXT("+"), FVector2D(28.f, RowH), FVector2D(9.f, BtnH), (int32)ERepairMenuAction::MusicUp, true);

	AddButton(TEXT("Turning"), FVector2D(2.f, 0.f), FVector2D(60.f, BtnH), (int32)ERepairMenuAction::ToggleTurn, true);
	AddButton(TEXT("Walk Speed"), FVector2D(2.f, -RowH), FVector2D(60.f, BtnH), (int32)ERepairMenuAction::CycleSpeed, true);
	AddButton(TEXT("Back"), FVector2D(2.f, -RowH * 2.f), FVector2D(36.f, BtnH), (int32)ERepairMenuAction::Back, true);
}

void ARepairSettingsPanel::RefreshLabels()
{
	if (!Settings)
	{
		return;
	}
	auto Prefix = [](const ARepairMenuButton* Button, const TCHAR* Default) -> FString
	{
		return Button->LabelPrefix.IsEmpty() ? FString(Default) : Button->LabelPrefix;
	};
	for (ARepairMenuButton* Button : Buttons)
	{
		if (!IsValid(Button))
		{
			continue;
		}
		FString Text;
		switch (Button->Action)
		{
		case ERepairMenuAction::MasterLabel:
			Text = Prefix(Button, TEXT("Master Volume: ")) + FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Settings->MasterVolume * 100.f));
			break;
		case ERepairMenuAction::MusicLabel:
			Text = Prefix(Button, TEXT("Music Volume: ")) + FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Settings->MusicVolume * 100.f));
			break;
		case ERepairMenuAction::ToggleTurn:
			Text = Prefix(Button, TEXT("Turning: ")) + (Settings->bSmoothTurn ? TEXT("Smooth") : TEXT("Snap"));
			break;
		case ERepairMenuAction::CycleSpeed:
			Text = Prefix(Button, TEXT("Walk Speed: ")) + URepairSettingsLibrary::GetWalkSpeedName(Settings->WalkSpeedLevel);
			break;
		default:
			continue; // -, +, Back keep their own text
		}
		Button->SetLabel(FText::FromString(Text));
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
