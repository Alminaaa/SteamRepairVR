// SteamRepairVR - Oiler (oil can).

#include "RepairOiler.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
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

	// All Niagara components start OFF (a Blueprint one may have Auto Activate on).
	TArray<UNiagaraComponent*> Found;
	GetComponents<UNiagaraComponent>(Found);
	DripEffects.Reset();
	for (UNiagaraComponent* Effect : Found)
	{
		DripEffects.Add(Effect);
	}
	SetEffectsActive(false);
}

void ARepairOiler::SetEffectsActive(bool bActive)
{
	for (UNiagaraComponent* Effect : DripEffects)
	{
		if (!Effect || !Effect->GetAsset())
		{
			continue;
		}
		if (bActive)
		{
			Effect->Activate(true);
		}
		else
		{
			Effect->Deactivate();
		}
	}
}

bool ARepairOiler::IsVRThumbMode() const
{
	return bVRPourWithThumb && HoldingHand && HoldingHand->GrabMode == ERepairGrabMode::Proximity;
}

void ARepairOiler::SetThumbTouch(bool bTouching)
{
	if (!IsVRThumbMode())
	{
		return;
	}
	if (bTouching)
	{
		StartDripping();
	}
	else
	{
		StopDripping();
	}
}

void ARepairOiler::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	Super::HandleGrab_Implementation(Hand);
	StopDripping(); // picking it up never pours
}

void ARepairOiler::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(DripTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairOiler::HandleUse_Implementation(bool bPressed)
{
	// VR thumb mode: the trigger does nothing.
	if (IsVRThumbMode())
	{
		return;
	}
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
	SetEffectsActive(true);
	if (HoldingHand)
	{
		HoldingHand->PlayHaptic(0.2f, true); // light rumble while pouring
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
	SetEffectsActive(false);
	if (HoldingHand)
	{
		HoldingHand->StopHaptic();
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

	// Oil falls: also straight down from the spout.
	TArray<FHitResult> DownHits;
	World->SweepMultiByObjectType(DownHits, Start, Start - FVector(0.f, 0.f, Reach), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(DripRadius), Params);
	Hits.Append(DownHits);

	// And anything right around the tip.
	TArray<AActor*> NearActors;
	if (TipRadius > 0.f)
	{
		TArray<FOverlapResult> Near;
		World->OverlapMultiByObjectType(Near, Start, FQuat::Identity, FCollisionObjectQueryParams(ECC_RepairPart),
			FCollisionShape::MakeSphere(TipRadius), Params);
		for (const FOverlapResult& Overlap : Near)
		{
			NearActors.AddUnique(Overlap.GetActor());
		}
	}

	if (bDrawDebug)
	{
		DrawDebugLine(World, Start, End, FColor::Yellow, false, DripInterval * 1.5f, 0, 0.3f);
	}

	// Candidates in order: along the spout, straight down, around the tip.
	TArray<AActor*> Candidates;
	for (const FHitResult& Hit : Hits)
	{
		Candidates.AddUnique(Hit.GetActor());
	}
	for (AActor* Near : NearActors)
	{
		Candidates.AddUnique(Near);
	}

	// The first part that still needs oil gets it (forgiving in VR).
	for (AActor* Candidate : Candidates)
	{
		ARepairPart* Part = Cast<ARepairPart>(Candidate);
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
				DrawDebugSphere(World, Part->GetActorLocation(), 2.f, 8, FColor::Green, false, DripInterval * 1.5f);
			}
			break;
		}
	}
}
