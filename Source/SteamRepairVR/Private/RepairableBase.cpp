// SteamRepairVR - Tamir edilecek ana obje

#include "RepairableBase.h"

#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "RepairCollision.h"
#include "RepairSlotComponent.h"

ARepairableBase::ARepairableBase()
{
	PrimaryActorTick.bCanEverTick = false;

	// Tezgâha oturabilmesi için Blueprint'te FitTag = Fit.Workbench ver.
	// AttachPoint'i objenin TABANINA taşı (tezgâha tabanından otursun).
}

void ARepairableBase::BeginPlay()
{
	// Super::BeginPlay slotların BeginPlay'ini de çalıştırır -> başlangıç parçaları burada oluşur.
	Super::BeginPlay();

	// Tüm başlangıç parçaları takıldıktan sonra ilk durumu hesapla.
	EvaluateRepairState();
}

void ARepairableBase::NotifyAssemblyChanged()
{
	Super::NotifyAssemblyChanged(); // varsa üst montaja da haber ver

	// Başlangıç parçaları oluşturulurken her takılmada hesaplamaya gerek yok.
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

		// Slota takılı parçanın da slotları varsa (kapak -> vida) onlara da in.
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
		Problems.Add(TEXT("objede hic gerekli slot yok"));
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
					FString::Printf(TEXT("*** %s TAMIR EDILDI ***"), *GetName()));
			}
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red,
				FString::Printf(TEXT("%s bozuk -> %s"), *GetName(), *FString::Join(Problems, TEXT(" | "))));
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

void ARepairableBase::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);

	// Fizik simülasyonu kapalı kalır (Super kapattı) ama tam collision açık:
	// tezgâhtaki objenin üstüne/yanına bırakılan parçalar içinden geçmesin.
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	PartMesh->SetSimulatePhysics(false);
}
