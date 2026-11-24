// SteamRepairVR - Simple one-shot interaction.

#include "RepairInteractButton.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"

ARepairInteractButton::ARepairInteractButton()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Mesh->SetStaticMesh(CubeFinder.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.1f));
	Mesh->SetMobility(EComponentMobility::Movable);
	// RepairPart object type so VR hands can find it. No physics simulation.
	Mesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	Mesh->SetSimulatePhysics(false);
	Mesh->SetGenerateOverlapEvents(false);
}

void ARepairInteractButton::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	RepairAudio::PlayRandomAt(this, ActivateSounds, GetActorLocation());
	ReceiveActivated();
	Activated.Broadcast(this);

	// Let go on the next frame (the hand is still inside its grab call right now).
	if (Hand)
	{
		if (UWorld* World = GetWorld())
		{
			TWeakObjectPtr<URepairHandComponent> WeakHand(Hand);
			TWeakObjectPtr<ARepairInteractButton> WeakThis(this);
			World->GetTimerManager().SetTimerForNextTick([WeakHand, WeakThis]()
			{
				if (WeakHand.IsValid() && WeakThis.IsValid() && WeakHand->HeldActor == WeakThis.Get())
				{
					WeakHand->Release();
				}
			});
		}
	}
}
