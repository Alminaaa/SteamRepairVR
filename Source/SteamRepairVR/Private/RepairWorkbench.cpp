// SteamRepairVR - Tezgâh

#include "RepairWorkbench.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairSlotComponent.h"

ARepairWorkbench::ARepairWorkbench()
{
	PrimaryActorTick.bCanEverTick = false;

	TopMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopMesh"));
	SetRootComponent(TopMesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		TopMesh->SetStaticMesh(CubeMesh.Object);
	}
	TopMesh->SetRelativeScale3D(FVector(1.2f, 0.6f, 0.05f));

	// Slot araması RepairPart tipindeki actor'ları bulduğu için tabla da bu tipte.
	// Fizik simülasyonu yok: sabit bir masa.
	TopMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	TopMesh->SetSimulatePhysics(false);
	TopMesh->SetGenerateOverlapEvents(false);

	// Tablanın üst yüzeyi (küp yarı yüksekliği = 50 birim).
	BenchSlot = CreateDefaultSubobject<URepairSlotComponent>(TEXT("BenchSlot"));
	BenchSlot->SetupAttachment(TopMesh);
	BenchSlot->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	BenchSlot->InitSphereRadius(25.f);
	BenchSlot->bIsRequired = false;
}
