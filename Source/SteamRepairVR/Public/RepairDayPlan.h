// SteamRepairVR - Day plan (editable data asset).
//
// Create it in the Content Browser: right click -> Miscellaneous -> Data Asset -> RepairDayPlan.
// Each entry in Days is one day (Days[0] = day 1). The game ends after the last day.
//   Items    : the orders of that day, in order. Each order = the repairable object +
//              the spare parts it needs (they appear in the drawer when the order arrives).
//   NewTools : tools introduced on that day (Tool.Screwdriver, Tool.Wrench, Tool.Oiler).
//              A tool stays available on every later day. Tools not introduced yet are hidden.
//              If NO day lists any tool, every tool is available (testing).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "RepairDayPlan.generated.h"

class ARepairableBase;
class ARepairPart;

USTRUCT(BlueprintType)
struct FRepairDayItem
{
	GENERATED_BODY()

	/** The object that arrives in the hatch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day")
	TSubclassOf<ARepairableBase> Item;

	/** Replacement parts for this order (appear in the drawer together with the order). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day")
	TArray<TSubclassOf<ARepairPart>> SpareParts;
};

USTRUCT(BlueprintType)
struct FRepairDayDefinition
{
	GENERATED_BODY()

	/** Orders of this day, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day")
	TArray<FRepairDayItem> Items;

	/** Tools introduced on this day (stay available afterwards). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day")
	FGameplayTagContainer NewTools;
};

UCLASS(BlueprintType)
class STEAMREPAIRVR_API URepairDayPlan : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Days[0] = day 1, Days[1] = day 2 ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day Plan")
	TArray<FRepairDayDefinition> Days;

	int32 GetNumDays() const { return Days.Num(); }

	/** Definition for a day number (1-based). Null if there is no such day. */
	const FRepairDayDefinition* GetDay(int32 DayNumber) const
	{
		return Days.IsValidIndex(DayNumber - 1) ? &Days[DayNumber - 1] : nullptr;
	}

	/** Every tool introduced on day 1 .. DayNumber. */
	FGameplayTagContainer GetToolsAvailableOnDay(int32 DayNumber) const
	{
		FGameplayTagContainer Result;
		for (int32 Index = 0; Index < Days.Num() && Index < DayNumber; ++Index)
		{
			Result.AppendTags(Days[Index].NewTools);
		}
		return Result;
	}

	/** Does any day introduce a tool? (if not, all tools are available) */
	bool UsesToolUnlocks() const
	{
		for (const FRepairDayDefinition& Day : Days)
		{
			if (!Day.NewTools.IsEmpty())
			{
				return true;
			}
		}
		return false;
	}
};
