// SteamRepairVR - Parça takılma noktası (slot)

#include "RepairSlotComponent.h"

#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "RepairPart.h"
#include "RepairScrew.h"

URepairSlotComponent::URepairSlotComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	InitSphereRadius(8.f);
	ShapeColor = FColor(255, 140, 0); // turuncu

	// Sadece bir işaret: collision yok, oyunda görünmez.
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetHiddenInGame(true);

	// Ölçekli bir mesh'in altına eklense bile küre bozulmasın.
	SetUsingAbsoluteScale(true);
}

void URepairSlotComponent::BeginPlay()
{
	Super::BeginPlay();

	// BlockedBySlots'a yazılan isimler gerçekten var mı? (yazım hatası yakalamak için)
	if (AActor* OwnerActor = GetOwner())
	{
		TInlineComponentArray<URepairSlotComponent*> Siblings(OwnerActor);
		for (const FName& BlockerName : BlockedBySlots)
		{
			const bool bFound = Siblings.ContainsByPredicate([&BlockerName](const URepairSlotComponent* S)
			{
				return S && S->GetFName() == BlockerName;
			});
			if (!bFound)
			{
				const FString Msg = FString::Printf(TEXT("[%s.%s] BlockedBySlots: '%s' adinda slot yok!"),
					*OwnerActor->GetName(), *GetName(), *BlockerName.ToString());
				UE_LOG(LogTemp, Warning, TEXT("%s"), *Msg);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, Msg);
				}
			}
		}
	}

	// Başlangıç parçasını oluştur ve tak.
	if (InitialPartClass && !CurrentPart)
	{
		if (UWorld* World = GetWorld())
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ARepairPart* Spawned = World->SpawnActor<ARepairPart>(InitialPartClass, GetComponentTransform(), SpawnParams))
			{
				if (ForceAttachPart(Spawned))
				{
					Spawned->InitializeAsPreinstalled(); // vida ise: sıkılmış başlasın
				}
			}
		}
	}
}

bool URepairSlotComponent::IsBlockedBy(FName& OutBlocker) const
{
	OutBlocker = NAME_None;
	if (BlockedBySlots.Num() == 0)
	{
		return false;
	}

	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return false;
	}

	TInlineComponentArray<URepairSlotComponent*> Siblings(OwnerActor);
	for (const URepairSlotComponent* Sibling : Siblings)
	{
		if (Sibling && Sibling != this && Sibling->IsOccupied() && BlockedBySlots.Contains(Sibling->GetFName()))
		{
			OutBlocker = Sibling->GetFName();
			return true;
		}
	}
	return false;
}

bool URepairSlotComponent::CanAccept(const ARepairPart* Part) const
{
	if (!Part || CurrentPart != nullptr || IsBlocked())
	{
		return false;
	}

	// Tornavida ucu: etiket fark etmez, sadece vida.
	if (bIsToolTip)
	{
		return Part->IsA<ARepairScrew>();
	}

	return AcceptedFitTag.IsValid() && Part->FitTag.MatchesTagExact(AcceptedFitTag);
}

bool URepairSlotComponent::IsCorrect() const
{
	return CurrentPart
		&& CurrentPart->PartID.MatchesTagExact(CorrectPartID)
		&& !CurrentPart->bIsBroken
		&& CurrentPart->IsInstalledCorrectly();
}

FString URepairSlotComponent::GetProblemText() const
{
	if (!CurrentPart)
	{
		return TEXT("bos");
	}
	if (!CurrentPart->PartID.MatchesTagExact(CorrectPartID))
	{
		return TEXT("yanlis parca");
	}
	if (CurrentPart->bIsBroken)
	{
		return TEXT("bozuk parca");
	}
	if (!CurrentPart->IsInstalledCorrectly())
	{
		return TEXT("tam takilmamis");
	}
	return FString();
}

bool URepairSlotComponent::AttachPart(ARepairPart* Part)
{
	if (!CanAccept(Part))
	{
		return false;
	}
	FinishAttach(Part);
	return true;
}

bool URepairSlotComponent::ForceAttachPart(ARepairPart* Part)
{
	if (!Part || CurrentPart)
	{
		return false;
	}
	FinishAttach(Part);
	return true;
}

void URepairSlotComponent::FinishAttach(ARepairPart* Part)
{
	CurrentPart = Part;
	Part->SnapToSlot(this);
	PartAttached.Broadcast(this, Part);

	if (bDebugMessages && GEngine && GetOwner() && GetOwner()->HasActorBegunPlay())
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, IsCorrect() ? FColor::Green : FColor::Yellow,
			FString::Printf(TEXT("[%s] %s takildi - Dogru mu: %s"),
				*GetName(), *Part->GetName(), IsCorrect() ? TEXT("EVET") : TEXT("HAYIR")));
	}

	NotifyOwnerAssemblyChanged();
}

void URepairSlotComponent::DetachPart()
{
	ARepairPart* Removed = CurrentPart;
	CurrentPart = nullptr;

	if (Removed && Removed->CurrentSlot == this)
	{
		Removed->ClearSlot();
	}

	PartDetached.Broadcast(this, Removed);

	if (bDebugMessages && GEngine && Removed)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Cyan,
			FString::Printf(TEXT("[%s] %s cikarildi"), *GetName(), *Removed->GetName()));
	}

	NotifyOwnerAssemblyChanged();
}

void URepairSlotComponent::NotifyOwnerAssemblyChanged() const
{
	if (ARepairPart* OwnerPart = Cast<ARepairPart>(GetOwner()))
	{
		OwnerPart->NotifyAssemblyChanged();
	}
}
