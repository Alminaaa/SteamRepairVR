// SteamRepairVR - Base class for hand tools.

#include "RepairTool.h"

#include "Components/StaticMeshComponent.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairToolWall.h"

ARepairTool::ARepairTool()
{
	// Tools never snap into slots, the "no slot nearby" message is noise.
	bDebugSlotSearch = false;
}

void ARepairTool::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Where the designer placed the tool = its home spot on the wall.
	// Stored here (before any BeginPlay) so the day manager can lock tools safely.
	if (!bHasHome)
	{
		HomeTransform = GetActorTransform();
		bHasHome = true;
	}
}

void ARepairTool::BeginPlay()
{
	Super::BeginPlay();
	ReturnHome();
}

void ARepairTool::SetToolLocked(bool bLocked)
{
	if (bToolLocked == bLocked)
	{
		return;
	}
	bToolLocked = bLocked;
	if (bLocked)
	{
		ReturnHome();
	}
	// Not introduced yet = not in the workshop at all.
	SetActorHiddenInGame(bLocked);
	SetActorEnableCollision(!bLocked);
	ReceiveToolLockChanged(bLocked);
}

void ARepairTool::ReturnHome()
{
	if (!bHasHome)
	{
		return;
	}

	PrepareForReturnHome();

	if (HoldingHand)
	{
		HoldingHand->ForgetHeld();
		HoldingHand = nullptr;
	}

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	PartMesh->SetSimulatePhysics(false);
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	SetActorTransform(HomeTransform, false, nullptr, ETeleportType::TeleportPhysics);

	const bool bWasAway = !bAtHome;
	bAtHome = true;
	if (bWasAway && HasActorBegunPlay())
	{
		RepairAudio::PlayRandomAt(this, ReturnHomeSounds, GetActorLocation());
	}
}

FString ARepairTool::GetLockReason() const
{
	if (bToolLocked)
	{
		return TEXT("this tool is not unlocked yet");
	}
	return Super::GetLockReason();
}

void ARepairTool::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	bAtHome = false;
	Super::HandleGrab_Implementation(Hand);
}

void ARepairTool::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	Super::HandleRelease_Implementation(Hand);

	// The trash may already have sent it home.
	if (bAtHome)
	{
		return;
	}

	// Released near its own spot -> hang it back.
	if (HomeSnapRadius > 0.f && bHasHome
		&& FVector::Dist(GetActorLocation(), HomeTransform.GetLocation()) <= HomeSnapRadius)
	{
		ReturnHome();
		return;
	}

	// Released inside the tool wall area -> go to its own spot.
	TArray<AActor*> Walls;
	PartMesh->GetOverlappingActors(Walls, ARepairToolWall::StaticClass());
	if (Walls.Num() > 0)
	{
		ReturnHome();
	}
}
