// SteamRepairVR - Drawer.

#include "RepairDrawer.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"

ARepairDrawer::ARepairDrawer()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Slider = CreateDefaultSubobject<USceneComponent>(TEXT("Slider"));
	Slider->SetupAttachment(Root);

	DrawerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawerMesh"));
	DrawerMesh->SetupAttachment(Slider);
	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(Slider);
	SpareSpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SpareSpawnPoint"));
	SpareSpawnPoint->SetupAttachment(Slider);
	SpareSpawnPoint->SetRelativeLocation(FVector(-20.f, 0.f, 10.f));

	for (UStaticMeshComponent* Mesh : { DrawerMesh.Get(), Handle.Get() })
	{
		if (CubeFinder.Succeeded())
		{
			Mesh->SetStaticMesh(CubeFinder.Object);
		}
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(RepairCollision::FreeProfile());
		Mesh->SetSimulatePhysics(false);
		Mesh->SetGenerateOverlapEvents(false);
	}

	// Default: 40 x 50 x 15 cm box, handle on the front (+X) face.
	DrawerMesh->SetRelativeLocation(FVector(-20.f, 0.f, 0.f));
	DrawerMesh->SetRelativeScale3D(FVector(0.4f, 0.5f, 0.15f));
	Handle->SetRelativeLocation(FVector(2.f, 0.f, 0.f));
	Handle->SetRelativeScale3D(FVector(0.03f, 0.2f, 0.03f));
}

void ARepairDrawer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void ARepairDrawer::SetPullDistance(float NewDistance)
{
	PullDistance = FMath::Clamp(NewDistance, 0.f, MaxPullDistance);
	Slider->SetRelativeLocation(FVector(PullDistance, 0.f, 0.f));

	const bool bOpen = PullDistance > 2.f;
	if (bOpen != bWasOpen)
	{
		bWasOpen = bOpen;
		RepairAudio::PlayRandomAt(this, bOpen ? OpenSounds : CloseSounds, Handle->GetComponentLocation());
	}
}

float ARepairDrawer::GetHandX() const
{
	return HoldingHand
		? GetActorTransform().InverseTransformPosition(HoldingHand->GetComponentLocation()).X
		: PullDistance;
}

bool ARepairDrawer::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return HoldingHand == nullptr;
}

void ARepairDrawer::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	HoldingHand = Hand;
	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		GrabOffset = PullDistance - GetHandX();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(VRTimer, this, &ARepairDrawer::VRUpdate, VRUpdateInterval, true);
		}
	}
	else if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, TEXT("[Drawer] grabbed - wheel DOWN to open, UP to close, click to let go"));
	}
}

void ARepairDrawer::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	HoldingHand = nullptr;
}

void ARepairDrawer::ApplyRotation_Implementation(float DeltaDegrees)
{
	SetPullDistance(PullDistance - DeltaDegrees * FPWheelScale);
}

void ARepairDrawer::VRUpdate()
{
	if (!HoldingHand)
	{
		return;
	}
	if (FVector::Dist(HoldingHand->GetComponentLocation(), Handle->GetComponentLocation()) > VRReleaseDistance)
	{
		HoldingHand->Release();
		return;
	}
	SetPullDistance(GetHandX() + GrabOffset);
}

// ------------------------------------------------------------
// Spare parts
// ------------------------------------------------------------
void ARepairDrawer::StoreSpare(AActor* Spare)
{
	if (!Spare || !SpareSpawnPoint)
	{
		return;
	}

	const int32 Row = SparesStored / SparesPerRow;
	const int32 Column = SparesStored % SparesPerRow;
	++SparesStored;

	// Grid centred across the drawer, rows going towards the back (-X).
	const float Y = (Column - (SparesPerRow - 1) * 0.5f) * SpareSpacing;
	const float X = -Row * SpareSpacing;
	const FVector Location = SpareSpawnPoint->GetComponentTransform().TransformPosition(FVector(X, Y, 0.f));

	if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Spare->GetRootComponent()))
	{
		Prim->SetSimulatePhysics(false);
	}
	Spare->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	Spare->AttachToComponent(Slider, FAttachmentTransformRules::KeepWorldTransform);
}
