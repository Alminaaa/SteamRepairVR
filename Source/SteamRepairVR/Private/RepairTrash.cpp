// SteamRepairVR - Trash bin.

#include "RepairTrash.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHatch.h"
#include "RepairPart.h"
#include "RepairTool.h"
#include "RepairableBase.h"

ARepairTrash::ARepairTrash()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	SetRootComponent(Trigger);
	Trigger->InitBoxExtent(FVector(20.f, 20.f, 25.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_RepairPart, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	Trigger->ShapeColor = FColor(200, 60, 60);

	BinMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BinMesh"));
	BinMesh->SetupAttachment(Trigger);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		BinMesh->SetStaticMesh(CylinderMesh.Object);
	}
	BinMesh->SetRelativeScale3D(FVector(0.4f, 0.4f, 0.5f));
	BinMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	ReturnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ReturnPoint"));
	ReturnPoint->SetupAttachment(Trigger);
	ReturnPoint->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
}

void ARepairTrash::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ARepairTrash::HandleTriggerBeginOverlap);
}

void ARepairTrash::HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ProcessPart(Cast<ARepairPart>(OtherActor));
}

void ARepairTrash::ProcessPart(ARepairPart* Part)
{
	// Only free parts: not held, not in a slot, not attached to something (bucket etc.).
	if (!IsValid(Part) || Part->IsHeld() || Part->CurrentSlot || Part->GetAttachParentActor())
	{
		return;
	}

	// Tools always go home.
	if (ARepairTool* Tool = Cast<ARepairTool>(Part))
	{
		Tool->ReturnHome();
		RepairAudio::PlayRandomAt(this, RejectSounds, GetActorLocation());
		return;
	}

	// The repairable object itself is never destroyed.
	if (Cast<ARepairableBase>(Part))
	{
		const FVector Target = Hatch ? Hatch->ItemSpawnPoint->GetComponentLocation() : ReturnPoint->GetComponentLocation();
		Part->TeleportPartTo(Target);
		RepairAudio::PlayRandomAt(this, RejectSounds, GetActorLocation());
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange, TEXT("[Trash] the object itself cannot be thrown away"));
		}
		return;
	}

	// Healthy part: back to the desk.
	if (!Part->bIsBroken)
	{
		Part->TeleportPartTo(ReturnPoint->GetComponentLocation());
		RepairAudio::PlayRandomAt(this, RejectSounds, GetActorLocation());
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange,
				FString::Printf(TEXT("[Trash] %s is not broken - returned to the desk"), *Part->GetName()));
		}
		return;
	}

	// Broken part: save anything attached to it, then destroy it.
	Part->ReleaseAttachedPartsTo(ReturnPoint->GetComponentLocation());
	RepairAudio::PlayRandomAt(this, DestroySounds, GetActorLocation());
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White,
			FString::Printf(TEXT("[Trash] %s destroyed"), *Part->GetName()));
	}
	Part->DestroyWithAttachedParts();
}
