// SteamRepairVR - Vida kovası

#include "RepairScrewBucket.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairScrew.h"
#include "RepairScrewdriver.h"

ARepairScrewBucket::ARepairScrewBucket()
{
	PrimaryActorTick.bCanEverTick = false;

	// Algılama kutusu: sadece RepairPart objeleriyle overlap, başka hiçbir şeyi etkilemez.
	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	SetRootComponent(Trigger);
	Trigger->InitBoxExtent(FVector(15.f, 15.f, 20.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_RepairPart, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);

	// Görünüm: basit bir silindir (30 cm çap, 20 cm boy), collision yok.
	BucketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BucketMesh"));
	BucketMesh->SetupAttachment(Trigger);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		BucketMesh->SetStaticMesh(CylinderMesh.Object);
	}
	BucketMesh->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.2f));
	BucketMesh->SetRelativeLocation(FVector(0.f, 0.f, -10.f));
	BucketMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	// Vidalar silindirin üst yüzüne dizilir.
	StorePoint = CreateDefaultSubobject<USceneComponent>(TEXT("StorePoint"));
	StorePoint->SetupAttachment(Trigger);
	StorePoint->SetRelativeLocation(FVector(0.f, 0.f, 1.f));
}

int32 ARepairScrewBucket::GetStoredCount() const
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached);
	int32 Count = 0;
	for (const AActor* A : Attached)
	{
		Count += A && A->IsA<ARepairScrew>() ? 1 : 0;
	}
	return Count;
}

void ARepairScrewBucket::StoreScrew(ARepairScrew* Screw)
{
	if (!Screw || Screw->IsHeld() || Screw->CurrentSlot || Screw->GetAttachParentActor() == this)
	{
		return;
	}

	Screw->PartMesh->SetSimulatePhysics(false);
	Screw->PartMesh->SetCollisionProfileName(RepairCollision::AttachedProfile());
	Screw->AttachToComponent(StorePoint, FAttachmentTransformRules::KeepWorldTransform);

	// Rastgele yere yatır.
	const FVector2D Offset = FMath::RandPointInCircle(StoreRadius);
	const float LayerHeight = 1.f * (GetStoredCount() / 6);
	Screw->SetActorRelativeLocation(FVector(Offset.X, Offset.Y, 1.f + LayerHeight));
	Screw->SetActorRelativeRotation(FRotator(90.f, FMath::FRandRange(0.f, 360.f), 0.f));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White,
			FString::Printf(TEXT("[Kova] Vida kondu (%d)"), GetStoredCount()));
	}
}

void ARepairScrewBucket::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ARepairScrewBucket::HandleTriggerBeginOverlap);
}

void ARepairScrewBucket::HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// Ucunda vida olan tornavida girdi -> vidayı kovaya düşür.
	if (ARepairScrewdriver* Screwdriver = Cast<ARepairScrewdriver>(OtherActor))
	{
		if (!Screwdriver->IsEngaged())
		{
			if (ARepairScrew* Screw = Screwdriver->ReleaseTipScrew())
			{
				StoreScrew(Screw);
			}
		}
		return;
	}

	// Serbest düşen vida girdi -> kovada sakla.
	if (ARepairScrew* Screw = Cast<ARepairScrew>(OtherActor))
	{
		StoreScrew(Screw);
	}
}
