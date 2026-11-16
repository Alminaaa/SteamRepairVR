// SteamRepairVR - VR eller ve input

#include "RepairVRInputComponent.h"

#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InputAction.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairHandComponent.h"

URepairVRInputComponent::URepairVRInputComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Template'in input aksiyonları (Content/XRFramework/Input/...).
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

	// Pawn'ın input component'i possess sırasında oluşur; hazır olana kadar kısa aralıklarla dene.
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

	// Kontrolcü component'ini isimle bul.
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
		const FString Msg = FString::Printf(TEXT("[RepairVR] '%s' adinda kontrolcu bulunamadi! Pawn'daki component ismini kontrol et."), *ControllerName.ToString());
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
		// Henüz hazır değil: 0.25 sn sonra tekrar (en fazla ~10 sn).
		if (++BindAttempts <= 40)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(BindRetryTimer, this, &URepairVRInputComponent::TryBindInput, 0.25f, false);
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[RepairVR] Pawn'in Enhanced Input component'i bulunamadi, VR input baglanamadi."));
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
		UE_LOG(LogTemp, Warning, TEXT("[RepairVR] Locomotion Action secilmemis - joystick ile yurume kapali."));
	}

	bInputBound = true;
	UE_LOG(LogTemp, Log, TEXT("[RepairVR] VR input baglandi."));
}

// ------------------------------------------------------------
// Grip -> tut / bırak
// ------------------------------------------------------------
void URepairVRInputComponent::GrabLeft()     { if (LeftHand)  { LeftHand->TryGrab(); } }
void URepairVRInputComponent::ReleaseLeft()  { if (LeftHand)  { LeftHand->Release(); } }
void URepairVRInputComponent::GrabRight()    { if (RightHand) { RightHand->TryGrab(); } }
void URepairVRInputComponent::ReleaseRight() { if (RightHand) { RightHand->Release(); } }

// ------------------------------------------------------------
// Joystick -> yürüme (bakılan yöne göre). Sadece stick itildiği karelerde çalışır.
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
	// Ölü bölgeden sonrası 0..1 arasına yeniden ölçeklensin (yumuşak başlangıç).
	Stick = Stick / Magnitude * FMath::Clamp((Magnitude - StickDeadzone) / (1.f - StickDeadzone), 0.f, 1.f);

	// Yön: başın baktığı yön (sadece yatay düzlemde).
	const UCameraComponent* Camera = OwnerActor->FindComponentByClass<UCameraComponent>();
	const float Yaw = Camera ? Camera->GetComponentRotation().Yaw : OwnerActor->GetActorRotation().Yaw;
	const FRotationMatrix YawMatrix(FRotator(0.f, Yaw, 0.f));
	const FVector Forward = YawMatrix.GetUnitAxis(EAxis::X);
	const FVector Right = YawMatrix.GetUnitAxis(EAxis::Y);

	const FVector Delta = (Forward * Stick.Y + Right * Stick.X) * MoveSpeed * World->GetDeltaSeconds();
	OwnerActor->AddActorWorldOffset(Delta, false);
}

// ------------------------------------------------------------
// Tetik -> HandleUse (eşikli, titremesiz)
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
