// SteamRepairVR - Screw / bolt.

#include "RepairScrew.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairScrewBucket.h"
#include "RepairSlotComponent.h"

ARepairScrew::ARepairScrew()
{
	bIsFastener = true;

	// Default look: 2 cm wide, 4 cm long cylinder.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CylinderMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.02f, 0.02f, 0.04f));

	// Attach point = screw head (top of the cylinder). The mesh is scaled, so 50 units = 2 cm.
	AttachPoint->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
}

bool ARepairScrew::IsInHole() const
{
	return CurrentSlot && !CurrentSlot->bIsToolTip;
}

bool ARepairScrew::IsOnTool() const
{
	return CurrentSlot && CurrentSlot->bIsToolTip;
}

FString ARepairScrew::GetLockReason() const
{
	if (IsInHole() && IsTight())
	{
		return TEXT("use the right tool to remove it");
	}
	return Super::GetLockReason();
}

bool ARepairScrew::CanUseSlot(const URepairSlotComponent* Slot) const
{
	// Released by hand: a tool tip, or loose into a free hole.
	return Slot != nullptr;
}

float ARepairScrew::GetExtraSnapRadius(const URepairSlotComponent* Slot) const
{
	return (Slot && !Slot->bIsToolTip) ? HoleSnapBonus : 0.f;
}

void ARepairScrew::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);

	SeatedRelativeTransform = GetRootComponent()->GetRelativeTransform();
	TurnDegrees = 0.f;
	UpdateVisual();
}

void ARepairScrew::InitializeAsPreinstalled()
{
	SetTurnDegrees(GetMaxDegrees(), /*bSilent*/ true);
}

void ARepairScrew::SetTurnDegrees(float NewDegrees, bool bSilent)
{
	const bool bWasTight = IsTight();
	const int32 OldTurns = GetCompletedTurns();

	TurnDegrees = FMath::Clamp(NewDegrees, 0.f, GetMaxDegrees());
	UpdateVisual();

	if (!bSilent && GetCompletedTurns() != OldTurns)
	{
		RepairAudio::PlayRandomAt(this, TurnSounds, GetActorLocation());
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White,
				FString::Printf(TEXT("[%s] %d / %d turns"), *GetName(), GetCompletedTurns(), RequiredTurns));
		}
	}

	if (bWasTight != IsTight())
	{
		if (!bSilent && IsTight())
		{
			RepairAudio::PlayRandomAt(this, TightSounds, GetActorLocation());
		}
		// The repairable object must recalculate its state.
		NotifyAssemblyChanged();
	}
}

void ARepairScrew::UpdateVisual()
{
	if (!IsInHole())
	{
		return;
	}

	const float MaxDegrees = GetMaxDegrees();
	const float Progress = MaxDegrees > 0.f ? TurnDegrees / MaxDegrees : 1.f;

	// Spin around the slot axis, rise while loose.
	FTransform Visual = SeatedRelativeTransform * FTransform(FQuat(FVector::UpVector, FMath::DegreesToRadians(-TurnDegrees)));
	Visual.AddToTranslation(FVector(0.f, 0.f, LooseRaiseDistance * (1.f - Progress)));
	SetActorRelativeTransform(Visual);
}

void ARepairScrew::HandleDroppedFree()
{
	// Released inside the bucket -> store it there.
	TArray<AActor*> Buckets;
	PartMesh->GetOverlappingActors(Buckets, ARepairScrewBucket::StaticClass());
	if (Buckets.Num() > 0)
	{
		CastChecked<ARepairScrewBucket>(Buckets[0])->StoreScrew(this);
		return;
	}

	Super::HandleDroppedFree();
}
