// SteamRepairVR - The object to repair.

#include "RepairableBase.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "RepairCollision.h"
#include "RepairSlotComponent.h"

ARepairableBase::ARepairableBase()
{
	PrimaryActorTick.bCanEverTick = false;

	// To sit on the workbench give it FitTag = Fit.Workbench in the Blueprint
	// and move AttachPoint to the BOTTOM of the object.
}

void ARepairableBase::BeginPlay()
{
	// Super::BeginPlay also runs the slots' BeginPlay -> start-up parts are spawned here.
	Super::BeginPlay();

	// Evaluate once every start-up part is attached.
	EvaluateRepairState();
}

void ARepairableBase::NotifyAssemblyChanged()
{
	Super::NotifyAssemblyChanged(); // tell a parent assembly too, if any

	// No need to evaluate for every start-up part.
	if (HasActorBegunPlay())
	{
		EvaluateRepairState();
	}
}

void ARepairableBase::GatherSlotsRecursive(const AActor* Actor, TArray<URepairSlotComponent*>& OutSlots, TSet<const AActor*>& Visited)
{
	if (!Actor || Visited.Contains(Actor))
	{
		return;
	}
	Visited.Add(Actor);

	TInlineComponentArray<URepairSlotComponent*> Slots(Actor);
	for (URepairSlotComponent* Slot : Slots)
	{
		if (!Slot)
		{
			continue;
		}
		OutSlots.Add(Slot);

		// If the attached part has its own slots (cover -> screws), go down into them.
		if (Slot->CurrentPart)
		{
			GatherSlotsRecursive(Slot->CurrentPart, OutSlots, Visited);
		}
	}
}

TArray<URepairSlotComponent*> ARepairableBase::GetAllSlotsInAssembly() const
{
	TArray<URepairSlotComponent*> Result;
	TSet<const AActor*> Visited;
	GatherSlotsRecursive(this, Result, Visited);
	return Result;
}

TArray<AActor*> ARepairableBase::GetAllActorsInAssembly() const
{
	TArray<AActor*> Result;
	Result.Add(const_cast<ARepairableBase*>(this));
	for (const URepairSlotComponent* Slot : GetAllSlotsInAssembly())
	{
		if (Slot->CurrentPart)
		{
			Result.AddUnique(Slot->CurrentPart.Get());
		}
	}
	return Result;
}

TArray<FString> ARepairableBase::GetRepairProblems() const
{
	TArray<FString> Problems;
	int32 RequiredCount = 0;

	for (const URepairSlotComponent* Slot : GetAllSlotsInAssembly())
	{
		if (!Slot->bIsRequired)
		{
			continue;
		}
		++RequiredCount;

		const FString Problem = Slot->GetProblemText();
		if (!Problem.IsEmpty())
		{
			Problems.Add(FString::Printf(TEXT("%s: %s"), *Slot->GetName(), *Problem));
		}
	}

	if (RequiredCount == 0)
	{
		Problems.Add(TEXT("object has no required slots"));
	}
	return Problems;
}

bool ARepairableBase::EvaluateRepairState()
{
	const TArray<FString> Problems = GetRepairProblems();
	const bool bNowRepaired = Problems.Num() == 0;

	const bool bChanged = !bHasEvaluatedOnce || bNowRepaired != bIsRepaired;
	bHasEvaluatedOnce = true;
	bIsRepaired = bNowRepaired;

	if (bDebugRepairState && GEngine)
	{
		if (bNowRepaired)
		{
			if (bChanged)
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green,
					FString::Printf(TEXT("*** %s REPAIRED ***"), *GetName()));
			}
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red,
				FString::Printf(TEXT("%s broken -> %s"), *GetName(), *FString::Join(Problems, TEXT(" | "))));
		}
	}

	if (bChanged)
	{
		HandleRepairStateChanged(bNowRepaired);
	}
	return bNowRepaired;
}

void ARepairableBase::HandleRepairStateChanged(bool bRepaired)
{
	ReceiveRepairStateChanged(bRepaired);
	RepairStateChanged.Broadcast(bRepaired);
}

void ARepairableBase::HandleCrankInput(float DeltaDegrees)
{
	ReceiveCrankInput(DeltaDegrees);
}

void ARepairableBase::HandleActivate()
{
	ReceiveActivate();
}

void ARepairableBase::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);

	// Physics stays off (Super turned it off) but full collision is on,
	// so parts put next to / on top of the object on the bench do not fall through.
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	SetExtraPhysicsCollision(true); // solid on the bench (physics is off, nothing to kick)
	PartMesh->SetSimulatePhysics(false);
}
