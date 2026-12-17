// SteamRepairVR - VR hands and input.

#include "RepairVRInputComponent.h"

#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "InputAction.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairGogglesComponent.h"
#include "RepairHandComponent.h"
#include "RepairOiler.h"
#include "Engine/Engine.h"
#include "RepairPauseMenu.h"
#include "RepairSettings.h"

URepairVRInputComponent::URepairVRInputComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// The template's input actions (Content/XRFramework/Input/...).
	static ConstructorHelpers::FObjectFinder<UInputAction> GrabLP(TEXT("/Game/XRFramework/Input/Actions/IA_Grab_Left_Pressed.IA_Grab_Left_Pressed"));
	static ConstructorHelpers::FObjectFinder<UInputAction> GrabLR(TEXT("/Game/XRFramework/Input/Actions/IA_Grab_Left_Released.IA_Grab_Left_Released"));
	static ConstructorHelpers::FObjectFinder<UInputAction> GrabRP(TEXT("/Game/XRFramework/Input/Actions/IA_Grab_Right_Pressed.IA_Grab_Right_Pressed"));
	static ConstructorHelpers::FObjectFinder<UInputAction> GrabRR(TEXT("/Game/XRFramework/Input/Actions/IA_Grab_Right_Released.IA_Grab_Right_Released"));
	static ConstructorHelpers::FObjectFinder<UInputAction> UseL(TEXT("/Game/XRFramework/Input/Actions/Hands/IA_Hand_IndexCurl_Left.IA_Hand_IndexCurl_Left"));
	static ConstructorHelpers::FObjectFinder<UInputAction> UseR(TEXT("/Game/XRFramework/Input/Actions/Hands/IA_Hand_IndexCurl_Right.IA_Hand_IndexCurl_Right"));
	static ConstructorHelpers::FObjectFinder<UInputAction> ThumbL(TEXT("/Game/XRFramework/Input/Actions/Hands/IA_Hand_ThumbUp_Left.IA_Hand_ThumbUp_Left"));
	static ConstructorHelpers::FObjectFinder<UInputAction> ThumbR(TEXT("/Game/XRFramework/Input/Actions/Hands/IA_Hand_ThumbUp_Right.IA_Hand_ThumbUp_Right"));

	GrabLeftPressedAction   = GrabLP.Object;
	GrabLeftReleasedAction  = GrabLR.Object;
	GrabRightPressedAction  = GrabRP.Object;
	GrabRightReleasedAction = GrabRR.Object;
	UseLeftAxisAction       = UseL.Object;
	UseRightAxisAction      = UseR.Object;
	ThumbLeftAction         = ThumbL.Object;
	ThumbRightAction        = ThumbR.Object;

	PauseMenuClass = ARepairPauseMenu::StaticClass();
}

// In-game menu debug: Output Log + yellow text on the monitor (not visible in the headset).
static void MenuDebug(const UObject* Context, bool bEnabled, const FString& Text)
{
	if (!bEnabled)
	{
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("[RepairMenu] %s"), *Text);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow, FString(TEXT("[RepairMenu] ")) + Text);
	}
}

void URepairVRInputComponent::BeginPlay()
{
	Super::BeginPlay();

	LeftHand = CreateHand(LeftControllerName, TEXT("RepairHand_Left"));
	RightHand = CreateHand(RightControllerName, TEXT("RepairHand_Right"));
	if (LeftHand)
	{
		LeftHand->HapticHand = EControllerHand::Left;
	}
	if (RightHand)
	{
		RightHand->HapticHand = EControllerHand::Right;
	}

	// The input actions made by Repair.SetupVRInput (loaded here, not in the constructor,
	// so a project without them does not log errors).
	if (!TurnAction)
	{
		TurnAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Blueprints/Repair/VR/IA_RepairTurn.IA_RepairTurn"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!MenuAction)
	{
		MenuAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Blueprints/Repair/VR/IA_RepairMenu.IA_RepairMenu"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// Saved settings: volume, turning, walking speed.
	URepairSettingsLibrary::ApplyAll(this);
	ApplySettings(URepairSettingsLibrary::LoadSettings());

	if (AActor* OwnerActor = GetOwner())
	{
		Goggles = OwnerActor->FindComponentByClass<URepairGogglesComponent>();
	}

	// The pawn's input component is created on possession; retry until it exists.
	TryBindInput();
}

void URepairVRInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindRetryTimer);
	}
	if (IsValid(PauseMenu))
	{
		PauseMenu->CloseMenu();
	}
	PauseMenu = nullptr;
	Super::EndPlay(EndPlayReason);
}

URepairHandComponent* URepairVRInputComponent::CreateHand(FName ControllerName, const TCHAR* HandName)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return nullptr;
	}

	// Find the controller component by name.
	USceneComponent* Controller = nullptr;
	TInlineComponentArray<USceneComponent*> SceneComponents(OwnerActor);
	for (USceneComponent* Comp : SceneComponents)
	{
		if (Comp && Comp->GetFName() == ControllerName)
		{
			Controller = Comp;
			break;
		}
	}

	if (!Controller)
	{
		const FString Msg = FString::Printf(TEXT("[RepairVR] no controller named '%s'! Check the component name on the pawn."), *ControllerName.ToString());
		UE_LOG(LogTemp, Error, TEXT("%s"), *Msg);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, Msg);
		}
		return nullptr;
	}

	URepairHandComponent* Hand = NewObject<URepairHandComponent>(OwnerActor, HandName);
	Hand->GrabMode = ERepairGrabMode::Proximity;
	Hand->GrabRadius = GrabRadius;
	Hand->SnapAssist = SnapAssist;
	Hand->bSnapHeldToHand = false;
	Hand->bDrawDebug = bDrawGrabDebug;
	Hand->SetupAttachment(Controller);
	Hand->SetRelativeLocation(HandOffset);
	Hand->RegisterComponent();
	OwnerActor->AddInstanceComponent(Hand);
	return Hand;
}

void URepairVRInputComponent::TryBindInput()
{
	if (bInputBound)
	{
		return;
	}

	AActor* OwnerActor = GetOwner();
	UEnhancedInputComponent* Input = OwnerActor ? Cast<UEnhancedInputComponent>(OwnerActor->InputComponent) : nullptr;

	if (!Input)
	{
		// Not ready yet: try again in 0.25 s (up to ~10 s).
		if (++BindAttempts <= 40)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(BindRetryTimer, this, &URepairVRInputComponent::TryBindInput, 0.25f, false);
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[RepairVR] the pawn has no Enhanced Input component, VR input not bound."));
		}
		return;
	}

	if (GrabLeftPressedAction)   { Input->BindAction(GrabLeftPressedAction,   ETriggerEvent::Triggered, this, &URepairVRInputComponent::GrabLeft); }
	if (GrabLeftReleasedAction)  { Input->BindAction(GrabLeftReleasedAction,  ETriggerEvent::Triggered, this, &URepairVRInputComponent::ReleaseLeft); }
	if (GrabRightPressedAction)  { Input->BindAction(GrabRightPressedAction,  ETriggerEvent::Triggered, this, &URepairVRInputComponent::GrabRight); }
	if (GrabRightReleasedAction) { Input->BindAction(GrabRightReleasedAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::ReleaseRight); }

	if (UseLeftAxisAction)
	{
		Input->BindAction(UseLeftAxisAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::UseLeftAxis);
		Input->BindAction(UseLeftAxisAction, ETriggerEvent::Completed, this, &URepairVRInputComponent::UseLeftCompleted);
	}
	if (UseRightAxisAction)
	{
		Input->BindAction(UseRightAxisAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::UseRightAxis);
		Input->BindAction(UseRightAxisAction, ETriggerEvent::Completed, this, &URepairVRInputComponent::UseRightCompleted);
	}

	if (ThumbLeftAction)
	{
		Input->BindAction(ThumbLeftAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::ThumbLeftAxis);
		Input->BindAction(ThumbLeftAction, ETriggerEvent::Completed, this, &URepairVRInputComponent::ThumbLeftCompleted);
	}
	if (ThumbRightAction)
	{
		Input->BindAction(ThumbRightAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::ThumbRightAxis);
		Input->BindAction(ThumbRightAction, ETriggerEvent::Completed, this, &URepairVRInputComponent::ThumbRightCompleted);
	}

	if (TurnAction)
	{
		Input->BindAction(TurnAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::Turn);
		Input->BindAction(TurnAction, ETriggerEvent::Completed, this, &URepairVRInputComponent::TurnCompleted);
	}
	if (MenuAction)
	{
		Input->BindAction(MenuAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::MenuPressed);
		MenuDebug(this, bMenuDebug, TEXT("menu button bound (IA_RepairMenu = right stick click)"));
	}
	else
	{
		MenuDebug(this, bMenuDebug, TEXT("IA_RepairMenu NOT found: run Repair.SetupVRInput, then restart the editor"));
	}

	if (LocomotionAction)
	{
		Input->BindAction(LocomotionAction, ETriggerEvent::Triggered, this, &URepairVRInputComponent::Locomotion);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[RepairVR] Locomotion Action not set - stick walking is off."));
	}

	bInputBound = true;
	UE_LOG(LogTemp, Log, TEXT("[RepairVR] VR input bound."));
}

// ------------------------------------------------------------
// Grip -> grab / release (right grip at the head -> goggles)
// ------------------------------------------------------------
void URepairVRInputComponent::GrabLeft()
{
	if (LeftHand)
	{
		LeftHand->TryGrab();
	}
}

void URepairVRInputComponent::ReleaseLeft()
{
	if (LeftHand)
	{
		LeftHand->Release();
	}
}

void URepairVRInputComponent::GrabRight()
{
	if (!RightHand)
	{
		return;
	}
	// Empty right hand at the head = goggles gesture (finished on release).
	if (Goggles && !RightHand->IsHolding() && Goggles->BeginGesture(RightHand))
	{
		return;
	}
	RightHand->TryGrab();
}

void URepairVRInputComponent::ReleaseRight()
{
	if (!RightHand)
	{
		return;
	}
	if (Goggles && Goggles->EndGesture(RightHand))
	{
		return;
	}
	RightHand->Release();
}

// ------------------------------------------------------------
// Stick -> walking in the look direction. Runs only on frames the stick is pushed.
// ------------------------------------------------------------
void URepairVRInputComponent::Locomotion(const FInputActionValue& Value)
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World || bMovementLocked)
	{
		return;
	}

	FVector2D Stick = Value.Get<FVector2D>();
	const float Magnitude = Stick.Size();
	if (Magnitude < StickDeadzone)
	{
		return;
	}
	// Rescale the part after the dead zone to 0..1 (smooth start).
	Stick = Stick / Magnitude * FMath::Clamp((Magnitude - StickDeadzone) / (1.f - StickDeadzone), 0.f, 1.f);

	// Direction: where the head looks (horizontal only).
	const UCameraComponent* Camera = OwnerActor->FindComponentByClass<UCameraComponent>();
	const float Yaw = Camera ? Camera->GetComponentRotation().Yaw : OwnerActor->GetActorRotation().Yaw;
	const FRotationMatrix YawMatrix(FRotator(0.f, Yaw, 0.f));
	const FVector Forward = YawMatrix.GetUnitAxis(EAxis::X);
	const FVector Right = YawMatrix.GetUnitAxis(EAxis::Y);

	const FVector Delta = (Forward * Stick.Y + Right * Stick.X) * MoveSpeed * World->GetDeltaSeconds();
	OwnerActor->AddActorWorldOffset(Delta, false);
}

// ------------------------------------------------------------
// Trigger -> HandleUse (with thresholds, no flicker)
// ------------------------------------------------------------
void URepairVRInputComponent::UpdateUse(URepairHandComponent* Hand, bool& bPressedState, float AxisValue)
{
	if (!Hand)
	{
		return;
	}
	if (!bPressedState && AxisValue >= UsePressThreshold)
	{
		bPressedState = true;
		Hand->UseHeld(true);
	}
	else if (bPressedState && AxisValue <= UseReleaseThreshold)
	{
		bPressedState = false;
		Hand->UseHeld(false);
	}
}

void URepairVRInputComponent::UseLeftAxis(const FInputActionValue& Value)      { UpdateUse(LeftHand, bUseLeftPressed, Value.Get<float>()); }
void URepairVRInputComponent::UseLeftCompleted(const FInputActionValue& Value) { UpdateUse(LeftHand, bUseLeftPressed, 0.f); }
void URepairVRInputComponent::UseRightAxis(const FInputActionValue& Value)      { UpdateUse(RightHand, bUseRightPressed, Value.Get<float>()); }
void URepairVRInputComponent::UseRightCompleted(const FInputActionValue& Value) { UpdateUse(RightHand, bUseRightPressed, 0.f); }

// ------------------------------------------------------------
// Thumb touch -> oiler pour (only the change is sent: picking the oiler up with the
// thumb already on the stick does not pour until the thumb is lifted and put back)
// ------------------------------------------------------------
void URepairVRInputComponent::UpdateThumb(URepairHandComponent* Hand, bool& bTouchState, bool bTouching)
{
	if (bTouchState == bTouching)
	{
		return;
	}
	bTouchState = bTouching;
	if (Hand)
	{
		if (ARepairOiler* Oiler = Cast<ARepairOiler>(Hand->HeldActor))
		{
			Oiler->SetThumbTouch(bTouching);
		}
	}
}

void URepairVRInputComponent::ThumbLeftAxis(const FInputActionValue& Value)      { UpdateThumb(LeftHand, bThumbLeftTouching, Value.Get<float>() > 0.5f); }
void URepairVRInputComponent::ThumbLeftCompleted(const FInputActionValue& Value) { UpdateThumb(LeftHand, bThumbLeftTouching, false); }
void URepairVRInputComponent::ThumbRightAxis(const FInputActionValue& Value)      { UpdateThumb(RightHand, bThumbRightTouching, Value.Get<float>() > 0.5f); }
void URepairVRInputComponent::ThumbRightCompleted(const FInputActionValue& Value) { UpdateThumb(RightHand, bThumbRightTouching, false); }

// ------------------------------------------------------------
// Settings
// ------------------------------------------------------------
void URepairVRInputComponent::ApplySettings(const URepairSettingsSave* Settings)
{
	if (!Settings)
	{
		return;
	}
	bSmoothTurn = Settings->bSmoothTurn;
	MoveSpeed = URepairSettingsLibrary::GetWalkSpeed(Settings->WalkSpeedLevel);
}

// ------------------------------------------------------------
// Turning (left stick X). Snap: one step per push. Smooth: keeps turning while held.
// The pawn turns around the head, so the player stays where they stand.
// ------------------------------------------------------------
void URepairVRInputComponent::RotatePawn(float YawDegrees)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || FMath::IsNearlyZero(YawDegrees))
	{
		return;
	}
	const UCameraComponent* Camera = OwnerActor->FindComponentByClass<UCameraComponent>();
	const FVector Pivot = Camera ? Camera->GetComponentLocation() : OwnerActor->GetActorLocation();
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(YawDegrees));

	const FVector Location = OwnerActor->GetActorLocation();
	FVector NewLocation = Pivot + Spin.RotateVector(Location - Pivot);
	NewLocation.Z = Location.Z;
	OwnerActor->SetActorLocationAndRotation(NewLocation, Spin * OwnerActor->GetActorQuat(), false, nullptr, ETeleportType::TeleportPhysics);
}

void URepairVRInputComponent::Turn(const FInputActionValue& Value)
{
	if (bMovementLocked)
	{
		return;
	}
	const float Axis = Value.Get<float>();

	if (bSmoothTurn)
	{
		if (FMath::Abs(Axis) < StickDeadzone)
		{
			return;
		}
		const UWorld* World = GetWorld();
		const float Scaled = FMath::Sign(Axis) * FMath::Clamp((FMath::Abs(Axis) - StickDeadzone) / (1.f - StickDeadzone), 0.f, 1.f);
		RotatePawn(Scaled * SmoothTurnSpeed * (World ? World->GetDeltaSeconds() : 0.f));
		return;
	}

	// Snap: one step when the stick passes 0.7, ready again below 0.3.
	if (bSnapReady && FMath::Abs(Axis) >= 0.7f)
	{
		bSnapReady = false;
		RotatePawn(FMath::Sign(Axis) * SnapTurnDegrees);
	}
	else if (FMath::Abs(Axis) <= 0.3f)
	{
		bSnapReady = true;
	}
}

void URepairVRInputComponent::TurnCompleted(const FInputActionValue& Value)
{
	bSnapReady = true;
}

// ------------------------------------------------------------
// In-game menu (right stick click)
// ------------------------------------------------------------
void URepairVRInputComponent::MenuPressed(const FInputActionValue& Value)
{
	MenuDebug(this, bMenuDebug, TEXT("menu button PRESSED"));
	// Felt in the headset: a strong buzz on the right hand = the press arrived.
	if (bMenuDebug && RightHand)
	{
		RightHand->PlayHaptic(1.f);
	}
	TogglePauseMenu();
}

void URepairVRInputComponent::TogglePauseMenu()
{
	if (IsValid(PauseMenu))
	{
		MenuDebug(this, bMenuDebug, TEXT("closing the menu"));
		PauseMenu->CloseMenu();
		PauseMenu = nullptr;
		return;
	}
	if (!bPauseMenuEnabled)
	{
		MenuDebug(this, bMenuDebug, TEXT("menu is OFF here (main menu level or end screen)"));
		return;
	}
	UWorld* World = GetWorld();
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!World || !Pawn)
	{
		return;
	}
	UClass* MenuClass = PauseMenuClass ? PauseMenuClass.Get() : ARepairPauseMenu::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PauseMenu = World->SpawnActor<ARepairPauseMenu>(MenuClass, FTransform::Identity, Params);
	if (PauseMenu)
	{
		PauseMenu->OpenFor(Pawn);
		MenuDebug(this, bMenuDebug, FString::Printf(TEXT("menu opened at %s"), *PauseMenu->GetActorLocation().ToString()));
	}
	else
	{
		MenuDebug(this, bMenuDebug, TEXT("menu could NOT be spawned"));
	}
}
