// SteamRepairVR - 3D menu button.

#include "RepairMenuButton.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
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

	PushRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PushRoot"));
	PushRoot->SetupAttachment(Root);

	// Query only, RepairPart object type: hands find it, the FP trace hits it, it pushes nothing.
	PressArea = CreateDefaultSubobject<UBoxComponent>(TEXT("PressArea"));
	PressArea->SetupAttachment(Root);
	PressArea->SetCollisionProfileName(RepairCollision::HeldProfile());
	PressArea->SetGenerateOverlapEvents(false);
	PressArea->SetBoxExtent(FVector(2.f, 20.f, 6.f));

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(PushRoot);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Plate->SetStaticMesh(CubeFinder.Object);
	}
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision); // PressArea does the collision
	Plate->SetGenerateOverlapEvents(false);
	Plate->SetCastShadow(false);

	for (int32 Index = 0; Index < NumTextLayers; ++Index)
	{
		UTextRenderComponent* Layer = CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("Text%d"), Index));
		Layer->SetupAttachment(PushRoot);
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
	ReceiveLabelChanged(Label); // your own text gets the label at start too
	SetMenuVisible(bMenuVisible);
}

void ARepairMenuButton::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TouchTimer);
	GetWorldTimerManager().ClearTimer(PushTimer);
	Super::EndPlay(EndPlayReason);
}

bool ARepairMenuButton::CanBePressed() const
{
	return bPressable && Action != ERepairMenuAction::MasterLabel && Action != ERepairMenuAction::MusicLabel;
}

// Text for a button whose Label was left as "Button": the name of its action.
static FText DefaultActionLabel(ERepairMenuAction Action)
{
	switch (Action)
	{
	case ERepairMenuAction::StartGame:   return FText::FromString(TEXT("Start"));
	case ERepairMenuAction::Settings:    return FText::FromString(TEXT("Settings"));
	case ERepairMenuAction::Quit:        return FText::FromString(TEXT("Quit"));
	case ERepairMenuAction::Resume:      return FText::FromString(TEXT("Resume"));
	case ERepairMenuAction::RestartDay:  return FText::FromString(TEXT("Restart Day"));
	case ERepairMenuAction::MainMenu:    return FText::FromString(TEXT("Main Menu"));
	case ERepairMenuAction::Back:        return FText::FromString(TEXT("Back"));
	case ERepairMenuAction::MasterDown:
	case ERepairMenuAction::MusicDown:   return FText::FromString(TEXT("-"));
	case ERepairMenuAction::MasterUp:
	case ERepairMenuAction::MusicUp:     return FText::FromString(TEXT("+"));
	case ERepairMenuAction::ToggleTurn:  return FText::FromString(TEXT("Turning"));
	case ERepairMenuAction::CycleSpeed:  return FText::FromString(TEXT("Walk Speed"));
	case ERepairMenuAction::MasterLabel: return FText::FromString(TEXT("Master Volume"));
	case ERepairMenuAction::MusicLabel:  return FText::FromString(TEXT("Music Volume"));
	default:                             return FText::GetEmpty();
	}
}

void ARepairMenuButton::RefreshLook()
{
	// Label left as the default "Button" (or empty): use the action's name.
	if (Label.IsEmpty() || Label.ToString() == TEXT("Button"))
	{
		const FText ActionText = DefaultActionLabel(Action);
		if (!ActionText.IsEmpty())
		{
			Label = ActionText;
		}
	}

	PushRoot->SetRelativeLocation(FVector::ZeroVector);

	// Plate: the cube is 100 units, centred. Front face at X = +ButtonSize.X / 2.
	Plate->SetVisibility(bShowPlate);
	Plate->SetRelativeLocation(FVector::ZeroVector);
	Plate->SetRelativeScale3D(FVector(
		FMath::Max(ButtonSize.X, 0.1f), FMath::Max(ButtonSize.Y, 0.1f), FMath::Max(ButtonSize.Z, 0.1f)) / 100.f);
	if (bShowPlate && !PlateMaterial.IsNull()
		&& FPackageName::DoesPackageExist(PlateMaterial.ToSoftObjectPath().GetLongPackageName()))
	{
		if (UMaterialInterface* Material = PlateMaterial.LoadSynchronous())
		{
			Plate->SetMaterial(0, Material);
		}
	}

	if (bAutoPressArea)
	{
		PressArea->SetRelativeLocation(FVector::ZeroVector);
		PressArea->SetBoxExtent(ButtonSize * 0.5f);
	}
	PressArea->SetCollisionEnabled(CanBePressed() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);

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
		Layer->SetVisibility(bShowText);
		Layer->SetText(Label);
		Layer->SetWorldSize(TextSize);
		Layer->SetRelativeLocation(TextOffset + FVector(FrontX - Step * Index, 0.f, 0.f));
		Layer->SetTextRenderColor(Index == 0 ? (bHovered ? HoverColor : TextColor) : TextSideColor);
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
	ReceiveLabelChanged(Label);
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
	if (bHovered)
	{
		bHovered = false;
		ReceiveHoverChanged(false);
	}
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
	const bool bWant = bMenuVisible && CanBePressed() && bTouchToPress;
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
	if (!Hand || !PressArea)
	{
		return false;
	}
	const FVector Local = PressArea->GetComponentTransform().InverseTransformPositionNoScale(Hand->GetComponentLocation());
	const FVector Extent = PressArea->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X + TouchMargin
		&& FMath::Abs(Local.Y) <= Extent.Y + TouchMargin
		&& FMath::Abs(Local.Z) <= Extent.Z + TouchMargin;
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
		ReceiveHoverChanged(bHovered);
	}

	if (bEntered)
	{
		Press();
	}
}

void ARepairMenuButton::Press()
{
	if (!CanBePressed() || !bMenuVisible)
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

	// Little push-in of everything under PushRoot (only PushRoot moves, never the actor).
	PushRoot->SetRelativeLocation(FVector(-PressDepth, 0.f, 0.f));
	GetWorldTimerManager().SetTimer(PushTimer, this, &ARepairMenuButton::EndPushAnim, 0.15f, false);

	ReceivePressed();
	OnPressed.Broadcast(this);
}

void ARepairMenuButton::EndPushAnim()
{
	if (PushRoot)
	{
		PushRoot->SetRelativeLocation(FVector::ZeroVector);
	}
}

bool ARepairMenuButton::CanGrab_Implementation(URepairHandComponent* Hand)
{
	return CanBePressed() && bMenuVisible;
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
