// SteamRepairVR - 3D menu button.

#include "RepairMenuButton.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairVRInputComponent.h"

ARepairMenuButton::ARepairMenuButton()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Plate->SetStaticMesh(CubeFinder.Object);
	}
	Plate->SetMobility(EComponentMobility::Movable);
	Plate->SetCollisionProfileName(RepairCollision::FreeProfile()); // hands and the FP trace find it
	Plate->SetSimulatePhysics(false);
	Plate->SetGenerateOverlapEvents(false);
	Plate->SetCastShadow(false);

	for (int32 Index = 0; Index < NumTextLayers; ++Index)
	{
		UTextRenderComponent* Layer = CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("Text%d"), Index));
		Layer->SetupAttachment(Root);
		Layer->SetHorizontalAlignment(EHTA_Center);
		Layer->SetVerticalAlignment(EVRTA_TextCenter);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCastShadow(false);
		TextLayers.Add(Layer);
	}

	PlateMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Maps/MainMenu/M_Menu_Brass.M_Menu_Brass")));
}

void ARepairMenuButton::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshLook();
}

void ARepairMenuButton::BeginPlay()
{
	Super::BeginPlay();
	RefreshLook();
	SetMenuVisible(bMenuVisible);
}

void ARepairMenuButton::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TouchTimer);
	GetWorldTimerManager().ClearTimer(PushTimer);
	Super::EndPlay(EndPlayReason);
}

void ARepairMenuButton::RefreshLook()
{
	// Plate: the cube is 100 units, centred. Front face at X = +ButtonSize.X / 2.
	Plate->SetVisibility(bShowPlate);
	Plate->SetCollisionEnabled(bShowPlate || bPressable ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Plate->SetRelativeLocation(FVector::ZeroVector);
	Plate->SetRelativeScale3D(FVector(
		FMath::Max(ButtonSize.X, 0.1f), FMath::Max(ButtonSize.Y, 0.1f), FMath::Max(ButtonSize.Z, 0.1f)) / 100.f);
	if (UMaterialInterface* Material = PlateMaterial.LoadSynchronous())
	{
		Plate->SetMaterial(0, Material);
	}

	// Text layers: front one just in front of the plate, the others step backwards.
	const float FrontX = (bShowPlate ? ButtonSize.X * 0.5f : 0.f) + TextDepth + 0.05f;
	const float Step = TextLayers.Num() > 1 ? TextDepth / (TextLayers.Num() - 1) : 0.f;
	for (int32 Index = 0; Index < TextLayers.Num(); ++Index)
	{
		UTextRenderComponent* Layer = TextLayers[Index];
		if (!Layer)
		{
			continue;
		}
		Layer->SetText(Label);
		Layer->SetWorldSize(TextSize);
		Layer->SetRelativeLocation(FVector(FrontX - Step * Index, 0.f, 0.f));
		Layer->SetTextRenderColor(Index == 0 ? TextColor : TextSideColor);
	}
}

void ARepairMenuButton::SetLabel(const FText& NewLabel)
{
	Label = NewLabel;
	for (UTextRenderComponent* Layer : TextLayers)
	{
		if (Layer)
		{
			Layer->SetText(Label);
		}
	}
}

void ARepairMenuButton::SetTextColor(const FColor& Front)
{
	if (TextLayers.Num() > 0 && TextLayers[0])
	{
		TextLayers[0]->SetTextRenderColor(Front);
	}
}

void ARepairMenuButton::SetMenuVisible(bool bVisible)
{
	bMenuVisible = bVisible;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	bHovered = false;
	SetTextColor(TextColor);
	// A hand that is already inside must leave first (no press right when the menu opens).
	bLeftInside = true;
	bRightInside = true;
	UpdateTouchTimer();
}

void ARepairMenuButton::UpdateTouchTimer()
{
	UWorld* World = GetWorld();
	if (!World || !HasActorBegunPlay())
	{
		return;
	}
	const bool bWant = bMenuVisible && bPressable && bTouchToPress;
	if (bWant && !World->GetTimerManager().IsTimerActive(TouchTimer))
	{
		World->GetTimerManager().SetTimer(TouchTimer, this, &ARepairMenuButton::TouchCheck, 1.f / 30.f, true);
	}
	else if (!bWant)
	{
		World->GetTimerManager().ClearTimer(TouchTimer);
	}
}

bool ARepairMenuButton::IsHandInside(const URepairHandComponent* Hand) const
{
	if (!Hand)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Hand->GetComponentLocation());
	const FVector Half = ButtonSize * 0.5f;
	// In front of the plate (towards the player, +X) a little, behind it a bit more (pushed in).
	return Local.X <= Half.X + TouchMargin && Local.X >= -Half.X - 8.f
		&& FMath::Abs(Local.Y) <= Half.Y + TouchMargin
		&& FMath::Abs(Local.Z) <= Half.Z + TouchMargin;
}

void ARepairMenuButton::TouchCheck()
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const URepairVRInputComponent* VRInput = Pawn ? Pawn->FindComponentByClass<URepairVRInputComponent>() : nullptr;
	if (!VRInput)
	{
		return; // FP: clicking works through the hand trace
	}

	const bool bLeftNow = IsHandInside(VRInput->LeftHand);
	const bool bRightNow = IsHandInside(VRInput->RightHand);
	const bool bEntered = (bLeftNow && !bLeftInside) || (bRightNow && !bRightInside);
	bLeftInside = bLeftNow;
	bRightInside = bRightNow;

	const bool bHoverNow = bLeftNow || bRightNow;
	if (bHoverNow != bHovered)
	{
		bHovered = bHoverNow;
		SetTextColor(bHovered ? HoverColor : TextColor);
	}

	if (bEntered)
	{
		Press();
	}
}

void ARepairMenuButton::Press()
{
	if (!bPressable || !bMenuVisible)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetRealTimeSeconds() : 0.f;
	if (Now - LastPressTime < PressCooldown)
	{
		return;
	}
	LastPressTime = Now;

	RepairAudio::PlayRandom2D(this, PressSounds);

	// Little push-in of the plate and text.
	Root->SetRelativeLocation(FVector::ZeroVector);
	Plate->SetRelativeLocation(FVector(-1.f, 0.f, 0.f));
	for (UTextRenderComponent* Layer : TextLayers)
	{
		if (Layer)
		{
			Layer->AddRelativeLocation(FVector(-1.f, 0.f, 0.f));
		}
	}
	GetWorldTimerManager().SetTimer(PushTimer, this, &ARepairMenuButton::EndPushAnim, 0.15f, false);

	OnPressed.Broadcast(this);
}

void ARepairMenuButton::EndPushAnim()
{
	if (IsValid(this))
	{
		RefreshLook();
		SetTextColor(bHovered ? HoverColor : TextColor);
	}
}

bool ARepairMenuButton::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return bPressable && bMenuVisible;
}

void ARepairMenuButton::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	Press();
	// Do not stay "held": the hand lets go right away (works for VR grip and FP click).
	if (Hand)
	{
		Hand->ForgetHeld();
	}
}
