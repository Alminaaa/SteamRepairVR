// SteamRepairVR - Player settings.

#include "RepairSettings.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UObject/StrongObjectPtr.h"
#include "RepairVRInputComponent.h"

namespace
{
	// One transient sound mix for the whole game, kept alive across level loads.
	TStrongObjectPtr<USoundMix> GSettingsMix;

	USoundMix* GetSettingsMix()
	{
		if (!GSettingsMix.IsValid())
		{
			GSettingsMix.Reset(NewObject<USoundMix>(GetTransientPackage(), TEXT("RepairSettingsMix"), RF_Transient));
		}
		return GSettingsMix.Get();
	}
}

URepairSettingsSave* URepairSettingsLibrary::LoadSettings()
{
	if (UGameplayStatics::DoesSaveGameExist(SlotName(), 0))
	{
		if (URepairSettingsSave* Loaded = Cast<URepairSettingsSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0)))
		{
			return Loaded;
		}
	}
	return Cast<URepairSettingsSave>(UGameplayStatics::CreateSaveGameObject(URepairSettingsSave::StaticClass()));
}

void URepairSettingsLibrary::SaveSettings(URepairSettingsSave* Settings)
{
	if (Settings)
	{
		UGameplayStatics::SaveGameToSlot(Settings, SlotName(), 0);
	}
}

void URepairSettingsLibrary::ApplyAudio(const UObject* WorldContextObject, const URepairSettingsSave* Settings)
{
	if (!Settings || !WorldContextObject)
	{
		return;
	}
	USoundMix* Mix = GetSettingsMix();
	if (!Mix)
	{
		return;
	}

	const float Master = FMath::Clamp(Settings->MasterVolume, 0.f, 1.f);
	const float Music = FMath::Clamp(Settings->MusicVolume, 0.f, 1.f);

	if (USoundClass* MasterClass = LoadObject<USoundClass>(nullptr, TEXT("/Engine/EngineSounds/Master.Master")))
	{
		UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, Mix, MasterClass, Master, 1.f, 0.f, true);
	}
	// SC_Music is not a child of the engine Master class, so it gets master x music.
	if (USoundClass* MusicClass = LoadObject<USoundClass>(nullptr, TEXT("/Game/Audio/SC_Music.SC_Music")))
	{
		UGameplayStatics::SetSoundMixClassOverride(WorldContextObject, Mix, MusicClass, Master * Music, 1.f, 0.f, true);
	}
	UGameplayStatics::PushSoundMixModifier(WorldContextObject, Mix);
}

void URepairSettingsLibrary::ApplyAll(const UObject* WorldContextObject)
{
	URepairSettingsSave* Settings = LoadSettings();
	ApplyAudio(WorldContextObject, Settings);

	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0))
	{
		if (URepairVRInputComponent* VRInput = Pawn->FindComponentByClass<URepairVRInputComponent>())
		{
			VRInput->ApplySettings(Settings);
		}
	}
}

float URepairSettingsLibrary::GetWalkSpeed(int32 Level)
{
	switch (Level)
	{
	case 0: return 100.f;
	case 2: return 220.f;
	default: return 150.f;
	}
}

FString URepairSettingsLibrary::GetWalkSpeedName(int32 Level)
{
	switch (Level)
	{
	case 0: return TEXT("Slow");
	case 2: return TEXT("Fast");
	default: return TEXT("Normal");
	}
}
