// SteamRepairVR - Desk duck.

#include "RepairDuck.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"

namespace
{
	constexpr float SettleDuration = 0.25f;
}

ARepairDuck::ARepairDuck()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);

	// Placeholder: a 15 cm sphere sitting on the Body origin. Replace with the duck model.
	DuckMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DuckMesh"));
	DuckMesh->SetupAttachment(Body);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		DuckMesh->SetStaticMesh(SphereFinder.Object);
	}
	DuckMesh->SetRelativeLocation(FVector(0.f, 0.f, 7.5f));
	DuckMesh->SetRelativeScale3D(FVector(0.15f));
	DuckMesh->SetMobility(EComponentMobility::Movable);
	// RepairPart object type so VR hands and the FP trace find it. No physics: it stays on the desk.
	DuckMesh->SetCollisionProfileName(RepairCollision::FreeProfile());
	DuckMesh->SetSimulatePhysics(false);
	DuckMesh->SetGenerateOverlapEvents(false);

	SpinEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SpinEffect"));
	SpinEffect->SetupAttachment(Root);
	SpinEffect->SetAutoActivate(false);
}

void ARepairDuck::BeginPlay()
{
	Super::BeginPlay();
	BodyBaseScale = Body->GetRelativeScale3D();
	BodyBaseRotation = Body->GetRelativeRotation().Quaternion();
}

void ARepairDuck::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AnimTimer);
		World->GetTimerManager().ClearTimer(SpinEndTimer);
	}
	if (IsValid(SpinAudio))
	{
		SpinAudio->OnAudioFinished.RemoveDynamic(this, &ARepairDuck::HandleSpinSoundFinished);
	}
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------
// Interaction
// ------------------------------------------------------------
void ARepairDuck::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	// The duck is never held: let go on the next frame (the hand is still inside its grab call).
	if (Hand)
	{
		if (UWorld* World = GetWorld())
		{
			TWeakObjectPtr<URepairHandComponent> WeakHand(Hand);
			TWeakObjectPtr<ARepairDuck> WeakThis(this);
			World->GetTimerManager().SetTimerForNextTick([WeakHand, WeakThis]()
			{
				if (WeakHand.IsValid() && WeakThis.IsValid() && WeakHand->HeldActor == WeakThis.Get())
				{
					WeakHand->Release();
				}
			});
		}
	}

	if (bSpinning)
	{
		return;
	}

	++ClickCount;
	if (ClickCount >= ClicksForSpin)
	{
		ClickCount = 0;
		StartSpin();
	}
	else
	{
		StartBoing();
	}
}

// ------------------------------------------------------------
// Boing
// ------------------------------------------------------------
void ARepairDuck::StartBoing()
{
	if (BoingSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BoingSound, GetActorLocation());
	}
	bBoinging = true;
	BoingStartTime = GetWorld()->GetTimeSeconds();
	EnsureAnimTimer();
	ReceiveBoing();
}

// ------------------------------------------------------------
// Spin
// ------------------------------------------------------------
void ARepairDuck::StartSpin()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	bSpinning = true;
	bSettling = false;

	// A boing still running is finished cleanly.
	bBoinging = false;
	Body->SetRelativeScale3D(BodyBaseScale);

	float SpinTime = SpinTimeWithoutSound;
	if (SpinSound)
	{
		SpinAudio = UGameplayStatics::SpawnSoundAttached(SpinSound, Root);
		if (SpinAudio)
		{
			SpinAudio->OnAudioFinished.AddDynamic(this, &ARepairDuck::HandleSpinSoundFinished);
		}
		const float SoundLength = SpinSound->GetDuration();
		// Looping sounds report a huge length: fall back to the fixed time.
		if (SoundLength > 0.f && SoundLength < 600.f)
		{
			SpinTime = SoundLength;
		}
	}

	CurrentSpinTime = SpinTime;
	SpinStartTime = World->GetTimeSeconds();

	// Safety stop (the sound end normally stops it first).
	World->GetTimerManager().SetTimer(SpinEndTimer, this, &ARepairDuck::StopSpin, SpinTime + (SpinAudio ? 0.25f : 0.f), false);

	if (SpinEffect && SpinEffect->GetAsset())
	{
		SpinEffect->Activate(true);
	}

	EnsureAnimTimer();
	ReceiveSpinStarted();
	OnSpecialInteraction.Broadcast(this);
}

void ARepairDuck::HandleSpinSoundFinished()
{
	StopSpin();
}

void ARepairDuck::StopSpin()
{
	if (!bSpinning)
	{
		return;
	}
	bSpinning = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpinEndTimer);
		if (IsValid(SpinAudio))
		{
			SpinAudio->OnAudioFinished.RemoveDynamic(this, &ARepairDuck::HandleSpinSoundFinished);
			SpinAudio->Stop();
			SpinAudio = nullptr;
		}
		if (SpinEffect)
		{
			SpinEffect->Deactivate();
		}

		// Turn back to the front the short way.
		SpinAngle = FMath::UnwindDegrees(SpinAngle);
		if (bFaceFrontAfterSpin && !FMath::IsNearlyZero(SpinAngle, 0.5f))
		{
			bSettling = true;
			SettleStartTime = World->GetTimeSeconds();
			SettleStartAngle = SpinAngle;
			EnsureAnimTimer();
		}
	}

	ReceiveSpinFinished();
}

// ------------------------------------------------------------
// Animation timer (runs only while something animates)
// ------------------------------------------------------------
void ARepairDuck::EnsureAnimTimer()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(AnimTimer))
	{
		return;
	}
	LastStepTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(AnimTimer, this, &ARepairDuck::AnimStep, AnimInterval, true);
}

void ARepairDuck::AnimStep()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const float DeltaTime = FMath::Min(Now - LastStepTime, 0.1f);
	LastStepTime = Now;

	// Boing: squash and stretch that fades out (volume stays roughly the same).
	if (bBoinging)
	{
		const float T = (Now - BoingStartTime) / BoingDuration;
		if (T >= 1.f)
		{
			bBoinging = false;
			Body->SetRelativeScale3D(BodyBaseScale);
		}
		else
		{
			const float S = FMath::Sin(T * PI * 2.f * BoingWobbles) * (1.f - T) * BoingStrength;
			Body->SetRelativeScale3D(BodyBaseScale * FVector(1.f - S * 0.5f, 1.f - S * 0.5f, 1.f + S));
		}
	}

	// Spin around the Body's up axis.
	if (bSpinning)
	{
		SpinAngle += SpinDegreesPerSecond * DeltaTime;
		Body->SetRelativeRotation(BodyBaseRotation * FQuat(FVector::UpVector, FMath::DegreesToRadians(SpinAngle)));
	}
	else if (bSettling)
	{
		const float T = FMath::Clamp((Now - SettleStartTime) / SettleDuration, 0.f, 1.f);
		SpinAngle = FMath::InterpEaseOut(SettleStartAngle, 0.f, T, 2.f);
		Body->SetRelativeRotation(BodyBaseRotation * FQuat(FVector::UpVector, FMath::DegreesToRadians(SpinAngle)));
		if (T >= 1.f)
		{
			bSettling = false;
			SpinAngle = 0.f;
		}
	}

	ExtraAnimStep(Now, DeltaTime);

	if (!bBoinging && !bSpinning && !bSettling && !IsExtraAnimating())
	{
		World->GetTimerManager().ClearTimer(AnimTimer);
	}
}
