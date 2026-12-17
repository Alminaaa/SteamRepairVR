// SteamRepairVR - Base class for everything that can be attached and detached.

#include "RepairPart.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"
#include "RepairTool.h"
#include "RepairTrash.h"
#include "RepairableBase.h"

ARepairPart::ARepairPart()
{
	// No tick: everything is event driven.
	PrimaryActorTick.bCanEverTick = false;

	PartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PartMesh"));
	SetRootComponent(PartMesh);

	// Default look: 20 cm cube (for testing). Change it in the Blueprint.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CubeMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.2f));
	PartMesh->SetMobility(EComponentMobility::Movable);
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	PartMesh->SetSimulatePhysics(true);
	PartMesh->SetGenerateOverlapEvents(true); // bucket / trash / return volume detect parts
	PartMesh->BodyInstance.bUseCCD = true;     // small parts must not fall through the desk

	AttachPoint = CreateDefaultSubobject<USceneComponent>(TEXT("AttachPoint"));
	AttachPoint->SetupAttachment(PartMesh);
}

void ARepairPart::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyBrokenVisual(); // show the broken look in the editor too
}

void ARepairPart::SetBroken(bool bNewBroken)
{
	bIsBroken = bNewBroken;
	ApplyBrokenVisual();
	NotifyAssemblyChanged();
}

void ARepairPart::ApplyBrokenVisual()
{
	// Only override while broken; the healthy look is whatever the Blueprint set.
	if (PartMesh && BrokenMaterial && bIsBroken)
	{
		for (int32 Index = 0; Index < PartMesh->GetNumMaterials(); ++Index)
		{
			PartMesh->SetMaterial(Index, BrokenMaterial);
		}
	}
}

bool ARepairPart::AddOil(float Seconds)
{
	if (!bNeedsOil || bIsOiled)
	{
		return false;
	}
	OilProgress += Seconds;
	if (OilProgress < OilRequiredSeconds)
	{
		return false;
	}

	bIsOiled = true;
	RepairAudio::PlayRandomAt(this, OiledSounds, GetActorLocation());
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Green, FString::Printf(TEXT("%s oiled"), *GetName()));
	}
	NotifyAssemblyChanged(); // the owner re-checks its repair state
	return true;
}

void ARepairPart::PlaySnapSound() const
{
	RepairAudio::PlayRandomAt(this, SnapSounds, GetActorLocation());
}

// ------------------------------------------------------------
// Locks and assembly notifications
// ------------------------------------------------------------
bool ARepairPart::HasFastenerAttached() const
{
	TInlineComponentArray<URepairSlotComponent*> Slots(this);
	for (const URepairSlotComponent* Slot : Slots)
	{
		if (Slot && Slot->CurrentPart && Slot->CurrentPart->bIsFastener)
		{
			return true;
		}
	}
	return false;
}

FString ARepairPart::GetLockReason() const
{
	// A free part can always be grabbed.
	if (!CurrentSlot)
	{
		return FString();
	}

	FName Blocker;
	if (CurrentSlot->IsBlockedBy(Blocker))
	{
		return FString::Printf(TEXT("blocked while %s is attached"), *Blocker.ToString());
	}

	if (HasFastenerAttached())
	{
		return TEXT("remove its screws / bolts first");
	}

	return FString();
}

ARepairableBase* ARepairPart::FindOwningRepairable() const
{
	const URepairSlotComponent* Slot = CurrentSlot.Get();
	while (Slot)
	{
		AActor* SlotOwner = Slot->GetOwner();
		if (ARepairableBase* Base = Cast<ARepairableBase>(SlotOwner))
		{
			return Base;
		}
		const ARepairPart* ParentPart = Cast<ARepairPart>(SlotOwner);
		Slot = ParentPart ? ParentPart->CurrentSlot.Get() : nullptr;
	}
	return nullptr;
}

bool ARepairPart::CanUseSlot(const URepairSlotComponent* Slot) const
{
	return Slot && !Slot->bIsToolTip;
}

void ARepairPart::NotifyAssemblyChanged()
{
	// Forward to the parent part (the chain goes up to the repairable object).
	if (CurrentSlot)
	{
		if (ARepairPart* Parent = Cast<ARepairPart>(CurrentSlot->GetOwner()))
		{
			Parent->NotifyAssemblyChanged();
		}
	}
}

// ------------------------------------------------------------
// Slot search: only on release, a single query.
// ------------------------------------------------------------
URepairSlotComponent* ARepairPart::FindBestSlot(float ExtraRadius) const
{
	UWorld* World = GetWorld();
	if (!World || !AttachPoint)
	{
		return nullptr;
	}

	const FVector Origin = AttachPoint->GetComponentLocation();
	ExtraRadius = FMath::Max(0.f, ExtraRadius);

	// Nearby actors of type RepairPart (except ourselves).
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairFindSlot), false, this);
	World->OverlapMultiByObjectType(
		Overlaps,
		Origin,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart),
		FCollisionShape::MakeSphere(SlotSearchRadius + ExtraRadius),
		Params);

	URepairSlotComponent* BestSlot = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	TSet<const AActor*> CheckedActors;

	// Diagnostics
	int32 SlotCount = 0;
	const URepairSlotComponent* NearestAny = nullptr;
	float NearestAnyDist = TNumericLimits<float>::Max();
	FString NearestReason;

	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || CheckedActors.Contains(Other))
		{
			continue;
		}
		CheckedActors.Add(Other);

		// Never snap onto a part that is attached to us (would create a loop).
		if (Other->IsAttachedTo(this))
		{
			continue;
		}

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!Slot || !CanUseSlot(Slot))
			{
				continue;
			}
			++SlotCount;

			const float Dist = FVector::Dist(Origin, Slot->GetComponentLocation());
			const float Limit = Slot->GetSnapRadius() + ExtraRadius + GetExtraSnapRadius(Slot);

			FString Reason;
			FName Blocker;
			if (Slot->IsOccupied())
			{
				Reason = TEXT("slot occupied");
			}
			else if (Slot->IsBlockedBy(Blocker))
			{
				Reason = FString::Printf(TEXT("locked (%s attached)"), *Blocker.ToString());
			}
			else if (!Slot->bIsToolTip && !Slot->AcceptedFitTag.IsValid())
			{
				Reason = TEXT("slot AcceptedFitTag is empty");
			}
			else if (!Slot->CanAccept(this))
			{
				Reason = FString::Printf(TEXT("does not fit (part: %s, slot: %s)"),
					*FitTag.ToString(), *Slot->AcceptedFitTag.ToString());
			}
			else if (Dist > Limit)
			{
				Reason = FString::Printf(TEXT("too far (%.0f cm, limit %.0f cm)"), Dist, Limit);
			}

			if (Dist < NearestAnyDist)
			{
				NearestAnyDist = Dist;
				NearestAny = Slot;
				NearestReason = Reason;
			}

			if (Reason.IsEmpty() && Dist * Dist < BestDistSq)
			{
				BestDistSq = Dist * Dist;
				BestSlot = Slot;
			}
		}
	}

	if (bDebugSlotSearch && GEngine)
	{
		FString Msg;
		if (BestSlot)
		{
			Msg = FString::Printf(TEXT("[%s] Slot found: %s (%.0f cm)"), *GetName(), *BestSlot->GetName(), FMath::Sqrt(BestDistSq));
		}
		else if (SlotCount == 0)
		{
			Msg = FString::Printf(TEXT("[%s] No slot nearby (RepairPart actors within %.0f cm: %d)"),
				*GetName(), SlotSearchRadius + ExtraRadius, CheckedActors.Num());
		}
		else
		{
			Msg = FString::Printf(TEXT("[%s] %d slots, none usable. Nearest %s: %s"),
				*GetName(), SlotCount, NearestAny ? *NearestAny->GetName() : TEXT("?"), *NearestReason);
		}
		GEngine->AddOnScreenDebugMessage(-1, 4.f, BestSlot ? FColor::Green : FColor::Orange, Msg);
	}

	return BestSlot;
}

// ------------------------------------------------------------
// Snapping: AttachPoint goes to the slot's location and rotation.
// ------------------------------------------------------------
void ARepairPart::SnapToSlot(URepairSlotComponent* Slot)
{
	if (!Slot)
	{
		return;
	}

	PartMesh->SetSimulatePhysics(false);
	PartMesh->SetCollisionProfileName(RepairCollision::AttachedProfile());
	SetExtraPhysicsCollision(false);

	AttachToComponent(Slot, FAttachmentTransformRules::KeepWorldTransform);

	// First match the slot rotation...
	SetActorRotation(Slot->GetComponentRotation(), ETeleportType::TeleportPhysics);

	// ...then move so that AttachPoint sits exactly on the slot.
	const FVector Offset = AttachPoint->GetComponentLocation() - GetActorLocation();
	SetActorLocation(Slot->GetComponentLocation() - Offset, false, nullptr, ETeleportType::TeleportPhysics);

	CurrentSlot = Slot;
}

void ARepairPart::MakeFree()
{
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	SetExtraPhysicsCollision(true);
	PartMesh->SetSimulatePhysics(true);
}

void ARepairPart::CollectExtraBodies()
{
	bExtraBodiesCollected = true;
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (!Prim || Prim == PartMesh || Prim->IsA<URepairSlotComponent>())
		{
			continue;
		}
		const ECollisionEnabled::Type Enabled = Prim->GetCollisionEnabled();
		// Only meshes that can push something (query-only areas like the scale's WeighArea stay as they are).
		if (Enabled == ECollisionEnabled::QueryAndPhysics || Enabled == ECollisionEnabled::PhysicsOnly)
		{
			ExtraBodies.Add(Prim);
			ExtraOriginalCollision.Add(Enabled);
		}
	}
}

void ARepairPart::ExcludeExtraBody(UPrimitiveComponent* Prim)
{
	if (!bExtraBodiesCollected)
	{
		CollectExtraBodies();
	}
	for (int32 Index = ExtraBodies.Num() - 1; Index >= 0; --Index)
	{
		if (ExtraBodies[Index].Get() == Prim)
		{
			ExtraBodies.RemoveAt(Index);
			ExtraOriginalCollision.RemoveAt(Index);
		}
	}
}

void ARepairPart::SetExtraPhysicsCollision(bool bPhysics)
{
	if (!bExtraBodiesCollected)
	{
		CollectExtraBodies();
	}
	for (int32 Index = 0; Index < ExtraBodies.Num(); ++Index)
	{
		if (UPrimitiveComponent* Prim = ExtraBodies[Index].Get())
		{
			Prim->SetCollisionEnabled(bPhysics ? ExtraOriginalCollision[Index].GetValue() : ECollisionEnabled::QueryOnly);
		}
	}
}

// ------------------------------------------------------------
// Teleport / destroy helpers (trash, return volume, hatch delivery)
// ------------------------------------------------------------
void ARepairPart::TeleportPartTo(const FVector& Location)
{
	if (CurrentSlot)
	{
		URepairSlotComponent* OldSlot = CurrentSlot;
		CurrentSlot = nullptr;
		OldSlot->DetachPart();
	}

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	MakeFree();
	PartMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	PartMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
}

void ARepairPart::ReleaseAttachedPartsTo(const FVector& Location)
{
	TInlineComponentArray<URepairSlotComponent*> Slots(this);
	for (URepairSlotComponent* Slot : Slots)
	{
		if (Slot && Slot->CurrentPart)
		{
			const FVector2D Scatter = FMath::RandPointInCircle(10.f);
			Slot->CurrentPart->TeleportPartTo(Location + FVector(Scatter.X, Scatter.Y, 0.f));
		}
	}
}

void ARepairPart::DestroyWithAttachedParts()
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);

	// Tools are never destroyed (e.g. a screwdriver still engaged on a screw).
	for (AActor* Child : Attached)
	{
		if (ARepairTool* Tool = Cast<ARepairTool>(Child))
		{
			Tool->ReturnHome();
		}
	}
	for (AActor* Child : Attached)
	{
		if (IsValid(Child) && !Child->IsA<ARepairTool>())
		{
			Child->Destroy();
		}
	}
	Destroy();
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
bool ARepairPart::CanGrab_Implementation(URepairHandComponent* Hand)
{
	// Fixed part in its slot: can be held, but it does not come out.
	if (bCannotBeRemoved && CurrentSlot)
	{
		return !IsHeld();
	}
	return GetLockReason().IsEmpty();
}

void ARepairPart::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!Hand)
	{
		return;
	}

	// Fixed part: the hand only holds it, it stays in the slot with its collision.
	if (bCannotBeRemoved && CurrentSlot)
	{
		HoldingHand = Hand;
		bHasBeenHandled = true;
		return;
	}

	// Leave the slot first.
	if (CurrentSlot)
	{
		URepairSlotComponent* OldSlot = CurrentSlot;
		CurrentSlot = nullptr;
		OldSlot->DetachPart();
	}

	PartMesh->SetSimulatePhysics(false);
	PartMesh->SetCollisionProfileName(RepairCollision::HeldProfile());
	SetExtraPhysicsCollision(false);

	AttachToComponent(Hand, FAttachmentTransformRules::KeepWorldTransform);

	// FP debug hand: the object jumps in front of the hand. VR hand: stays where it was grabbed.
	if (Hand->bSnapHeldToHand)
	{
		SetActorRelativeLocation(FVector::ZeroVector);
	}

	HoldingHand = Hand;
	bHasBeenHandled = true;
	RepairAudio::PlayRandomAt(this, PickupSounds, GetActorLocation());
}

void ARepairPart::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	// Fixed part: just let go, it never left the slot.
	if (bCannotBeRemoved && CurrentSlot)
	{
		HoldingHand = nullptr;
		return;
	}

	HoldingHand = nullptr;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	if (URepairSlotComponent* BestSlot = FindBestSlot(Hand ? Hand->SnapAssist : 0.f))
	{
		if (BestSlot->AttachPart(this))
		{
			if (Hand)
			{
				Hand->PlayHaptic(0.6f); // "click" into the slot
			}
			return;
		}
	}

	MakeFree();
	HandleDroppedFree();
}

void ARepairPart::HandleDroppedFree()
{
	// Released inside the trash? (the trash's own overlap event does not fire again
	// because the held part was already overlapping it)
	TArray<AActor*> Trashes;
	PartMesh->GetOverlappingActors(Trashes, ARepairTrash::StaticClass());
	if (Trashes.Num() > 0)
	{
		CastChecked<ARepairTrash>(Trashes[0])->ProcessPart(this);
	}
}
