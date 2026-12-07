// SteamRepairVR - A repairable object that does something when it runs.

#include "RepairMachine.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "RepairAudio.h"

ARepairMachine::ARepairMachine()
{
	// Cheap light for Quest: no shadows, small radius, off by default.
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(PartMesh);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Light->SetCastShadows(false);
	Light->SetAttenuationRadius(300.f);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(20.f);
	Light->SetLightColor(FLinearColor(1.f, 0.75f, 0.45f)); // warm, old bulb colour
	Light->SetVisibility(false);
}

void ARepairMachine::BeginPlay()
{
	Super::BeginPlay();

	// Effects start switched off.
	for (const FName& Name : ActivateWhileRunning)
	{
		if (UActorComponent* Comp = FindAnyComponent(Name))
		{
			Comp->Deactivate();
		}
	}
}

void ARepairMachine::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RunHoldTimer);
		World->GetTimerManager().ClearTimer(TimedRunTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void ARepairMachine::NotifyAssemblyChanged()
{
	ComponentCache.Reset(); // parts changed: component lookups must be redone
	Super::NotifyAssemblyChanged();
}

// ------------------------------------------------------------
// Inputs
// ------------------------------------------------------------
void ARepairMachine::HandleCrankInput(float DeltaDegrees)
{
	Super::HandleCrankInput(DeltaDegrees);

	if (!bIsRepaired)
	{
		ReportBroken();
		return;
	}

	ApplyRotators(DeltaDegrees, 0.f);
	SetRunning(true);

	// Every crank input restarts the stop timer.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RunHoldTimer, this, &ARepairMachine::StopRunning, RunHoldTime, false);
	}
}

void ARepairMachine::HandleActivate()
{
	Super::HandleActivate();

	if (!bIsRepaired)
	{
		ReportBroken();
		return;
	}

	TimedRunRemaining = ActivationRunTime;
	SetRunning(true);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TimedRunTimer, this, &ARepairMachine::TimedRunStep, TimedRunInterval, true);
	}
}

void ARepairMachine::TimedRunStep()
{
	ApplyRotators(0.f, TimedRunInterval);
	TimedRunRemaining -= TimedRunInterval;
	if (TimedRunRemaining <= 0.f)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(TimedRunTimer);
		}
		SetRunning(false);
	}
}

void ARepairMachine::ReportBroken()
{
	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastBrokenReportTime < 2.0)
	{
		return;
	}
	LastBrokenReportTime = Now;

	RepairAudio::PlayRandomAt(this, BrokenSounds, GetActorLocation());
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red,
			FString::Printf(TEXT("[%s] does not work - it is broken"), *GetName()));
	}
}

void ARepairMachine::HandleRepairStateChanged(bool bRepaired)
{
	Super::HandleRepairStateChanged(bRepaired);
	if (!bRepaired)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RunHoldTimer);
			World->GetTimerManager().ClearTimer(TimedRunTimer);
		}
		SetRunning(false);
		bValveRunning = false;
	}
	else
	{
		// Repaired with the valve already open: it starts now.
		UpdateValveRun();
	}
}

void ARepairMachine::SetValveOpen(bool bOpen)
{
	bValveOpen = bOpen;
	if (bOpen && !bIsRepaired)
	{
		ReportBroken(); // nothing flows while broken
	}
	UpdateValveRun();
}

void ARepairMachine::UpdateValveRun()
{
	const bool bWant = bValveOpen && bIsRepaired;
	if (bWant == bValveRunning)
	{
		return;
	}
	bValveRunning = bWant;
	SetRunning(bWant);
}

// ------------------------------------------------------------
// Outputs
// ------------------------------------------------------------
void ARepairMachine::SetRunning(bool bNewRunning)
{
	if (bRunning == bNewRunning)
	{
		return;
	}
	bRunning = bNewRunning;

	if (bUseLight && Light)
	{
		Light->SetVisibility(bRunning);
	}

	for (const FName& Name : ActivateWhileRunning)
	{
		if (UActorComponent* Comp = FindAnyComponent(Name))
		{
			if (bRunning)
			{
				Comp->Activate(true);
			}
			else
			{
				Comp->Deactivate();
			}
		}
	}

	if (bRunning)
	{
		RepairAudio::PlayRandomAt(this, StartSounds, GetActorLocation());
		if (RunningLoopSound && !IsValid(RunningAudio))
		{
			RunningAudio = UGameplayStatics::SpawnSoundAttached(RunningLoopSound, GetRootComponent());
			if (RunningAudio)
			{
				RunningAudio->bAutoDestroy = false; // reused every time the machine runs
			}
		}
		else if (IsValid(RunningAudio))
		{
			RunningAudio->Play();
		}
	}
	else if (IsValid(RunningAudio))
	{
		RunningAudio->Stop();
	}

	ReceiveRunningChanged(bRunning);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 1.5f, bRunning ? FColor::Yellow : FColor::Silver,
			FString::Printf(TEXT("[%s] %s"), *GetName(), bRunning ? TEXT("RUNNING") : TEXT("stopped")));
	}
}

void ARepairMachine::ApplyRotators(float CrankDegrees, float DeltaSeconds)
{
	for (const FRepairRotatorOutput& Output : RotatorOutputs)
	{
		USceneComponent* Target = FindSceneComponent(Output.TargetName);
		if (!Target)
		{
			continue;
		}
		const float Degrees = CrankDegrees * Output.CrankRatio + DeltaSeconds * Output.DegreesPerSecond;
		if (!FMath::IsNearlyZero(Degrees))
		{
			Target->AddLocalRotation(FQuat(Output.LocalAxis.GetSafeNormal(), FMath::DegreesToRadians(Degrees)));
		}
	}
}

USceneComponent* ARepairMachine::FindSceneComponent(FName Name)
{
	if (Name.IsNone())
	{
		return nullptr;
	}
	if (const TWeakObjectPtr<USceneComponent>* Cached = ComponentCache.Find(Name))
	{
		if (Cached->IsValid())
		{
			return Cached->Get();
		}
	}

	USceneComponent* Found = Cast<USceneComponent>(FindAnyComponent(Name));
	ComponentCache.Add(Name, Found);
	return Found;
}

UActorComponent* ARepairMachine::FindAnyComponent(FName Name) const
{
	if (Name.IsNone())
	{
		return nullptr;
	}
	for (AActor* Actor : GetAllActorsInAssembly())
	{
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (UActorComponent* Comp : Components)
		{
			if (Comp && Comp->GetFName() == Name)
			{
				return Comp;
			}
		}
	}
	return nullptr;
}
