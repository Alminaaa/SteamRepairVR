// SteamRepairVR - Valve.

#include "RepairValve.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairAudio.h"
#include "RepairHandComponent.h"
#include "RepairableBase.h"

ARepairValve::ARepairValve()
{
	// Default look: small flat wheel (cube, replace it in the Blueprint).
	PartMesh->SetRelativeScale3D(FVector(0.08f, 0.08f, 0.02f));
}

void ARepairValve::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopCheck();
	Super::EndPlay(EndPlayReason);
}

void ARepairValve::StopCheck()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
}

bool ARepairValve::CanGrab_Implementation(URepairHandComponent* Hand)
{
	// Mounted: can always be touched (to activate). Removing still respects locks (see CheckPull).
	return IsMounted() ? !IsHeld() : Super::CanGrab_Implementation(Hand);
}

void ARepairValve::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted() || !Hand)
	{
		Super::HandleGrab_Implementation(Hand);
		return;
	}

	// Mounted: wait and see if this is a tap or a pull.
	HoldingHand = Hand;
	bHasBeenHandled = true;
	bPendingTap = true;
	GrabStartLocation = Hand->GetComponentLocation();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(CheckTimer, this, &ARepairValve::CheckPull, CheckInterval, true);
	}
}

void ARepairValve::CheckPull()
{
	if (!bPendingTap || !HoldingHand)
	{
		StopCheck();
		return;
	}

	if (FVector::Dist(HoldingHand->GetComponentLocation(), GrabStartLocation) < RemoveDistance)
	{
		return;
	}

	// The hand moved away: this is a removal (if nothing locks the valve).
	const FString Lock = Super::GetLockReason();
	if (!Lock.IsEmpty())
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, FString::Printf(TEXT("[%s] locked: %s"), *GetName(), *Lock));
		}
		bPendingTap = false; // releasing now does nothing
		StopCheck();
		return;
	}

	bPendingTap = false;
	StopCheck();
	URepairHandComponent* Hand = HoldingHand;
	Super::HandleGrab_Implementation(Hand); // leaves the slot and goes into the hand
}

void ARepairValve::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	StopCheck();

	if (IsMounted() && HoldingHand && CurrentSlot)
	{
		// Still mounted: it was a tap (or a blocked pull).
		const bool bWasTap = bPendingTap;
		bPendingTap = false;
		HoldingHand = nullptr;

		if (bWasTap)
		{
			RepairAudio::PlayRandomAt(this, ActivateSounds, GetActorLocation());
			if (ARepairableBase* Base = FindOwningRepairable())
			{
				Base->HandleActivate();
			}
		}
		return;
	}

	bPendingTap = false;
	Super::HandleRelease_Implementation(Hand);
}
