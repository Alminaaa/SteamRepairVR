// SteamRepairVR - Tool wall area.

#include "RepairToolWall.h"

#include "Components/BoxComponent.h"
#include "RepairCollision.h"

ARepairToolWall::ARepairToolWall()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->InitBoxExtent(FVector(15.f, 60.f, 50.f));
	Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Area->SetCollisionObjectType(ECC_WorldDynamic);
	Area->SetCollisionResponseToAllChannels(ECR_Ignore);
	Area->SetCollisionResponseToChannel(ECC_RepairPart, ECR_Overlap);
	Area->SetGenerateOverlapEvents(true);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(120, 220, 120);
}
