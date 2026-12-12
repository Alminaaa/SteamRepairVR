// SteamRepairVR - Order hatch.

#include "RepairHatch.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairableBase.h"

namespace
{
	void SetupStaticPiece(UStaticMeshComponent* Mesh, UStaticMesh* CubeMesh)
	{
		if (CubeMesh)
		{
			Mesh->SetStaticMesh(CubeMesh);
		}
		Mesh->SetMobility(EComponentMobility::Movable);
		// RepairPart object type: VR hands find it, parts collide with it. No physics simulation.
		Mesh->SetCollisionProfileName(RepairCollision::FreeProfile());
		Mesh->SetSimulatePhysics(false);
		Mesh->SetGenerateOverlapEvents(false);
	}
}

ARepairHatch::ARepairHatch()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeMesh = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Default size: 50 x 50 cm opening, 50 cm deep (cube mesh is 100 units).
	Shelf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shelf"));
	Shelf->SetupAttachment(Root);
	SetupStaticPiece(Shelf, CubeMesh);
	Shelf->SetRelativeLocation(FVector(-27.f, 0.f, -1.f));
	Shelf->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.02f));

	// Hinge marker: on the hinge line, green arrow (Y) along it. Default = the root.
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);

	DoorPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorPivot"));
	DoorPivot->SetupAttachment(Root);

	Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
	Door->SetupAttachment(DoorPivot);
	SetupStaticPiece(Door, CubeMesh);
	Door->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
	Door->SetRelativeScale3D(FVector(0.02f, 0.5f, 0.5f));

	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(DoorPivot);
	SetupStaticPiece(Handle, CubeMesh);
	Handle->SetRelativeLocation(FVector(3.f, 0.f, 46.f));
	Handle->SetRelativeScale3D(FVector(0.03f, 0.25f, 0.03f));

	ItemSpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ItemSpawnPoint"));
	ItemSpawnPoint->SetupAttachment(Root);
	ItemSpawnPoint->SetRelativeLocation(FVector(-27.f, 0.f, 15.f));

	InsideVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InsideVolume"));
	InsideVolume->SetupAttachment(Root);
	InsideVolume->SetRelativeLocation(FVector(-27.f, 0.f, 25.f));
	InsideVolume->InitBoxExtent(FVector(24.f, 24.f, 24.f));
	InsideVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InsideVolume->SetCollisionObjectType(ECC_WorldDynamic);
	InsideVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InsideVolume->SetCollisionResponseToChannel(ECC_RepairPart, ECR_Overlap);
	InsideVolume->SetGenerateOverlapEvents(true);
	InsideVolume->SetCanEverAffectNavigation(false);
}

void ARepairHatch::BeginPlay()
{
	Super::BeginPlay();
	CaptureClosedPose();
}

void ARepairHatch::CaptureClosedPose()
{
	if (!bClosedPoseCaptured)
	{
		DoorClosedPose = DoorPivot->GetRelativeTransform();
		bClosedPoseCaptured = true;
	}
}

void ARepairHatch::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void ARepairHatch::SetOpenAngle(float NewAngle)
{
	OpenAngle = FMath::Clamp(NewAngle, 0.f, MaxOpenAngle);

	CaptureClosedPose();

	// Swing the closed door pose around the Hinge (all in Root space).
	// In the Hinge's own frame: negative pitch tips the top of the door towards +X (the player).
	const FTransform HingeT = Hinge->GetRelativeTransform();
	const FQuat HingeRot = HingeT.GetRotation();
	const FQuat Swing = HingeRot * FRotator(-OpenAngle, 0.f, 0.f).Quaternion() * HingeRot.Inverse();
	const FVector HingePos = HingeT.GetLocation();

	const FVector NewLocation = HingePos + Swing.RotateVector(DoorClosedPose.GetLocation() - HingePos);
	const FQuat NewRotation = Swing * DoorClosedPose.GetRotation();
	DoorPivot->SetRelativeLocationAndRotation(NewLocation, NewRotation);

	if (!bIsOpen && OpenAngle > OpenThreshold)
	{
		bIsOpen = true;
		RepairAudio::PlayRandomAt(this, OpenSounds, Handle->GetComponentLocation());
		if (HoldingHand)
		{
			HoldingHand->PlayHaptic(0.5f);
		}
		HatchOpened.Broadcast();
	}
	else if (bIsOpen && OpenAngle <= 0.5f)
	{
		bIsOpen = false;
		RepairAudio::PlayRandomAt(this, CloseSounds, Handle->GetComponentLocation());
		if (HoldingHand)
		{
			HoldingHand->PlayHaptic(0.7f); // latch
		}
		HatchClosed.Broadcast();
	}
}

ARepairableBase* ARepairHatch::SpawnItem(TSubclassOf<ARepairableBase> ItemClass)
{
	UWorld* World = GetWorld();
	if (!World || !ItemClass)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ARepairableBase>(ItemClass, ItemSpawnPoint->GetComponentTransform(), Params);
}

TArray<ARepairableBase*> ARepairHatch::GetDeliverableItems() const
{
	TArray<ARepairableBase*> Result;
	TArray<AActor*> Overlapping;
	InsideVolume->GetOverlappingActors(Overlapping, ARepairableBase::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		ARepairableBase* Item = Cast<ARepairableBase>(Actor);
		// Only items the player took out at least once (the fresh order is not "delivered").
		if (Item && !Item->IsHeld() && Item->bHasBeenHandled && !Item->CurrentSlot)
		{
			Result.Add(Item);
		}
	}
	return Result;
}

// ------------------------------------------------------------
// Hand tracking
// ------------------------------------------------------------
float ARepairHatch::GetHandAngle() const
{
	if (!HoldingHand)
	{
		return OpenAngle;
	}
	// Hand position in the Hinge's own space.
	const FVector Local = Hinge->GetComponentTransform().InverseTransformPositionNoScale(HoldingHand->GetComponentLocation());
	// 0 = hand straight above the hinge (closed), 90 = hand towards the player (open).
	return FMath::RadiansToDegrees(FMath::Atan2(Local.X, Local.Z));
}

bool ARepairHatch::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return HoldingHand == nullptr;
}

void ARepairHatch::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	HoldingHand = Hand;
	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		GrabAngleOffset = OpenAngle - GetHandAngle();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(VRTimer, this, &ARepairHatch::VRUpdate, VRUpdateInterval, true);
		}
	}
	else if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, TEXT("[Hatch] grabbed - wheel DOWN to open, UP to close, click to let go"));
	}
}

void ARepairHatch::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	HoldingHand = nullptr;

	// Almost closed -> close it fully (fires HatchClosed).
	if (OpenAngle < SnapClosedAngle)
	{
		SetOpenAngle(0.f);
	}
}

void ARepairHatch::ApplyRotation_Implementation(float DeltaDegrees)
{
	// FP wheel: down (negative) opens.
	SetOpenAngle(OpenAngle - DeltaDegrees * FPWheelScale);
}

void ARepairHatch::VRUpdate()
{
	if (!HoldingHand)
	{
		return;
	}

	if (FVector::Dist(HoldingHand->GetComponentLocation(), Handle->GetComponentLocation()) > VRReleaseDistance)
	{
		HoldingHand->Release(); // -> HandleRelease clears the timer
		return;
	}

	SetOpenAngle(GetHandAngle() + GrabAngleOffset);
}
