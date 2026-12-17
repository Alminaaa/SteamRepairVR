// SteamRepairVR - Jester duck.

#include "RepairJesterDuck.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "RepairAudio.h"

ARepairJesterDuck::ARepairJesterDuck()
{
	WhistleShort = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WhistleShort"));
	WhistleShort->SetupAttachment(Body);
	WhistleShort->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WhistleShort->SetCastShadow(false);

	WhistleLong = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WhistleLong"));
	WhistleLong->SetupAttachment(Body);
	WhistleLong->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WhistleLong->SetCastShadow(false);
	WhistleLong->SetVisibility(false);

	ConfettiEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ConfettiEffect"));
	ConfettiEffect->SetupAttachment(Root);
	ConfettiEffect->SetAutoActivate(false);
}

void ARepairJesterDuck::BeginPlay()
{
	Super::BeginPlay();
	ShowLongWhistle(false);
}

void ARepairJesterDuck::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TootTimer);
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairJesterDuck::ShowLongWhistle(bool bLong)
{
	if (WhistleShort)
	{
		WhistleShort->SetVisibility(!bLong);
	}
	if (WhistleLong)
	{
		WhistleLong->SetVisibility(bLong);
	}
}

// Clicks 1 and 2: toot, long whistle while the sound plays.
void ARepairJesterDuck::StartBoing()
{
	Super::StartBoing();
	ShowLongWhistle(true);
	float TootTime = WhistleTimeWithoutSound;
	if (BoingSound)
	{
		const float Length = BoingSound->GetDuration();
		if (Length > 0.f && Length < 600.f)
		{
			TootTime = Length;
		}
	}
	GetWorldTimerManager().SetTimer(TootTimer, this, &ARepairJesterDuck::EndToot, TootTime, false);
}

void ARepairJesterDuck::EndToot()
{
	if (!bSpinning && !bPopped)
	{
		ShowLongWhistle(false);
	}
}

// Click 3: blow (spin + grow) until SpinSound ends, then pop.
void ARepairJesterDuck::StartSpin()
{
	GetWorldTimerManager().ClearTimer(TootTimer);
	ShowLongWhistle(true);
	Super::StartSpin();
}

void ARepairJesterDuck::ExtraAnimStep(float Now, float DeltaTime)
{
	if (bSpinning && CurrentSpinTime > 0.f)
	{
		const float T = FMath::Clamp((Now - SpinStartTime) / CurrentSpinTime, 0.f, 1.f);
		// Grows faster at the end (like a balloon about to burst).
		Body->SetRelativeScale3D(BodyBaseScale * FMath::Lerp(1.f, PopScale, T * T));
	}
}

void ARepairJesterDuck::StopSpin()
{
	if (!bSpinning)
	{
		return;
	}
	Super::StopSpin(); // stops the blow sound and the spin effect

	// No turning back to the front: it pops right here.
	bSettling = false;
	SpinAngle = 0.f;
	Pop();
}

void ARepairJesterDuck::Pop()
{
	bPopped = true;
	const FVector Where = Body->GetComponentLocation();

	Body->SetVisibility(false, true);
	SetActorEnableCollision(false);

	RepairAudio::PlayRandomAt(this, PopSounds, Where);
	if (ConfettiSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ConfettiSound, Where);
	}
	if (ConfettiEffect && ConfettiEffect->GetAsset())
	{
		ConfettiEffect->SetWorldLocation(Where);
		ConfettiEffect->Activate(true);
	}

	// Back to normal (invisible until the respawn).
	Body->SetRelativeScale3D(BodyBaseScale);
	Body->SetRelativeRotation(BodyBaseRotation);
	ShowLongWhistle(false);

	GetWorldTimerManager().SetTimer(RespawnTimer, this, &ARepairJesterDuck::Respawn, RespawnDelay, false);
	ReceivePopped();
}

void ARepairJesterDuck::Respawn()
{
	bPopped = false;
	Body->SetVisibility(true, true);
	ShowLongWhistle(false); // visibility of the whistles again after the body came back
	SetActorEnableCollision(true);
	ReceiveRespawned();
}
