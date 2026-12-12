// SteamRepairVR - End of the game ("Shift Complete").

#include "RepairEndScreen.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairVRInputComponent.h"

ARepairEndScreen::ARepairEndScreen()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeText = [this](const TCHAR* Name, const TCHAR* Text, float Z, float Size)
	{
		UTextRenderComponent* Comp = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Comp->SetupAttachment(Root);
		Comp->SetText(FText::FromString(Text));
		Comp->SetHorizontalAlignment(EHTA_Center);
		Comp->SetVerticalAlignment(EVRTA_TextCenter);
		Comp->SetWorldSize(Size);
		Comp->SetTextRenderColor(FColor(235, 205, 150));
		Comp->SetRelativeLocation(FVector(0.f, 0.f, Z));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Comp;
	};

	MessageText = MakeText(TEXT("MessageText"), TEXT("Shift Complete."), 175.f, 18.f);
	SubText     = MakeText(TEXT("SubText"), TEXT("Thank you for your service."), 152.f, 10.f);
	TimeText    = MakeText(TEXT("TimeText"), TEXT("Your time: 0:00"), 139.f, 8.f);
	ButtonLabel = MakeText(TEXT("ButtonLabel"), TEXT("Main Menu"), 125.f, 7.f);

	Button = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Button"));
	Button->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Button->SetStaticMesh(CubeFinder.Object);
	}
	Button->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	Button->SetRelativeScale3D(FVector(0.08f, 0.25f, 0.1f));
	Button->SetMobility(EComponentMobility::Movable);
	Button->SetCollisionProfileName(RepairCollision::FreeProfile()); // VR hands find it
	Button->SetSimulatePhysics(false);
	Button->SetGenerateOverlapEvents(false);

	PlayerPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("PlayerPoint"));
	PlayerPoint->SetupAttachment(Root);
	PlayerPoint->SetRelativeLocation(FVector(120.f, 0.f, 0.f));
	PlayerPoint->SetRelativeRotation(FRotator(0.f, 180.f, 0.f)); // looks at the text

	MainMenuLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu")));
}

void ARepairEndScreen::BeginPlay()
{
	Super::BeginPlay();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void ARepairEndScreen::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LeaveTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairEndScreen::ShowEndScreen()
{
	bShown = true;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);

	// Move the player in front of the screen.
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		FVector Location = PlayerPoint->GetComponentLocation();
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			Location.Z += Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		const FRotator Facing(0.f, PlayerPoint->GetComponentRotation().Yaw, 0.f);
		Pawn->SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* Controller = Pawn->GetController())
		{
			Controller->SetControlRotation(Facing);
		}

		// No walking on the end screen (looking around and grabbing the button still work).
		if (URepairVRInputComponent* VRInput = Pawn->FindComponentByClass<URepairVRInputComponent>())
		{
			VRInput->SetMovementLocked(true);
			VRInput->bPauseMenuEnabled = false;
		}
		if (ACharacter* Walker = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* Movement = Walker->GetCharacterMovement())
			{
				Movement->DisableMovement();
			}
		}
	}

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(1.f, 0.f, FadeDuration, FLinearColor::Black, false, false);
	}
	RepairAudio::PlayRandom2D(this, ShowSounds);
	ReceiveEndScreenShown();
}

void ARepairEndScreen::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	if (!bShown || bLeaving)
	{
		return;
	}
	bLeaving = true;
	RepairAudio::PlayRandom2D(this, ButtonSounds);

	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Camera->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
	}
	GetWorldTimerManager().SetTimer(LeaveTimer, this, &ARepairEndScreen::OpenMenu, FadeDuration + 0.1f, false);
}

void ARepairEndScreen::OpenMenu()
{
	if (!MainMenuLevel.IsNull() && FPackageName::DoesPackageExist(MainMenuLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, MainMenuLevel);
		return;
	}
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void ARepairEndScreen::SetPlayTime(float Seconds)
{
	PlaySeconds = FMath::Max(0.f, Seconds);
	const int32 Total = FMath::RoundToInt(PlaySeconds);
	const int32 Hours = Total / 3600;
	const int32 Minutes = (Total / 60) % 60;
	const int32 Secs = Total % 60;
	const FString Time = Hours > 0
		? FString::Printf(TEXT("%d:%02d:%02d"), Hours, Minutes, Secs)
		: FString::Printf(TEXT("%d:%02d"), Minutes, Secs);
	if (TimeText)
	{
		TimeText->SetText(FText::FromString(TimePrefix + Time));
	}
}
