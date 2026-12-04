// SteamRepairVR - Attach point for parts (slot).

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
	ShapeColor = FColor(255, 140, 0); // orange

	// Just a marker: no collision, hidden in game.
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetHiddenInGame(true);

	// Keep the sphere round even under a scaled mesh.
	SetUsingAbsoluteScale(true);
}

void URepairSlotComponent::BeginPlay()
{
	Super::BeginPlay();

	// Do the names in BlockedBySlots exist? (catches typos)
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
				const FString Msg = FString::Printf(TEXT("[%s.%s] BlockedBySlots: no slot named '%s'!"),
					*OwnerActor->GetName(), *GetName(), *BlockerName.ToString());
				UE_LOG(LogTemp, Warning, TEXT("%s"), *Msg);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, Msg);
				}
			}
		}
	}

	// Spawn and attach the start-up part.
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
					Spawned->InitializeAsPreinstalled(); // screws start tight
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
		if (Sibling && Sibling != this && Sibling->IsOccupied() && Sibling->CurrentPart->BlocksSlotAccess()
			&& BlockedBySlots.Contains(Sibling->GetFName()))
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

	// Tool tip: tags do not matter, only screws that this tool can drive.
	if (bIsToolTip)
	{
		const ARepairScrew* Screw = Cast<ARepairScrew>(Part);
		return Screw && Screw->CanBeDrivenBy(ToolTipToolTag);
	}

	return AcceptedFitTag.IsValid() && Part->FitTag.MatchesTagExact(AcceptedFitTag);
}

bool URepairSlotComponent::IsCorrect() const
{
	return CurrentPart
		&& CurrentPart->PartID.MatchesTagExact(CorrectPartID)
		&& !CurrentPart->bIsBroken
		&& CurrentPart->IsOilOK()
		&& CurrentPart->IsInstalledCorrectly();
}

FString URepairSlotComponent::GetProblemText() const
{
	if (!CurrentPart)
	{
		return TEXT("empty");
	}
	if (!CurrentPart->PartID.MatchesTagExact(CorrectPartID))
	{
		return TEXT("wrong part");
	}
	if (CurrentPart->bIsBroken)
	{
		return TEXT("broken part");
	}
	if (!CurrentPart->IsOilOK())
	{
		return TEXT("needs oil");
	}
	if (!CurrentPart->IsInstalledCorrectly())
	{
		return TEXT("not fully installed");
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

	// Messages and sounds only for player actions (not for start-up parts).
	const bool bPlayerAction = GetOwner() && GetOwner()->HasActorBegunPlay();
	if (bPlayerAction)
	{
		Part->PlaySnapSound();
	}
	if (bDebugMessages && GEngine && bPlayerAction)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, IsCorrect() ? FColor::Green : FColor::Yellow,
			FString::Printf(TEXT("[%s] %s attached - correct: %s"),
				*GetName(), *Part->GetName(), IsCorrect() ? TEXT("YES") : TEXT("NO")));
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
			FString::Printf(TEXT("[%s] %s removed"), *GetName(), *Removed->GetName()));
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
