// SteamRepairVR - Çevirme kolu

#include "RepairCrank.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "RepairableBase.h"
#include "RepairHandComponent.h"
#include "RepairSlotComponent.h"

ARepairCrank::ARepairCrank()
{
	// Varsayılan görünüm: 3 x 30 x 3 cm çubuk (küp mesh, ARepairPart'tan geliyor).
	PartMesh->SetRelativeScale3D(FVector(0.03f, 0.3f, 0.03f));

	// Dönme merkezi çubuğun bir ucunda (küpün -Y yüzü = -50 birim).
	AttachPoint->SetRelativeLocation(FVector(0.f, -50.f, 0.f));
}

void ARepairCrank::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);
	SeatedRelativeTransform = GetRootComponent()->GetRelativeTransform();
	CrankAngle = 0.f;
}

void ARepairCrank::UpdateVisual()
{
	if (!IsMounted())
	{
		return;
	}
	// Slotun Z ekseni etrafında, slot merkezinden (AttachPoint) döndür.
	SetActorRelativeTransform(SeatedRelativeTransform * FTransform(FQuat(FVector::UpVector, FMath::DegreesToRadians(CrankAngle))));
}

bool ARepairCrank::CanGrab_Implementation(URepairHandComponent* Hand)
{
	// Takılıyken her zaman kavranabilir (yerinden çıkmaz).
	return IsMounted() ? !IsHeld() : Super::CanGrab_Implementation(Hand);
}

void ARepairCrank::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleGrab_Implementation(Hand);
		return;
	}

	// Takılı kol: yerinde kalır, el sadece kavrar.
	HoldingHand = Hand;
	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		StartVRMode();
		return; // VR'da ekrana yazı gerekmez
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, TEXT("[Kol] Kavrandi - tekerlekle cevir, birakmak icin tekrar tikla"));
	}
}

void ARepairCrank::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	if (!IsMounted())
	{
		Super::HandleRelease_Implementation(Hand);
		return;
	}
	StopVRMode();
	HoldingHand = nullptr;
}

void ARepairCrank::ApplyRotation_Implementation(float DeltaDegrees)
{
	TurnBy(DeltaDegrees);
}

void ARepairCrank::TurnBy(float DeltaDegrees)
{
	if (!IsMounted())
	{
		return;
	}

	CrankAngle = FMath::Fmod(CrankAngle + DeltaDegrees, 360.f);
	UpdateVisual();

	if (ARepairableBase* Base = FindOwningRepairable())
	{
		Base->HandleCrankInput(DeltaDegrees);
	}
}

// ------------------------------------------------------------
// VR: elin kol ekseni etrafındaki açısı
// ------------------------------------------------------------
void ARepairCrank::StartVRMode()
{
	bHasHandReference = GetHandReference(PrevHandReference);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(VRTimer, this, &ARepairCrank::VRUpdate, VRUpdateInterval, true);
	}
}

void ARepairCrank::StopVRMode()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bHasHandReference = false;
}

void ARepairCrank::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVRMode();
	Super::EndPlay(EndPlayReason);
}

bool ARepairCrank::GetHandReference(FVector& OutRef) const
{
	if (!HoldingHand || !CurrentSlot)
	{
		return false;
	}
	const FVector Pivot = CurrentSlot->GetComponentLocation();
	const FVector Axis = CurrentSlot->GetUpVector();
	OutRef = FVector::VectorPlaneProject(HoldingHand->GetComponentLocation() - Pivot, Axis);
	// El eksene çok yakınsa açı güvenilmez.
	if (OutRef.SizeSquared() < 4.f)
	{
		return false;
	}
	return OutRef.Normalize();
}

void ARepairCrank::VRUpdate()
{
	if (!HoldingHand || !CurrentSlot)
	{
		StopVRMode();
		return;
	}

	// El çok uzaklaştıysa kolu bırak.
	if (FVector::Dist(HoldingHand->GetComponentLocation(), CurrentSlot->GetComponentLocation()) > VRReleaseDistance)
	{
		HoldingHand->Release(); // HandleRelease -> StopVRMode
		return;
	}

	FVector CurrentRef;
	if (!GetHandReference(CurrentRef))
	{
		return;
	}
	if (!bHasHandReference)
	{
		PrevHandReference = CurrentRef;
		bHasHandReference = true;
		return;
	}

	const FVector Axis = CurrentSlot->GetUpVector();
	const float SignedRad = FMath::Atan2(
		FVector::DotProduct(FVector::CrossProduct(PrevHandReference, CurrentRef), Axis),
		FVector::DotProduct(PrevHandReference, CurrentRef));
	PrevHandReference = CurrentRef;

	const float Degrees = FMath::RadiansToDegrees(SignedRad);
	if (FMath::Abs(Degrees) > 0.1f)
	{
		TurnBy(Degrees);
	}
}
