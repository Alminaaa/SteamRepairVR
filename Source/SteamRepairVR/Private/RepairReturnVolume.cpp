// SteamRepairVR - Return volume (floor safety net).

#include "RepairReturnVolume.h"

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "RepairCollision.h"
#include "RepairPart.h"
#include "RepairScrew.h"
#include "RepairScrewBucket.h"
#include "RepairTool.h"

ARepairReturnVolume::ARepairReturnVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	SetRootComponent(Trigger);
	Trigger->InitBoxExtent(FVector(500.f, 500.f, 10.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_RepairPart, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	Trigger->ShapeColor = FColor(0, 160, 255);

	ReturnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ReturnPoint"));
	ReturnPoint->SetupAttachment(Trigger);
	ReturnPoint->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
}

void ARepairReturnVolume::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ARepairReturnVolume::HandleTriggerBeginOverlap);
}

void ARepairReturnVolume::HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ARepairPart* Part = Cast<ARepairPart>(OtherActor);

	// Only freely falling parts: not held, not in a slot, not attached to anything.
	if (!Part || Part->IsHeld() || Part->CurrentSlot || Part->GetAttachParentActor())
	{
		return;
	}

	if (ARepairTool* Tool = Cast<ARepairTool>(Part))
	{
		Tool->ReturnHome();
		return;
	}

	if (ScrewBucket)
	{
		if (ARepairScrew* Screw = Cast<ARepairScrew>(Part))
		{
			ScrewBucket->StoreScrew(Screw);
			return;
		}
	}

	const FVector2D Scatter = FMath::RandPointInCircle(ReturnScatter);
	Part->TeleportPartTo(ReturnPoint->GetComponentLocation() + FVector(Scatter.X, Scatter.Y, 0.f));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White,
			FString::Printf(TEXT("[Return] %s returned to the desk"), *Part->GetName()));
	}
}
