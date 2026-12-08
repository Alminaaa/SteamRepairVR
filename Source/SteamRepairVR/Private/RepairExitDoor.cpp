// SteamRepairVR - Submarine style exit door.

#include "RepairExitDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"

namespace
{
	void SetupDoorPiece(UStaticMeshComponent* Piece, UStaticMesh* DefaultMesh)
	{
		if (DefaultMesh)
		{
			Piece->SetStaticMesh(DefaultMesh);
		}
		Piece->SetMobility(EComponentMobility::Movable);
		// RepairPart object type: VR hands find it. No physics simulation.
		Piece->SetCollisionProfileName(RepairCollision::FreeProfile());
		Piece->SetSimulatePhysics(false);
		Piece->SetGenerateOverlapEvents(false);
	}
}

ARepairExitDoor::ARepairExitDoor()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// New root = hinge line. The inherited Mesh becomes an optional frame (empty by default).
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Mesh->SetupAttachment(Root);
	Mesh->SetStaticMesh(nullptr);
	Mesh->SetRelativeScale3D(FVector(1.f));

	DoorPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorPivot"));
	DoorPivot->SetupAttachment(Root);

	// Default door: 90 cm wide, 190 cm high, 6 cm thick, extending along +Y from the hinge.
	Door = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Door"));
	Door->SetupAttachment(DoorPivot);
	SetupDoorPiece(Door, CubeFinder.Succeeded() ? CubeFinder.Object : nullptr);
	Door->SetRelativeLocation(FVector(0.f, 45.f, 95.f));
	Door->SetRelativeScale3D(FVector(0.06f, 0.9f, 1.9f));

	// Wheel on the player side (+X) of the door, turning around WheelPivot's X axis.
	WheelPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WheelPivot"));
	WheelPivot->SetupAttachment(DoorPivot);
	WheelPivot->SetRelativeLocation(FVector(8.f, 45.f, 105.f));

	// Default wheel: 50 cm cylinder lying on the door (cylinder axis Z turned to X).
	Wheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wheel"));
	Wheel->SetupAttachment(WheelPivot);
	SetupDoorPiece(Wheel, CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr);
	Wheel->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	Wheel->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.05f));
}

void ARepairExitDoor::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoCenterWheel)
	{
		AutoCenterWheel();
	}
	DoorPivotBaseRotation = DoorPivot->GetRelativeRotation().Quaternion();
	WheelPivotBaseRotation = WheelPivot->GetRelativeRotation().Quaternion();
}

void ARepairExitDoor::AutoCenterWheel()
{
	const UStaticMesh* WheelMesh = Wheel ? Wheel->GetStaticMesh() : nullptr;
	if (!WheelMesh)
	{
		return;
	}

	// Wheel mesh bounds in its own space -> centre in world, thinnest side = turning axis.
	const FBox LocalBox = WheelMesh->GetBoundingBox();
	const FTransform WheelWorld = Wheel->GetComponentTransform();
	const FVector Extent = LocalBox.GetExtent() * WheelWorld.GetScale3D().GetAbs();

	int32 ThinAxis = 0;
	if (Extent.Y < Extent[ThinAxis]) { ThinAxis = 1; }
	if (Extent.Z < Extent[ThinAxis]) { ThinAxis = 2; }
	const FVector LocalAxis = ThinAxis == 0 ? FVector::ForwardVector : ThinAxis == 1 ? FVector::RightVector : FVector::UpVector;

	FVector AxisWorld = WheelWorld.TransformVectorNoScale(LocalAxis).GetSafeNormal();
	// Keep the axis pointing to the player side (+X of the door actor).
	if (FVector::DotProduct(AxisWorld, GetActorForwardVector()) < 0.f)
	{
		AxisWorld = -AxisWorld;
	}
	const FVector CentreWorld = WheelWorld.TransformPosition(LocalBox.GetCenter());

	// Move the pivot, then put the wheel back where it was (it is a child of the pivot).
	WheelPivot->SetWorldLocationAndRotation(CentreWorld, FRotationMatrix::MakeFromX(AxisWorld).Rotator());
	Wheel->SetWorldTransform(WheelWorld);
}

void ARepairExitDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVR();
	Super::EndPlay(EndPlayReason);
}

void ARepairExitDoor::Message(const FString& Text, const FColor& Color) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.5f, Color, FString::Printf(TEXT("[Door] %s"), *Text));
	}
}

void ARepairExitDoor::SetCanOpen(bool bNewCanOpen)
{
	bCanOpen = bNewCanOpen;
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
bool ARepairExitDoor::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return bEnabled && HoldingHand == nullptr && !bExitFired;
}

void ARepairExitDoor::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	// Day not finished: behave like the old door button (day manager says "not done yet").
	if (!IsOpenable())
	{
		Super::HandleGrab_Implementation(Hand);
		return;
	}

	HoldingHand = Hand;
	const bool bVR = Hand && Hand->GrabMode == ERepairGrabMode::Proximity;

	if (!bUnlocked)
	{
		Message(bVR ? TEXT("Turn the wheel") : TEXT("Turn the wheel with the mouse wheel, click to let go"));
		bHasWheelRef = bVR && GetWheelHandReference(PrevWheelRef);

		// Wrist twist: use the hand axis most perpendicular to the wheel axis.
		if (bVR && Hand)
		{
			const FVector Axis = WheelPivot->GetForwardVector();
			const FVector HandAxes[3] = { Hand->GetForwardVector(), Hand->GetRightVector(), Hand->GetUpVector() };
			float BestDot = 2.f;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				const float Dot = FMath::Abs(FVector::DotProduct(HandAxes[Index], Axis));
				if (Dot < BestDot)
				{
					BestDot = Dot;
					TwistHandAxis = Index;
				}
			}
			bHasTwistRef = GetWheelTwistReference(PrevTwistRef);
		}
	}
	else
	{
		Message(bVR ? TEXT("Pull the door towards you") : TEXT("Mouse wheel DOWN to pull the door open"));
		DoorGrabOffset = OpenAngle - GetDoorHandAngle();
	}

	if (bVR)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(VRTimer, this, &ARepairExitDoor::VRUpdate, VRUpdateInterval, true);
		}
	}
}

void ARepairExitDoor::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	StopVR();
	HoldingHand = nullptr;
}

void ARepairExitDoor::ApplyRotation_Implementation(float DeltaDegrees)
{
	if (!HoldingHand)
	{
		return;
	}
	if (!bUnlocked)
	{
		TurnWheel(DeltaDegrees * FPWheelScale);
	}
	else
	{
		// FP wheel: down (negative) opens, like the hatch.
		SetDoorAngle(OpenAngle - DeltaDegrees * FPDoorScale);
	}
}

// ------------------------------------------------------------
// Wheel / door
// ------------------------------------------------------------
void ARepairExitDoor::TurnWheel(float DeltaDegrees)
{
	if (bUnlocked || FMath::IsNearlyZero(DeltaDegrees))
	{
		return;
	}

	WheelAngle += DeltaDegrees;
	WheelPivot->SetRelativeRotation(WheelPivotBaseRotation * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(WheelAngle)));

	const float Turned = FMath::Abs(WheelAngle);
	if (Turned >= NextWheelSoundAt + WheelSoundStep)
	{
		NextWheelSoundAt = Turned;
		RepairAudio::PlayRandomAt(this, WheelTurnSounds, WheelPivot->GetComponentLocation());
	}

	if (Turned >= WheelDegreesToUnlock)
	{
		bUnlocked = true;
		RepairAudio::PlayRandomAt(this, UnlockSounds, WheelPivot->GetComponentLocation());
		Message(TEXT("Unlocked - pull the door"), FColor::Green);

		// Switch to door mode while still holding (VR: pull right away).
		DoorGrabOffset = OpenAngle - GetDoorHandAngle();
	}
}

void ARepairExitDoor::SetDoorAngle(float NewAngle)
{
	if (!bUnlocked)
	{
		return;
	}
	OpenAngle = FMath::Clamp(NewAngle, 0.f, MaxOpenAngle);
	// Negative yaw swings the free edge (+Y) towards +X (the player).
	DoorPivot->SetRelativeRotation(FQuat(FVector::UpVector, -FMath::DegreesToRadians(OpenAngle)) * DoorPivotBaseRotation);

	if (!bOpenSoundPlayed && OpenAngle > 3.f)
	{
		bOpenSoundPlayed = true;
		RepairAudio::PlayRandomAt(this, DoorOpenSounds, Door->GetComponentLocation());
	}

	if (!bExitFired && OpenAngle >= OpenAngleToExit)
	{
		bExitFired = true;
		StopVR();
		if (HoldingHand)
		{
			URepairHandComponent* Hand = HoldingHand;
			HoldingHand = nullptr;
			Hand->Release();
		}
		// Day manager listens to Activated -> ends the day.
		RepairAudio::PlayRandomAt(this, ActivateSounds, GetActorLocation());
		ReceiveActivated();
		Activated.Broadcast(this);
	}
}

// ------------------------------------------------------------
// VR hand tracking
// ------------------------------------------------------------
void ARepairExitDoor::StopVR()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bHasWheelRef = false;
	bHasTwistRef = false;
}

float ARepairExitDoor::SignedAngleAround(const FVector& From, const FVector& To, const FVector& Axis)
{
	return FMath::RadiansToDegrees(FMath::Atan2(
		FVector::DotProduct(FVector::CrossProduct(From, To), Axis),
		FVector::DotProduct(From, To)));
}

bool ARepairExitDoor::GetWheelTwistReference(FVector& OutRef) const
{
	if (!HoldingHand)
	{
		return false;
	}
	const FVector HandAxis = TwistHandAxis == 0 ? HoldingHand->GetForwardVector()
		: TwistHandAxis == 1 ? HoldingHand->GetRightVector()
		: HoldingHand->GetUpVector();
	OutRef = FVector::VectorPlaneProject(HandAxis, WheelPivot->GetForwardVector());
	if (OutRef.SizeSquared() < 0.01f)
	{
		return false;
	}
	return OutRef.Normalize();
}

bool ARepairExitDoor::GetWheelHandReference(FVector& OutRef) const
{
	if (!HoldingHand)
	{
		return false;
	}
	const FVector Axis = WheelPivot->GetForwardVector();
	OutRef = FVector::VectorPlaneProject(HoldingHand->GetComponentLocation() - WheelPivot->GetComponentLocation(), Axis);
	// Too close to the centre: the angle is not reliable.
	if (OutRef.SizeSquared() < 9.f)
	{
		return false;
	}
	return OutRef.Normalize();
}

float ARepairExitDoor::GetDoorHandAngle() const
{
	if (!HoldingHand)
	{
		return OpenAngle;
	}
	// Hand position in actor space, around the hinge: 0 = along +Y (closed), 90 = along +X.
	const FVector Local = GetActorTransform().InverseTransformPosition(HoldingHand->GetComponentLocation()) - DoorPivot->GetRelativeLocation();
	return FMath::RadiansToDegrees(FMath::Atan2(Local.X, Local.Y));
}

void ARepairExitDoor::VRUpdate()
{
	if (!HoldingHand)
	{
		StopVR();
		return;
	}

	const FVector Anchor = bUnlocked ? Door->GetComponentLocation() : WheelPivot->GetComponentLocation();
	const float Limit = bUnlocked ? VRReleaseDistance + 60.f : VRReleaseDistance; // the door is big
	if (FVector::Dist(HoldingHand->GetComponentLocation(), Anchor) > Limit)
	{
		HoldingHand->Release(); // -> HandleRelease -> StopVR
		return;
	}

	if (bUnlocked)
	{
		SetDoorAngle(GetDoorHandAngle() + DoorGrabOffset);
		return;
	}

	// Two ways to turn, the bigger one wins each update (no double counting):
	//   arc   = the hand moves around the wheel centre (holding the rim)
	//   twist = the wrist rotates (holding the hub)
	const FVector Axis = WheelPivot->GetForwardVector();
	float ArcDegrees = 0.f;
	float TwistDegrees = 0.f;

	FVector CurrentRef;
	if (GetWheelHandReference(CurrentRef))
	{
		if (bHasWheelRef)
		{
			ArcDegrees = SignedAngleAround(PrevWheelRef, CurrentRef, Axis);
		}
		PrevWheelRef = CurrentRef;
		bHasWheelRef = true;
	}
	else
	{
		bHasWheelRef = false; // too close to the centre: arc is unreliable
	}

	FVector CurrentTwist;
	if (GetWheelTwistReference(CurrentTwist))
	{
		if (bHasTwistRef)
		{
			TwistDegrees = SignedAngleAround(PrevTwistRef, CurrentTwist, Axis);
		}
		PrevTwistRef = CurrentTwist;
		bHasTwistRef = true;
	}

	const float Degrees = FMath::Abs(TwistDegrees) > FMath::Abs(ArcDegrees) ? TwistDegrees : ArcDegrees;
	if (FMath::Abs(Degrees) > 0.2f)
	{
		TurnWheel(Degrees);
	}
}
