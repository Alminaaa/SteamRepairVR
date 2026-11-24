// SteamRepairVR - Workbench.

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

	// The slot search looks for RepairPart actors, so the table top uses that type too.
	// No physics simulation: a fixed table.
	TopMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	TopMesh->SetSimulatePhysics(false);
	TopMesh->SetGenerateOverlapEvents(false);

	// Top surface of the table (half height of the cube = 50 units).
	BenchSlot = CreateDefaultSubobject<URepairSlotComponent>(TEXT("BenchSlot"));
	BenchSlot->SetupAttachment(TopMesh);
	BenchSlot->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	BenchSlot->InitSphereRadius(25.f);
	BenchSlot->bIsRequired = false;
}
