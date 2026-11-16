// SteamRepairVR - Tornavida

#include "RepairScrewdriver.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairScrewBucket.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairScrew.h"
#include "RepairSlotComponent.h"

ARepairScrewdriver::ARepairScrewdriver()
{
	// Varsayılan görünüm: 3 cm çapında, 25 cm boyunda silindir. Eksen = +Z, uç üstte.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CylinderMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.03f, 0.03f, 0.25f));

	// Kova algılayabilsin diye overlap event açık.
	PartMesh->SetGenerateOverlapEvents(true);

	// Uç slotu: silindirin üst ucunda. Z ekseni sapa doğru bakıyor
	// (vidanın başı uca, gövdesi dışarı doğru).
	TipSlot = CreateDefaultSubobject<URepairSlotComponent>(TEXT("TipSlot"));
	TipSlot->SetupAttachment(PartMesh);
	TipSlot->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	TipSlot->SetRelativeRotation(FRotator(180.f, 0.f, 0.f));
	TipSlot->InitSphereRadius(6.f);
	TipSlot->bIsToolTip = true;
	TipSlot->bIsRequired = false;
	TipSlot->bDebugMessages = false;

	// Alet hiçbir slota takılmaz; bırakınca "slot yok" mesajı gereksiz.
	bDebugSlotSearch = false;
}

ARepairScrew* ARepairScrewdriver::GetTipScrew() const
{
	return TipSlot ? Cast<ARepairScrew>(TipSlot->CurrentPart) : nullptr;
}

void ARepairScrewdriver::Message(const FString& Text, const FColor& Color) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.5f, Color, FString::Printf(TEXT("[Tornavida] %s"), *Text));
	}
}

// ------------------------------------------------------------
// Hedef seçimi
// ------------------------------------------------------------
bool ARepairScrewdriver::IsValidTarget(const URepairSlotComponent* Slot) const
{
	if (!Slot || Slot->bIsToolTip)
	{
		return false;
	}

	ARepairScrew* TipScrew = GetTipScrew();
	if (!TipScrew)
	{
		// Uç boş: içinde vida olan delik (sökme / sıkma).
		return Cast<ARepairScrew>(Slot->CurrentPart) != nullptr;
	}

	// Uçta vida var: o vidayı kabul eden boş delik (takma).
	return Slot->CanAccept(TipScrew);
}

bool ARepairScrewdriver::TryEngageFromAim()
{
	UWorld* World = GetWorld();
	if (!World || !HoldingHand)
	{
		return false;
	}

	FVector Start, Direction;
	HoldingHand->GetAimRay(Start, Direction);
	const FVector End = Start + Direction * HoldingHand->TraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScrewdriverAim), false, this);
	Params.AddIgnoredActor(HoldingHand->GetOwner());
	if (ARepairScrew* TipScrew = GetTipScrew())
	{
		Params.AddIgnoredActor(TipScrew);
	}

	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Interact, Params))
	{
		Message(TEXT("Hedef yok - bir vidaya ya da delige bak"), FColor::Orange);
		return false;
	}

	if (ARepairScrew* HitScrew = Cast<ARepairScrew>(Hit.GetActor()))
	{
		// Serbest bir vidaya (masada / kovada) baktıysak ve uç boşsa: uca al (mıknatıs).
		if (!GetTipScrew() && !HitScrew->CurrentSlot && !HitScrew->IsHeld())
		{
			if (TipSlot->AttachPart(HitScrew))
			{
				Message(TEXT("Vida uca alindi"), FColor::Green);
				return true;
			}
		}

		// Delikteki bir vidaya baktıysak onun deliğine kenetlen.
		if (IsValidTarget(HitScrew->CurrentSlot))
		{
			return TryEngageSlot(HitScrew->CurrentSlot);
		}
	}

	// Değilse bakılan noktanın etrafındaki en yakın uygun delik.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(ScrewdriverSearch), false, this);
	World->OverlapMultiByObjectType(Overlaps, Hit.ImpactPoint, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(EngageSearchRadius), OverlapParams);

	URepairSlotComponent* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	TSet<const AActor*> Checked;
	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || Checked.Contains(Other))
		{
			continue;
		}
		Checked.Add(Other);

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!IsValidTarget(Slot))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Hit.ImpactPoint, Slot->GetComponentLocation());
			if (DistSq <= FMath::Square(EngageSearchRadius) && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Slot;
			}
		}
	}

	if (!Best)
	{
		Message(GetTipScrew()
			? TEXT("Yakinda bos vida deligi yok")
			: TEXT("Yakinda vida yok (uc bos, sadece vida sokulebilir)"), FColor::Orange);
		return false;
	}
	return TryEngageSlot(Best);
}

bool ARepairScrewdriver::TryEngageSlot(URepairSlotComponent* Slot)
{
	if (!IsValidTarget(Slot))
	{
		return false;
	}

	EngagedSlot = Slot;
	LockedDirection = 0;
	DirectionAccumulator = 0.f;
	PendingInsertDegrees = 0.f;
	bHasTwistReference = GetTwistReference(PrevTwistReference);

	AlignToEngagedSlot();

	if (bVRMode)
	{
		Message(GetTipScrew() ? TEXT("Delige kenetlendi - saat yonunde cevir") : TEXT("Vidaya kenetlendi - saat yonunun tersine cevir: sok"), FColor::Cyan);
	}
	else
	{
		Message(GetTipScrew()
			? TEXT("Delige kenetlendi - YUKARI cevir: tak")
			: TEXT("Vidaya kenetlendi - ASAGI cevir: sok, YUKARI: sik"), FColor::Cyan);
	}
	return true;
}

void ARepairScrewdriver::Disengage()
{
	if (!EngagedSlot)
	{
		return;
	}
	CooldownSlot = EngagedSlot.Get();
	EngagedSlot = nullptr;
	LockedDirection = 0;
	DirectionAccumulator = 0.f;
	PendingInsertDegrees = 0.f;

	ReturnToHand();
}

// ------------------------------------------------------------
// Konumlandırma
// ------------------------------------------------------------
void ARepairScrewdriver::AlignToEngagedSlot()
{
	// VR'da tornavida elde kalır, hizalama/sabitleme yok.
	if (bVRMode || !bSnapToTargetWhenEngaged || !EngagedSlot)
	{
		return;
	}

	const FVector SlotUp = EngagedSlot->GetUpVector();

	// Ucun duracağı nokta: delikteki vidanın başı ya da (uçta vida varsa) vidanın boyu kadar yukarısı.
	FVector TipTarget = EngagedSlot->GetComponentLocation();
	if (const ARepairScrew* HoleScrew = Cast<ARepairScrew>(EngagedSlot->CurrentPart))
	{
		TipTarget = HoleScrew->AttachPoint->GetComponentLocation();
	}
	else if (const ARepairScrew* TipScrew = GetTipScrew())
	{
		TipTarget += SlotUp * TipScrew->ScrewLength;
	}

	// Tornavidanın ekseni (+Z) deliğin içine baksın.
	SetActorRotation(FRotationMatrix::MakeFromZ(-SlotUp).Rotator(), ETeleportType::TeleportPhysics);
	const FVector TipOffset = TipSlot->GetComponentLocation() - GetActorLocation();
	SetActorLocation(TipTarget - TipOffset, false, nullptr, ETeleportType::TeleportPhysics);

	// Elden ayrılıp vidaya sabitlen (FP'de kamera dönünce kaymasın).
	AttachToComponent(EngagedSlot, FAttachmentTransformRules::KeepWorldTransform);
}

void ARepairScrewdriver::ReturnToHand()
{
	if (!HoldingHand || bVRMode)
	{
		return;
	}

	AttachToComponent(HoldingHand, FAttachmentTransformRules::KeepWorldTransform);
	if (HoldingHand->bSnapHeldToHand)
	{
		SetActorRelativeLocation(FVector::ZeroVector);
		SetActorRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // uç ileri baksın
	}
}

// ------------------------------------------------------------
// Döndürme
// ------------------------------------------------------------
void ARepairScrewdriver::ApplyTurn(float DeltaDegrees)
{
	if (!EngagedSlot)
	{
		Message(TEXT("Once E ile bir vidaya kenetlen"), FColor::Orange);
		return;
	}
	if (FMath::IsNearlyZero(DeltaDegrees))
	{
		return;
	}

	// Cırcır: ilk belirgin dönüş yönü kilitlenir, ters yön yok sayılır.
	if (LockedDirection == 0)
	{
		DirectionAccumulator += DeltaDegrees;
		if (FMath::Abs(DirectionAccumulator) < DirectionLockDegrees)
		{
			return;
		}
		LockedDirection = DirectionAccumulator > 0.f ? 1 : -1;
		DeltaDegrees = DirectionAccumulator;
	}
	if (FMath::Sign(DeltaDegrees) != LockedDirection)
	{
		return;
	}

	ARepairScrew* HoleScrew = Cast<ARepairScrew>(EngagedSlot->CurrentPart);

	// --- Delikte vida var: sık ya da sök ---
	if (HoleScrew)
	{
		const bool bWasTight = HoleScrew->IsTight();
		HoleScrew->SetTurnDegrees(HoleScrew->TurnDegrees + DeltaDegrees);

		if (HoleScrew->TurnDegrees <= 0.f && LockedDirection < 0)
		{
			// Tamamen söküldü: vida uca geçer.
			EngagedSlot->DetachPart();
			if (TipSlot->AttachPart(HoleScrew))
			{
				Message(TEXT("Vida cikti - uca yapisti"), FColor::Green);
			}
			else
			{
				EngagedSlot->ForceAttachPart(HoleScrew); // olmaması gereken durum: geri koy
			}
			Disengage();
			return;
		}

		if (!bWasTight && HoleScrew->IsTight())
		{
			Message(TEXT("Vida tam sikildi"), FColor::Green);
		}

		AlignToEngagedSlot(); // vida yükselip alçaldıkça uç onu takip etsin
		return;
	}

	// --- Uçta vida var, delik boş: takma ---
	ARepairScrew* TipScrew = GetTipScrew();
	if (TipScrew && LockedDirection > 0)
	{
		PendingInsertDegrees += DeltaDegrees;
		if (PendingInsertDegrees >= 360.f)
		{
			TipSlot->DetachPart();
			if (EngagedSlot->AttachPart(TipScrew))
			{
				TipScrew->SetTurnDegrees(PendingInsertDegrees);
				PendingInsertDegrees = 0.f;
				Message(TEXT("Vida delige girdi - sikmaya devam"), FColor::Green);
				AlignToEngagedSlot();
			}
			else
			{
				TipSlot->ForceAttachPart(TipScrew); // delik kilitlendiyse geri al
				Disengage();
			}
		}
		return;
	}

	// Ne vida ne delik kaldı.
	Disengage();
}

ARepairScrew* ARepairScrewdriver::ReleaseTipScrew()
{
	ARepairScrew* Screw = GetTipScrew();
	if (Screw)
	{
		TipSlot->DetachPart();
	}
	return Screw;
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
void ARepairScrewdriver::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	Disengage();
	StopVRMode();
	Super::HandleGrab_Implementation(Hand);

	if (Hand && Hand->bSnapHeldToHand)
	{
		SetActorRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // FP: uç ileri baksın
	}

	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		StartVRMode();
	}
}

void ARepairScrewdriver::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	Disengage();
	StopVRMode();
	Super::HandleRelease_Implementation(Hand);
}

void ARepairScrewdriver::ApplyRotation_Implementation(float DeltaDegrees)
{
	ApplyTurn(DeltaDegrees);
}

void ARepairScrewdriver::HandleUse_Implementation(bool bPressed)
{
	if (!bPressed)
	{
		return;
	}

	if (IsEngaged())
	{
		Disengage();
		Message(TEXT("Ayrildi"));
	}
	else
	{
		TryEngageFromAim();
	}
}

// ------------------------------------------------------------
// VR modu: sadece VR elindeyken çalışan timer
// ------------------------------------------------------------
void ARepairScrewdriver::StartVRMode()
{
	bVRMode = true;
	CooldownSlot = nullptr;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(VRTimer, this, &ARepairScrewdriver::VRUpdate, VRUpdateInterval, true);
	}
}

void ARepairScrewdriver::StopVRMode()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bVRMode = false;
	bHasTwistReference = false;
}

void ARepairScrewdriver::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVRMode();
	Super::EndPlay(EndPlayReason);
}

FVector ARepairScrewdriver::GetToolAxis() const
{
	return PartMesh->GetUpVector(); // tornavida ekseni = mesh +Z, uç bu yönde
}

FVector ARepairScrewdriver::GetTipTargetPoint(const URepairSlotComponent* Slot) const
{
	if (const ARepairScrew* HoleScrew = Cast<ARepairScrew>(Slot->CurrentPart))
	{
		return HoleScrew->AttachPoint->GetComponentLocation();
	}
	FVector Point = Slot->GetComponentLocation();
	if (const ARepairScrew* TipScrew = GetTipScrew())
	{
		Point += Slot->GetUpVector() * TipScrew->ScrewLength;
	}
	return Point;
}

bool ARepairScrewdriver::GetTwistReference(FVector& OutRef) const
{
	if (!EngagedSlot)
	{
		return false;
	}
	// Tornavidanın yan ekseni, delik eksenine dik düzleme izdüşürülmüş hali.
	const FVector Axis = EngagedSlot->GetUpVector();
	const FVector Side = PartMesh->GetForwardVector();
	OutRef = FVector::VectorPlaneProject(Side, Axis);
	if (OutRef.SizeSquared() < KINDA_SMALL_NUMBER)
	{
		OutRef = FVector::VectorPlaneProject(PartMesh->GetRightVector(), Axis);
	}
	return OutRef.Normalize();
}

bool ARepairScrewdriver::TryVRMagnet()
{
	UWorld* World = GetWorld();
	if (!World || GetTipScrew())
	{
		return false;
	}

	// Kovanın içindeyken yakalama (az önce bırakılan vidayı geri almasın).
	TArray<AActor*> Buckets;
	PartMesh->GetOverlappingActors(Buckets, ARepairScrewBucket::StaticClass());
	if (Buckets.Num() > 0)
	{
		return false;
	}

	const FVector Tip = TipSlot->GetComponentLocation();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScrewdriverMagnet), false, this);
	World->OverlapMultiByObjectType(Overlaps, Tip, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(VRMagnetDistance + 3.f), Params);

	for (const FOverlapResult& Result : Overlaps)
	{
		ARepairScrew* Screw = Cast<ARepairScrew>(Result.GetActor());
		if (Screw && !Screw->CurrentSlot && !Screw->IsHeld()
			&& FVector::Dist(Tip, Screw->AttachPoint->GetComponentLocation()) <= VRMagnetDistance)
		{
			if (TipSlot->AttachPart(Screw))
			{
				Message(TEXT("Vida uca alindi"), FColor::Green);
				return true;
			}
		}
	}
	return false;
}

void ARepairScrewdriver::VRUpdate()
{
	UWorld* World = GetWorld();
	if (!World || !HoldingHand)
	{
		StopVRMode();
		return;
	}

	const FVector Tip = TipSlot->GetComponentLocation();
	const FVector ToolAxis = GetToolAxis();

	// Soğuma: az önce ayrıldığımız delikten yeterince uzaklaştık mı?
	if (URepairSlotComponent* Cooling = CooldownSlot.Get())
	{
		if (FVector::Dist(Tip, Cooling->GetComponentLocation()) > VRDisengageDistance + 2.f)
		{
			CooldownSlot = nullptr;
		}
	}

	// --- Kenetli: ayrılma kontrolü + bilek dönüşü ---
	if (EngagedSlot)
	{
		const float Dist = FVector::Dist(Tip, GetTipTargetPoint(EngagedSlot));
		const float Align = FVector::DotProduct(ToolAxis, -EngagedSlot->GetUpVector());
		if (Dist > VRDisengageDistance || Align < VRDisengageAlignment)
		{
			Disengage();
			return;
		}

		FVector CurrentRef;
		if (GetTwistReference(CurrentRef))
		{
			if (bHasTwistReference)
			{
				const FVector SlotAxis = EngagedSlot->GetUpVector();
				const float SignedRad = FMath::Atan2(
					FVector::DotProduct(FVector::CrossProduct(PrevTwistReference, CurrentRef), SlotAxis),
					FVector::DotProduct(PrevTwistReference, CurrentRef));
				// Yukarıdan bakınca saat yönü = sıkma (eksen etrafında negatif dönüş).
				const float TightenDegrees = -FMath::RadiansToDegrees(SignedRad);
				PrevTwistReference = CurrentRef;
				if (FMath::Abs(TightenDegrees) > 0.05f)
				{
					ApplyTurn(TightenDegrees);
				}
			}
			else
			{
				PrevTwistReference = CurrentRef;
				bHasTwistReference = true;
			}
		}
		return;
	}

	// --- Kenetli değil: önce mıknatıs, sonra yakındaki hedef ---
	if (TryVRMagnet())
	{
		return;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScrewdriverVRSearch), false, this);
	World->OverlapMultiByObjectType(Overlaps, Tip, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(EngageSearchRadius), Params);

	URepairSlotComponent* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	TSet<const AActor*> Checked;
	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || Checked.Contains(Other))
		{
			continue;
		}
		Checked.Add(Other);

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!IsValidTarget(Slot) || Slot == CooldownSlot.Get())
			{
				continue;
			}
			const float Dist = FVector::Dist(Tip, GetTipTargetPoint(Slot));
			const float Align = FVector::DotProduct(ToolAxis, -Slot->GetUpVector());
			if (Dist <= VREngageDistance && Align >= VREngageAlignment && Dist < BestDist)
			{
				BestDist = Dist;
				Best = Slot;
			}
		}
	}

	if (Best)
	{
		TryEngageSlot(Best);
	}
}
