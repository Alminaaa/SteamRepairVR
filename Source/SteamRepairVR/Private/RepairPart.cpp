// SteamRepairVR - Takılıp çıkarılabilen her şeyin atası

#include "RepairPart.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"
#include "RepairableBase.h"

ARepairPart::ARepairPart()
{
	// Tick yok: her şey olay tabanlı.
	PrimaryActorTick.bCanEverTick = false;

	PartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PartMesh"));
	SetRootComponent(PartMesh);

	// Varsayılan görünüm: 20 cm'lik küp (test için). Blueprint'te değiştirilebilir.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CubeMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.2f));
	PartMesh->SetMobility(EComponentMobility::Movable);
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	PartMesh->SetSimulatePhysics(true);
	PartMesh->SetGenerateOverlapEvents(true); // kova / geri getirme alanı algılayabilsin
	PartMesh->BodyInstance.bUseCCD = true; // küçük parçalar masanın içinden geçmesin

	AttachPoint = CreateDefaultSubobject<USceneComponent>(TEXT("AttachPoint"));
	AttachPoint->SetupAttachment(PartMesh);
}

void ARepairPart::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyBrokenVisual(); // editörde de bozuk görünümü göster
}

void ARepairPart::SetBroken(bool bNewBroken)
{
	bIsBroken = bNewBroken;
	ApplyBrokenVisual();
	NotifyAssemblyChanged();
}

void ARepairPart::ApplyBrokenVisual()
{
	// Sadece bozukken değiştir; sağlam halde Blueprint'te verilen material'e dokunma.
	if (PartMesh && BrokenMaterial && bIsBroken)
	{
		PartMesh->SetMaterial(0, BrokenMaterial);
	}
}

// ------------------------------------------------------------
// Kilitler ve montaj bildirimi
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
	// Serbest duran parça her zaman alınabilir.
	if (!CurrentSlot)
	{
		return FString();
	}

	FName Blocker;
	if (CurrentSlot->IsBlockedBy(Blocker))
	{
		return FString::Printf(TEXT("%s takiliyken erisilemez"), *Blocker.ToString());
	}

	if (HasFastenerAttached())
	{
		return TEXT("uzerinde vida/pim var, once onlari cikar");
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
	// Haberi bir üstteki parçaya ilet (zincir ana objeye kadar çıkar).
	if (CurrentSlot)
	{
		if (ARepairPart* Parent = Cast<ARepairPart>(CurrentSlot->GetOwner()))
		{
			Parent->NotifyAssemblyChanged();
		}
	}
}

// ------------------------------------------------------------
// Slot arama: sadece bırakma anında, tek seferlik.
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

	// Yakındaki RepairPart tipindeki actor'ları bul (kendimiz hariç).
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

	// Teşhis bilgisi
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

		// Kendimize bağlı bir parçanın slotuna takılamayız (sonsuz döngü olur).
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
			const float Limit = Slot->GetSnapRadius() + ExtraRadius;

			FString Reason;
			FName Blocker;
			if (Slot->IsOccupied())
			{
				Reason = TEXT("slot dolu");
			}
			else if (Slot->IsBlockedBy(Blocker))
			{
				Reason = FString::Printf(TEXT("kilitli (%s takili)"), *Blocker.ToString());
			}
			else if (!Slot->AcceptedFitTag.IsValid())
			{
				Reason = TEXT("slotun AcceptedFitTag'i bos");
			}
			else if (!Slot->CanAccept(this))
			{
				Reason = FString::Printf(TEXT("FitTag uymuyor (parca: %s, slot: %s)"),
					*FitTag.ToString(), *Slot->AcceptedFitTag.ToString());
			}
			else if (Dist > Limit)
			{
				Reason = FString::Printf(TEXT("cok uzak (%.0f cm, sinir %.0f cm)"), Dist, Limit);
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
			Msg = FString::Printf(TEXT("[%s] Slot bulundu: %s (%.0f cm)"), *GetName(), *BestSlot->GetName(), FMath::Sqrt(BestDistSq));
		}
		else if (SlotCount == 0)
		{
			Msg = FString::Printf(TEXT("[%s] Yakinda hic slot yok (%.0f cm icinde RepairPart tipinde actor: %d)"),
				*GetName(), SlotSearchRadius + ExtraRadius, CheckedActors.Num());
		}
		else
		{
			Msg = FString::Printf(TEXT("[%s] %d slot var, uygun yok. En yakin %s: %s"),
				*GetName(), SlotCount, NearestAny ? *NearestAny->GetName() : TEXT("?"), *NearestReason);
		}
		GEngine->AddOnScreenDebugMessage(-1, 4.f, BestSlot ? FColor::Green : FColor::Orange, Msg);
	}

	return BestSlot;
}

// ------------------------------------------------------------
// Slota oturma: AttachPoint slotun konum ve yönüne gelir.
// ------------------------------------------------------------
void ARepairPart::SnapToSlot(URepairSlotComponent* Slot)
{
	if (!Slot)
	{
		return;
	}

	PartMesh->SetSimulatePhysics(false);
	PartMesh->SetCollisionProfileName(RepairCollision::AttachedProfile());

	AttachToComponent(Slot, FAttachmentTransformRules::KeepWorldTransform);

	// Önce yönü slotun yönüne çevir...
	SetActorRotation(Slot->GetComponentRotation(), ETeleportType::TeleportPhysics);

	// ...sonra AttachPoint tam slotun üstüne gelecek şekilde kaydır.
	const FVector Offset = AttachPoint->GetComponentLocation() - GetActorLocation();
	SetActorLocation(Slot->GetComponentLocation() - Offset, false, nullptr, ETeleportType::TeleportPhysics);

	CurrentSlot = Slot;
}

void ARepairPart::MakeFree()
{
	PartMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	PartMesh->SetSimulatePhysics(true);
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
bool ARepairPart::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return GetLockReason().IsEmpty();
}

void ARepairPart::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!Hand)
	{
		return;
	}

	// Bir slottaysak önce oradan çık.
	if (CurrentSlot)
	{
		URepairSlotComponent* OldSlot = CurrentSlot;
		CurrentSlot = nullptr;
		OldSlot->DetachPart();
	}

	PartMesh->SetSimulatePhysics(false);
	PartMesh->SetCollisionProfileName(RepairCollision::HeldProfile());

	AttachToComponent(Hand, FAttachmentTransformRules::KeepWorldTransform);

	// FP debug elinde obje elin önüne gelir. VR elinde olduğu yerde kalır.
	if (Hand->bSnapHeldToHand)
	{
		SetActorRelativeLocation(FVector::ZeroVector);
	}

	HoldingHand = Hand;
}

void ARepairPart::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	HoldingHand = nullptr;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	if (URepairSlotComponent* BestSlot = FindBestSlot(Hand ? Hand->SnapAssist : 0.f))
	{
		if (BestSlot->AttachPart(this))
		{
			return;
		}
	}

	MakeFree();
}
