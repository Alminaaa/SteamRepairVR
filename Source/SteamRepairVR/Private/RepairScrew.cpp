// SteamRepairVR - Vida

#include "RepairScrew.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairScrewBucket.h"
#include "RepairSlotComponent.h"

ARepairScrew::ARepairScrew()
{
	bIsFastener = true;

	// Varsayılan görünüm: 2 cm çapında, 4 cm boyunda silindir.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CylinderMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.02f, 0.02f, 0.04f));

	// Kova algılayabilsin diye overlap event açık.
	PartMesh->SetGenerateOverlapEvents(true);

	// Takılma noktası = vida başı (silindirin üst yüzü). Mesh ölçekli olduğu için 50 birim = 2 cm.
	AttachPoint->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
}

bool ARepairScrew::IsInHole() const
{
	return CurrentSlot && !CurrentSlot->bIsToolTip;
}

bool ARepairScrew::IsOnTool() const
{
	return CurrentSlot && CurrentSlot->bIsToolTip;
}

FString ARepairScrew::GetLockReason() const
{
	if (IsInHole())
	{
		return TEXT("vida - tornavida ile sok");
	}
	return Super::GetLockReason();
}

bool ARepairScrew::CanUseSlot(const URepairSlotComponent* Slot) const
{
	// Elle bırakılan vida sadece tornavida ucuna oturur.
	return Slot && Slot->bIsToolTip;
}

void ARepairScrew::SnapToSlot(URepairSlotComponent* Slot)
{
	Super::SnapToSlot(Slot);

	SeatedRelativeTransform = GetRootComponent()->GetRelativeTransform();
	TurnDegrees = 0.f;
	UpdateVisual();
}

void ARepairScrew::InitializeAsPreinstalled()
{
	SetTurnDegrees(GetMaxDegrees(), /*bSilent*/ true);
}

void ARepairScrew::SetTurnDegrees(float NewDegrees, bool bSilent)
{
	const bool bWasTight = IsTight();
	const int32 OldTurns = GetCompletedTurns();

	TurnDegrees = FMath::Clamp(NewDegrees, 0.f, GetMaxDegrees());
	UpdateVisual();

	if (!bSilent && GEngine && GetCompletedTurns() != OldTurns)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White,
			FString::Printf(TEXT("[%s] %d / %d tur"), *GetName(), GetCompletedTurns(), RequiredTurns));
	}

	// Sıkılık değiştiyse ana obje tamir durumunu yeniden hesaplasın.
	if (bWasTight != IsTight())
	{
		NotifyAssemblyChanged();
	}
}

void ARepairScrew::UpdateVisual()
{
	if (!IsInHole())
	{
		return;
	}

	const float MaxDegrees = GetMaxDegrees();
	const float Progress = MaxDegrees > 0.f ? TurnDegrees / MaxDegrees : 1.f;

	// Slot ekseni etrafında döndür, gevşedikçe dışarı çıkar.
	FTransform Visual = SeatedRelativeTransform * FTransform(FQuat(FVector::UpVector, FMath::DegreesToRadians(-TurnDegrees)));
	Visual.AddToTranslation(FVector(0.f, 0.f, LooseRaiseDistance * (1.f - Progress)));
	SetActorRelativeTransform(Visual);
}

void ARepairScrew::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	Super::HandleRelease_Implementation(Hand);

	// Tornavida ucuna oturmadıysa ve kovanın içinde bırakıldıysa kovaya koy.
	if (!CurrentSlot)
	{
		TArray<AActor*> Buckets;
		PartMesh->GetOverlappingActors(Buckets, ARepairScrewBucket::StaticClass());
		if (Buckets.Num() > 0)
		{
			CastChecked<ARepairScrewBucket>(Buckets[0])->StoreScrew(this);
		}
	}
}
