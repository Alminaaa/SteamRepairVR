// SteamRepairVR - Small sound helper.
//
// Every sound hook in the repair system is a list of sounds. One random entry is
// played each time, so the same event can have several variations (GDD request).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace RepairAudio
{
	/** Plays one random sound from the list at the location. Empty list or null entry = silent. */
	inline void PlayRandomAt(const UObject* WorldContext, const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Location)
	{
		if (!WorldContext || Sounds.Num() == 0)
		{
			return;
		}
		if (USoundBase* Sound = Sounds[FMath::RandRange(0, Sounds.Num() - 1)])
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location);
		}
	}

	/** Plays one random sound from the list without a location (2D, e.g. day start). */
	inline void PlayRandom2D(const UObject* WorldContext, const TArray<TObjectPtr<USoundBase>>& Sounds)
	{
		if (!WorldContext || Sounds.Num() == 0)
		{
			return;
		}
		if (USoundBase* Sound = Sounds[FMath::RandRange(0, Sounds.Num() - 1)])
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound);
		}
	}
}
