// SteamRepairVR - Oiler (oil can).

#include "RepairOiler.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"

ARepairOiler::ARepairOiler()
{
	Spout = CreateDefaultSubobject<USceneComponent>(TEXT("Spout"));
	Spout->SetupAttachment(PartMesh);
	Spout->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // default: drip straight down

	DripEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("DripEffect"));
	DripEffect->SetupAttachment(Spout);
	DripEffect->SetAutoActivate(false);
}

void ARepairOiler::BeginPlay()
{
	Super::BeginPlay();
	if (DripEffect && DripSystem)
	{
		DripEffect->SetAsset(DripSystem);
	}
}

void ARepairOiler::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(DripTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairOiler::HandleUse_Implementation(bool bPressed)
{
	if (bPressed && IsHeld())
	{
		StartDripping();
	}
	else
	{
		StopDripping();
	}
}

void ARepairOiler::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	StopDripping();
	Super::HandleRelease_Implementation(Hand);
}

void ARepairOiler::StartDripping()
{
	if (bDripping)
	{
		return;
	}
	bDripping = true;
	if (DripEffect && DripEffect->GetAsset())
	{
		DripEffect->Activate(true);
	}
	RepairAudio::PlayRandomAt(this, DripSounds, Spout->GetComponentLocation());
	GetWorldTimerManager().SetTimer(DripTimer, this, &ARepairOiler::DripStep, DripInterval, true);
}

void ARepairOiler::StopDripping()
{
	if (!bDripping)
	{
		return;
	}
	bDripping = false;
	GetWorldTimerManager().ClearTimer(DripTimer);
	if (DripEffect)
	{
		DripEffect->Deactivate();
	}
}

void ARepairOiler::DripStep()
{
	UWorld* World = GetWorld();
	if (!World || !IsHeld())
	{
		StopDripping();
		return;
	}

	// FP (trace hands): follow the camera. VR: follow the spout.
	FVector Start = Spout->GetComponentLocation();
	FVector Direction = Spout->GetForwardVector();
	if (HoldingHand && HoldingHand->GrabMode == ERepairGrabMode::Trace)
	{
		FVector AimStart;
		HoldingHand->GetAimRay(AimStart, Direction);
		Start = AimStart;
	}
	const float Reach = (HoldingHand && HoldingHand->GrabMode == ERepairGrabMode::Trace) ? HoldingHand->TraceDistance : OilReach;
	const FVector End = Start + Direction * Reach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairOilerDrip), false, this);
	if (HoldingHand)
	{
		Params.AddIgnoredActor(HoldingHand->GetOwner());
	}

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_RepairPart),
		FCollisionShape::MakeSphere(DripRadius), Params);

	if (bDrawDebug)
	{
		DrawDebugLine(World, Start, End, FColor::Yellow, false, DripInterval * 1.5f, 0, 0.3f);
	}

	// The first part on the way that still needs oil gets it (forgiving in VR).
	for (const FHitResult& Hit : Hits)
	{
		ARepairPart* Part = Cast<ARepairPart>(Hit.GetActor());
		if (Part && Part != this && Part->bNeedsOil && !Part->bIsOiled)
		{
			// Covered (its slot is blocked, e.g. a lid is still on): no oil gets in.
			if (Part->CurrentSlot && Part->CurrentSlot->IsBlocked())
			{
				continue;
			}
			Part->AddOil(DripInterval);
			if (bDrawDebug)
			{
				DrawDebugSphere(World, Hit.ImpactPoint, 2.f, 8, FColor::Green, false, DripInterval * 1.5f);
			}
			break;
		}
	}
}
