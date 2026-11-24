// SteamRepairVR - Test character for playing without a VR headset.
//
// Controls (no input assets needed, everything is created in code):
//   WASD            : walk
//   Mouse           : look
//   Space           : jump
//   Left click      : RIGHT hand grab / release
//   Right click     : LEFT hand grab / release
//   Left Alt + mouse: rotate the object in the right hand (inspect)
//   Mouse wheel     : rotation input for the right hand object
//                     (screwdriver: up = tighten, down = loosen; crank: turn;
//                      hatch / drawer: down = open, up = close)
//   E               : "use" the right hand object (screwdriver: engage on the aimed screw / pick a screw)
//   G               : goggles: put on / next lens
//   H               : goggles: take off

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RepairDebugCharacter.generated.h"

class UCameraComponent;
class URepairHandComponent;
class URepairGogglesComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class STEAMREPAIRVR_API ARepairDebugCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARepairDebugCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<URepairHandComponent> RightHand;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<URepairHandComponent> LeftHand;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<URepairGogglesComponent> Goggles;

	/** Inspect rotation speed with the mouse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Debug")
	float InspectRotateSpeed = 2.f;

	/** Degrees per mouse wheel notch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Debug")
	float WheelStepDegrees = 90.f;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

private:
	void BuildInput();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void GrabRight();
	void GrabLeft();
	void InspectStarted() { bInspecting = true; }
	void InspectCompleted() { bInspecting = false; }
	void ToolRotate(const FInputActionValue& Value);
	void UseStarted();
	void UseCompleted();
	void GogglesNext();
	void GogglesOff();

	bool bInspecting = false;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GrabRightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GrabLeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InspectAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ToolRotateAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GogglesAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GogglesOffAction;
};
