// SteamRepairVR - Duck hunt mini game.

#include "RepairDuckHunt.h"

#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairDayManager.h"
#include "RepairDuck.h"

ARepairDuckHunt::ARepairDuckHunt()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ScreenMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScreenMesh"));
	ScreenMesh->SetupAttachment(Root);

	// Default image: a 100 cm plane facing +X (the plane faces +Z, pitch 90 turns it).
	SplashImage = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SplashImage"));
	SplashImage->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		SplashImage->SetStaticMesh(PlaneFinder.Object);
	}
	SplashImage->SetRelativeLocation(FVector(1.f, 0.f, 0.f));
	SplashImage->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	SplashImage->SetRelativeScale3D(FVector(0.6f));
	SplashImage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SplashImage->SetCastShadow(false);

	auto MakeText = [this](const TCHAR* Name, const FVector& Location, float Size) -> UTextRenderComponent*
	{
		UTextRenderComponent* Text = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Root);
		Text->SetRelativeLocation(Location);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Text->SetCastShadow(false);
		return Text;
	};
	TimerText = MakeText(TEXT("TimerText"), FVector(2.f, 0.f, 45.f), 12.f);
	MessageText = MakeText(TEXT("MessageText"), FVector(2.f, 0.f, -42.f), 5.f);
}

void ARepairDuckHunt::BeginPlay()
{
	Super::BeginPlay();
	ShowScreen(false);

	if (bTestStartOnPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DuckHunt] TEST mode: the hunt starts in %.1f s"), TestStartDelay);
		GetWorldTimerManager().SetTimer(TestStartTimer, this, &ARepairDuckHunt::TestStartHunt, FMath::Max(TestStartDelay, 0.01f), false);
	}
}

void ARepairDuckHunt::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CountdownTimer);
	GetWorldTimerManager().ClearTimer(ResultTimer);
	GetWorldTimerManager().ClearTimer(TestStartTimer);
	if (IsValid(TargetDuck))
	{
		TargetDuck->OnSpecialInteraction.RemoveDynamic(this, &ARepairDuckHunt::HandleDuckSpecial);
	}
	Super::EndPlay(EndPlayReason);
}

void ARepairDuckHunt::ShowScreen(bool bShow)
{
	SplashImage->SetVisibility(bShow);
	MessageText->SetVisibility(bShow);
	TimerText->SetVisibility(bShow);
}

void ARepairDuckHunt::GatherDucks(TArray<ARepairDuck*>& Out) const
{
	for (ARepairDuck* Duck : Ducks)
	{
		if (IsValid(Duck) && Duck->bCanBeHuntTarget)
		{
			Out.Add(Duck);
		}
	}
	if (Out.Num() == 0)
	{
		for (TActorIterator<ARepairDuck> It(GetWorld()); It; ++It)
		{
			if (It->bCanBeHuntTarget)
			{
				Out.Add(*It);
			}
		}
	}
}

// ------------------------------------------------------------
// Start
// ------------------------------------------------------------
void ARepairDuckHunt::StartHunt(ARepairDayManager* InDayManager)
{
	if (bRunning)
	{
		return;
	}
	DayManager = InDayManager;

	TArray<ARepairDuck*> Candidates;
	GatherDucks(Candidates);
	if (Candidates.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DuckHunt] no ducks in the level: skipped"));
		bLastResultFound = true;
		ReportResult();
		return;
	}

	// Every duck counts from zero again; one random duck is the one to find.
	for (TActorIterator<ARepairDuck> It(GetWorld()); It; ++It)
	{
		It->ResetClicks();
	}
	TargetDuck = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	TargetDuck->OnSpecialInteraction.AddDynamic(this, &ARepairDuckHunt::HandleDuckSpecial);

	// Screen: splash art + message + countdown.
	if (!SplashMID)
	{
		SplashMID = SplashImage->CreateAndSetMaterialInstanceDynamic(0);
	}
	if (SplashMID && TargetDuck->SplashArt)
	{
		SplashMID->SetTextureParameterValue(SplashParamName, TargetDuck->SplashArt);
	}
	MessageText->SetText(Message);
	ShowScreen(true);

	bRunning = true;
	bWarned = false;
	TimeLeft = TimeLimit;
	EndTime = GetWorld()->GetTimeSeconds() + TimeLimit;
	UpdateTimerText();
	GetWorldTimerManager().SetTimer(CountdownTimer, this, &ARepairDuckHunt::CountdownStep, 0.1f, true);

	SetAlarmLights(true);
	RepairAudio::PlayRandom2D(this, StartSounds);
	if (HuntLoopSound)
	{
		LoopAudio = UGameplayStatics::SpawnSound2D(this, HuntLoopSound);
	}

	UE_LOG(LogTemp, Log, TEXT("[DuckHunt] find: %s (%s)"), *TargetDuck->DuckName.ToString(), *TargetDuck->GetName());
	ReceiveHuntStarted(TargetDuck);
}

// ------------------------------------------------------------
// Countdown
// ------------------------------------------------------------
void ARepairDuckHunt::CountdownStep()
{
	TimeLeft = FMath::Max(0.f, EndTime - GetWorld()->GetTimeSeconds());
	UpdateTimerText();

	if (!bWarned && TimeLeft <= WarningTime)
	{
		bWarned = true;
		RepairAudio::PlayRandom2D(this, WarningSounds);
	}
	if (TimeLeft <= 0.f)
	{
		Finish(false);
	}
}

void ARepairDuckHunt::UpdateTimerText()
{
	const int32 Seconds = FMath::CeilToInt(TimeLeft);
	TimerText->SetText(FText::FromString(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60)));
	TimerText->SetTextRenderColor(TimeLeft <= WarningTime ? WarningColor : TimerColor);
}

void ARepairDuckHunt::HandleDuckSpecial(ARepairDuck* Duck)
{
	if (bRunning && Duck == TargetDuck)
	{
		Finish(true);
	}
}

// ------------------------------------------------------------
// End
// ------------------------------------------------------------
void ARepairDuckHunt::Finish(bool bFound)
{
	if (!bRunning)
	{
		return;
	}
	bRunning = false;
	bLastResultFound = bFound;
	GetWorldTimerManager().ClearTimer(CountdownTimer); // the countdown stops where it is
	if (IsValid(TargetDuck))
	{
		TargetDuck->OnSpecialInteraction.RemoveDynamic(this, &ARepairDuckHunt::HandleDuckSpecial);
	}
	if (IsValid(LoopAudio))
	{
		LoopAudio->Stop();
		LoopAudio = nullptr;
	}

	MessageText->SetText(bFound ? FoundMessage : FailMessage);
	RepairAudio::PlayRandom2D(this, bFound ? FoundSounds : FailSounds);
	if (bFound)
	{
		SetAlarmLights(false);
	}
	ReceiveHuntEnded(bFound);

	GetWorldTimerManager().SetTimer(ResultTimer, this, &ARepairDuckHunt::ReportResult, FMath::Max(ResultTime, 0.01f), false);
}

void ARepairDuckHunt::ReportResult()
{
	if (bLastResultFound)
	{
		ShowScreen(false);
	}
	if (ARepairDayManager* Manager = DayManager.Get())
	{
		Manager->OnDuckHuntFinished(bLastResultFound);
	}
	else if (!bLastResultFound)
	{
		SetAlarmLights(false); // test run without a day manager
		ShowScreen(false);
	}
}

// ------------------------------------------------------------
// Red lights
// ------------------------------------------------------------
void ARepairDuckHunt::SetAlarmLights(bool bOn)
{
	if (!bTurnLightsRed)
	{
		return;
	}
	if (bOn)
	{
		AlarmLights.Reset();
		AlarmLightColors.Reset();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!KeepLightTag.IsNone() && It->ActorHasTag(KeepLightTag))
			{
				continue;
			}
			TArray<ULightComponent*> Lights;
			It->GetComponents<ULightComponent>(Lights);
			for (ULightComponent* Light : Lights)
			{
				if (Light && Light->Mobility != EComponentMobility::Static)
				{
					AlarmLights.Add(Light);
					AlarmLightColors.Add(Light->GetLightColor());
					Light->SetLightColor(AlarmLightColor);
				}
			}
		}
		return;
	}
	for (int32 Index = 0; Index < AlarmLights.Num(); ++Index)
	{
		if (ULightComponent* Light = AlarmLights[Index].Get())
		{
			Light->SetLightColor(AlarmLightColors[Index]);
		}
	}
	AlarmLights.Reset();
	AlarmLightColors.Reset();
}
