// SteamRepairVR - Kolla çalışan lamba

#include "RepairLamp.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"

ARepairLamp::ARepairLamp()
{
	// Quest için ucuz ışık: gölgesiz, küçük yarıçap, başta kapalı.
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(PartMesh);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Light->SetCastShadows(false);
	Light->SetAttenuationRadius(300.f);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(20.f);
	Light->SetLightColor(FLinearColor(1.f, 0.75f, 0.45f)); // sıcak, eski ampul rengi
	Light->SetVisibility(false);
}

void ARepairLamp::HandleCrankInput(float DeltaDegrees)
{
	Super::HandleCrankInput(DeltaDegrees);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!bIsRepaired)
	{
		// Kol döner ama ışık yok. Mesajı arada bir yaz.
		const double Now = World->GetTimeSeconds();
		if (GEngine && Now - LastBrokenMessageTime > 2.0)
		{
			LastBrokenMessageTime = Now;
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, TEXT("[Lamba] Kol donuyor ama lamba bozuk - isik yok"));
		}
		return;
	}

	SetLightOn(true);

	// Her kol girdisi sönme zamanlayıcısını baştan başlatır.
	World->GetTimerManager().SetTimer(LightOffTimer, this, &ARepairLamp::TurnLightOff, LightHoldTime, false);
}

void ARepairLamp::HandleRepairStateChanged(bool bRepaired)
{
	Super::HandleRepairStateChanged(bRepaired);
	if (!bRepaired)
	{
		SetLightOn(false);
	}
}

void ARepairLamp::SetLightOn(bool bOn)
{
	if (bLightOn == bOn)
	{
		return;
	}
	bLightOn = bOn;
	Light->SetVisibility(bOn);
	ReceiveLightStateChanged(bOn);

	if (!bOn)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(LightOffTimer);
		}
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 1.5f, bOn ? FColor::Yellow : FColor::Silver,
			bOn ? TEXT("[Lamba] Isik ACIK") : TEXT("[Lamba] Isik kapandi"));
	}
}

void ARepairLamp::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LightOffTimer);
	}
	Super::EndPlay(EndPlayReason);
}
