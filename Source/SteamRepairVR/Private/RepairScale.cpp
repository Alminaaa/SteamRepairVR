// SteamRepairVR - Mechanical weighing scale.

#include "RepairScale.h"

#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairPart.h"

ARepairScale::ARepairScale()
{
	WeighArea = CreateDefaultSubobject<UBoxComponent>(TEXT("WeighArea"));
	WeighArea->SetupAttachment(PartMesh);
	WeighArea->SetAbsolute(false, false, true); // size in cm, not scaled by the mesh
	WeighArea->SetBoxExtent(FVector(15.f, 15.f, 8.f));
	WeighArea->SetRelativeLocation(FVector(0.f, 0.f, 60.f)); // move it onto the top plate in the Blueprint
	WeighArea->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	WeighArea->SetCollisionObjectType(ECC_WorldDynamic);
	WeighArea->SetCollisionResponseToAllChannels(ECR_Overlap);
	WeighArea->SetGenerateOverlapEvents(true);
}

void ARepairScale::BeginPlay()
{
	Super::BeginPlay();
	WeighArea->OnComponentBeginOverlap.AddDynamic(this, &ARepairScale::HandleAreaOverlapChanged);
	WeighArea->OnComponentEndOverlap.AddDynamic(this, &ARepairScale::HandleAreaEndOverlap);
	RecalculateWeight();
}

void ARepairScale::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RecheckTimer);
	GetWorldTimerManager().ClearTimer(SwingTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairScale::NotifyAssemblyChanged()
{
	Super::NotifyAssemblyChanged();
	if (HasActorBegunPlay())
	{
		RecalculateWeight(); // the meter part may have been swapped
	}
}

void ARepairScale::HandleRepairStateChanged(bool bRepaired)
{
	Super::HandleRepairStateChanged(bRepaired);
	if (HasActorBegunPlay())
	{
		RecalculateWeight();
	}
}

void ARepairScale::HandleAreaOverlapChanged(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	RecalculateWeight();
}

void ARepairScale::HandleAreaEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	RecalculateWeight();
}

void ARepairScale::RecalculateWeight()
{
	// Own parts never count.
	const TArray<AActor*> Own = GetAllActorsInAssembly();

	TArray<UPrimitiveComponent*> Overlapping;
	WeighArea->GetOverlappingComponents(Overlapping);

	float Mass = 0.f;
	bool bAnythingInside = false;
	for (UPrimitiveComponent* Prim : Overlapping)
	{
		if (!Prim || Own.Contains(Prim->GetOwner()) || Prim->GetOwner() == this)
		{
			continue;
		}
		if (Prim->Mobility != EComponentMobility::Movable)
		{
			continue; // desk, walls...
		}
		bAnythingInside = true;
		if (Prim->IsSimulatingPhysics()) // lying there, not held
		{
			Mass += Prim->GetMass();
		}
	}

	// While something is inside, recheck now and then (it may still be falling / be released).
	if (bAnythingInside)
	{
		if (!GetWorldTimerManager().IsTimerActive(RecheckTimer))
		{
			GetWorldTimerManager().SetTimer(RecheckTimer, this, &ARepairScale::RecalculateWeight, RecheckInterval, true);
		}
	}
	else
	{
		GetWorldTimerManager().ClearTimer(RecheckTimer);
	}

	const bool bChanged = !FMath::IsNearlyEqual(Mass, CurrentWeightKg, 0.01f);
	CurrentWeightKg = Mass;

	UpdateBrokenSwing();
	if (bIsRepaired)
	{
		SetNeedleAngle(FMath::Min(Mass * DegreesPerKg, MaxNeedleAngle));
	}
	else if (!bSwingWhenBroken)
	{
		SetNeedleAngle(BrokenNeedleAngle);
	}
	if (bChanged)
	{
		ReceiveWeightChanged(Mass);
	}
}

void ARepairScale::UpdateBrokenSwing()
{
	const bool bWantSwing = bSwingWhenBroken && !bIsRepaired;
	FTimerManager& Timers = GetWorldTimerManager();
	if (bWantSwing && !Timers.IsTimerActive(SwingTimer))
	{
		Timers.SetTimer(SwingTimer, this, &ARepairScale::BrokenSwingStep, BrokenSwingInterval, true);
	}
	else if (!bWantSwing)
	{
		Timers.ClearTimer(SwingTimer);
	}
}

void ARepairScale::BrokenSwingStep()
{
	if (bIsRepaired)
	{
		GetWorldTimerManager().ClearTimer(SwingTimer);
		return;
	}
	// Two waves at different speeds: an erratic back-and-forth, never a clean rhythm.
	const float T = GetWorld()->GetTimeSeconds() * BrokenSwingSpeed * 2.f * PI;
	const float Wave = 0.65f * FMath::Sin(T) + 0.35f * FMath::Sin(T * 2.7f + 1.3f);
	const float Angle = FMath::Clamp(BrokenSwingCenter + BrokenSwingAmplitude * Wave, 0.f, MaxNeedleAngle);
	SetNeedleAngle(Angle);
}

void ARepairScale::SetNeedleAngle(float Degrees)
{
	USceneComponent* Needle = FindSceneComponent(NeedleName);
	if (!Needle)
	{
		return;
	}
	// The needle belongs to the top part: once that part is taken off, leave it alone
	// (moving it would kick the free part's physics body: it spun and flew away).
	AActor* NeedleOwner = Needle->GetOwner();
	if (NeedleOwner != this && (!NeedleOwner || !NeedleOwner->IsAttachedTo(this)))
	{
		return;
	}
	if (NeedleComp.Get() != Needle)
	{
		// New needle (first time, or the meter part was swapped): its current pose is "0 kg".
		NeedleComp = Needle;
		NeedleRest = Needle->GetRelativeRotation().Quaternion();

		// The needle moves all the time (broken swing). With collision it is welded into the
		// scale's physics body and every move kicks the body: the scale flies away. No collision.
		TArray<USceneComponent*> NeedleParts;
		Needle->GetChildrenComponents(true, NeedleParts);
		NeedleParts.Add(Needle);
		for (USceneComponent* Comp : NeedleParts)
		{
			if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Comp))
			{
				Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				// ...and keep it off: the part must not give the collision back when it is freed.
				if (ARepairPart* OwnerPart = Cast<ARepairPart>(Prim->GetOwner()))
				{
					OwnerPart->ExcludeExtraBody(Prim);
				}
			}
		}
	}
	const FQuat Turn(NeedleAxis.GetSafeNormal(), FMath::DegreesToRadians(Degrees));
	Needle->SetRelativeRotation(NeedleRest * Turn);
}
