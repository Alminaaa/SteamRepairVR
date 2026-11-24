// SteamRepairVR - Test character for playing without a VR headset.

#include "RepairDebugCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "RepairGogglesComponent.h"
#include "RepairHandComponent.h"

ARepairDebugCharacter::ARepairDebugCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	Camera->bUsePawnControlRotation = true;

	// Two virtual hands in front of the camera, right and left.
	RightHand = CreateDefaultSubobject<URepairHandComponent>(TEXT("RightHand"));
	RightHand->SetupAttachment(Camera);
	RightHand->SetRelativeLocation(FVector(60.f, 25.f, -15.f));
	RightHand->GrabMode = ERepairGrabMode::Trace;
	RightHand->bSnapHeldToHand = true;
	RightHand->SnapAssist = 20.f; // precise placement is hard in FP
	RightHand->TraceOrigin = Camera;

	LeftHand = CreateDefaultSubobject<URepairHandComponent>(TEXT("LeftHand"));
	LeftHand->SetupAttachment(Camera);
	LeftHand->SetRelativeLocation(FVector(60.f, -25.f, -15.f));
	LeftHand->GrabMode = ERepairGrabMode::Trace;
	LeftHand->bSnapHeldToHand = true;
	LeftHand->SnapAssist = 20.f;
	LeftHand->TraceOrigin = Camera;

	Goggles = CreateDefaultSubobject<URepairGogglesComponent>(TEXT("Goggles"));
}

// ------------------------------------------------------------
// Input: created in code (no assets in Content needed).
// ------------------------------------------------------------
void ARepairDebugCharacter::BuildInput()
{
	if (MappingContext)
	{
		return;
	}

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_RepairDebug"));

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};

	MoveAction       = MakeAction(TEXT("IA_Debug_Move"),       EInputActionValueType::Axis2D);
	LookAction       = MakeAction(TEXT("IA_Debug_Look"),       EInputActionValueType::Axis2D);
	JumpAction       = MakeAction(TEXT("IA_Debug_Jump"),       EInputActionValueType::Boolean);
	GrabRightAction  = MakeAction(TEXT("IA_Debug_GrabRight"),  EInputActionValueType::Boolean);
	GrabLeftAction   = MakeAction(TEXT("IA_Debug_GrabLeft"),   EInputActionValueType::Boolean);
	InspectAction    = MakeAction(TEXT("IA_Debug_Inspect"),    EInputActionValueType::Boolean);
	ToolRotateAction = MakeAction(TEXT("IA_Debug_ToolRotate"), EInputActionValueType::Axis1D);
	UseAction        = MakeAction(TEXT("IA_Debug_Use"),        EInputActionValueType::Boolean);
	GogglesAction    = MakeAction(TEXT("IA_Debug_Goggles"),    EInputActionValueType::Boolean);
	GogglesOffAction = MakeAction(TEXT("IA_Debug_GogglesOff"), EInputActionValueType::Boolean);

	// WASD -> 2D axis (X = right/left, Y = forward/back)
	UInputModifierSwizzleAxis* ToY = NewObject<UInputModifierSwizzleAxis>(this);
	ToY->Order = EInputAxisSwizzle::YXZ;
	UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(this);

	MappingContext->MapKey(MoveAction, EKeys::W).Modifiers.Add(ToY);
	{
		FEnhancedActionKeyMapping& S = MappingContext->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(ToY);
		S.Modifiers.Add(Negate);
	}
	MappingContext->MapKey(MoveAction, EKeys::D);
	MappingContext->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate);

	MappingContext->MapKey(LookAction,       EKeys::Mouse2D);
	MappingContext->MapKey(JumpAction,       EKeys::SpaceBar);
	MappingContext->MapKey(GrabRightAction,  EKeys::LeftMouseButton);
	MappingContext->MapKey(GrabLeftAction,   EKeys::RightMouseButton);
	MappingContext->MapKey(InspectAction,    EKeys::LeftAlt);
	MappingContext->MapKey(ToolRotateAction, EKeys::MouseWheelAxis);
	MappingContext->MapKey(UseAction,        EKeys::E);
	MappingContext->MapKey(GogglesAction,    EKeys::G);
	MappingContext->MapKey(GogglesOffAction, EKeys::H);
}

void ARepairDebugCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			BuildInput();
			Subsystem->AddMappingContext(MappingContext, 1);
		}
	}
}

void ARepairDebugCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogTemp, Error, TEXT("RepairDebugCharacter: no Enhanced Input component."));
		return;
	}

	Input->BindAction(MoveAction,       ETriggerEvent::Triggered, this, &ARepairDebugCharacter::Move);
	Input->BindAction(LookAction,       ETriggerEvent::Triggered, this, &ARepairDebugCharacter::Look);
	Input->BindAction(JumpAction,       ETriggerEvent::Started,   this, &ACharacter::Jump);
	Input->BindAction(JumpAction,       ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(GrabRightAction,  ETriggerEvent::Started,   this, &ARepairDebugCharacter::GrabRight);
	Input->BindAction(GrabLeftAction,   ETriggerEvent::Started,   this, &ARepairDebugCharacter::GrabLeft);
	Input->BindAction(InspectAction,    ETriggerEvent::Started,   this, &ARepairDebugCharacter::InspectStarted);
	Input->BindAction(InspectAction,    ETriggerEvent::Completed, this, &ARepairDebugCharacter::InspectCompleted);
	Input->BindAction(ToolRotateAction, ETriggerEvent::Triggered, this, &ARepairDebugCharacter::ToolRotate);
	Input->BindAction(UseAction,        ETriggerEvent::Started,   this, &ARepairDebugCharacter::UseStarted);
	Input->BindAction(UseAction,        ETriggerEvent::Completed, this, &ARepairDebugCharacter::UseCompleted);
	Input->BindAction(GogglesAction,    ETriggerEvent::Started,   this, &ARepairDebugCharacter::GogglesNext);
	Input->BindAction(GogglesOffAction, ETriggerEvent::Started,   this, &ARepairDebugCharacter::GogglesOff);
}

// ------------------------------------------------------------
// Input handlers
// ------------------------------------------------------------
void ARepairDebugCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void ARepairDebugCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	// While Alt is held the camera stops and the right hand object rotates.
	if (bInspecting && RightHand->IsHolding())
	{
		RightHand->RotateHeld(FRotator(Axis.Y * InspectRotateSpeed, Axis.X * InspectRotateSpeed, 0.f));
		return;
	}

	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void ARepairDebugCharacter::GrabRight()
{
	RightHand->ToggleGrab();
}

void ARepairDebugCharacter::GrabLeft()
{
	LeftHand->ToggleGrab();
}

void ARepairDebugCharacter::ToolRotate(const FInputActionValue& Value)
{
	const float Wheel = Value.Get<float>();
	if (!FMath::IsNearlyZero(Wheel))
	{
		RightHand->ApplyRotationToHeld(Wheel * WheelStepDegrees);
	}
}

void ARepairDebugCharacter::UseStarted()
{
	RightHand->UseHeld(true);
}

void ARepairDebugCharacter::UseCompleted()
{
	RightHand->UseHeld(false);
}

void ARepairDebugCharacter::GogglesNext()
{
	if (Goggles)
	{
		Goggles->PutOnOrNextLens();
	}
}

void ARepairDebugCharacter::GogglesOff()
{
	if (Goggles)
	{
		Goggles->TakeOff();
	}
}
