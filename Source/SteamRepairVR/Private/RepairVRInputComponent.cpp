// SteamRepairVR - VR hands and input.

#include "RepairVRInputComponent.h"

#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InputAction.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairGogglesComponent.h"
#include "RepairHandComponent.h"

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

	GrabLeftPressedAction   = GrabLP.Object;
	GrabLeftReleasedAction  = GrabLR.Object;
	GrabRightPressedAction  = GrabRP.Object;
	GrabRightReleasedAction = GrabRR.Object;
	UseLeftAxisAction       = UseL.Object;
	UseRightAxisAction      = UseR.Object;
}

void URepairVRInputComponent::BeginPlay()
{
	Super::BeginPlay();

	LeftHand = CreateHand(LeftControllerName, TEXT("RepairHand_Left"));
	RightHand = CreateHand(RightControllerName, TEXT("RepairHand_Right"));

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
	if (!OwnerActor || !World)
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
