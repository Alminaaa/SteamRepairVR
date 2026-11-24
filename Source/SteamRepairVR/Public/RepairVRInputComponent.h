// SteamRepairVR - VR hands and input.
//
// Add ONLY this component to the pawn derived from the template's BP_XRPawn:
//   - At start it creates two RepairHands and attaches them to the controllers
//     (MotionControllerLeftGrip / MotionControllerRightGrip). Hands use Proximity mode.
//   - It listens to the template's own input actions:
//       Grip    (IA_Grab_*_Pressed / Released) -> grab / release
//       Trigger (IA_Hand_IndexCurl_*)          -> "use" (HandleUse)
//       Stick   (LocomotionAction, Axis2D)     -> smooth locomotion in the look direction
//   - Right grip at the head -> goggles (if the pawn has a RepairGoggles component):
//     forehead + move down = put on, eyes + move up = take off, eyes + press = next lens.
//   - The template's own features (turning, hand animation, menu) keep working.
//     To disable teleport, remove the IA_Move line from IMC_Default.
// No tick: input is event driven; only a short retry timer at start until input is bound.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RepairVRInputComponent.generated.h"

class URepairHandComponent;
class URepairGogglesComponent;
class UInputAction;
struct FInputActionValue;

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent))
class STEAMREPAIRVR_API URepairVRInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URepairVRInputComponent();

	// ---------- Controllers the hands attach to (component names on the pawn) ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FName LeftControllerName = TEXT("MotionControllerLeftGrip");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FName RightControllerName = TEXT("MotionControllerRightGrip");

	/** Hand position relative to the controller (fine tune the palm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FVector HandOffset = FVector(2.f, 0.f, 0.f);

	/** Hand grab radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	float GrabRadius = 10.f;

	/** Small tolerance added to slots when releasing parts in VR (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	float SnapAssist = 4.f;

	/** Draw the grab sphere (tuning). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR|Debug")
	bool bDrawGrabDebug = false;

	// ---------- Input actions (default: the template's) ----------

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabLeftPressedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabLeftReleasedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabRightPressedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabRightReleasedAction;

	/** Trigger axis (0..1). */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> UseLeftAxisAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> UseRightAxisAction;

	/** Trigger above this = "use" pressed, below ReleaseThreshold = released. */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	float UsePressThreshold = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	float UseReleaseThreshold = 0.35f;

	// ---------- Locomotion ----------

	/**
	 * 2D stick action for walking (Axis2D). Create it in the editor and add it to IMC_Default
	 * (OpenXR only knows keys from registered mapping contexts). Empty = no walking.
	 */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion")
	TObjectPtr<UInputAction> LocomotionAction;

	/** Walking speed (cm/s). 120-200 is comfortable in VR. */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion", meta = (ClampMin = "0.0"))
	float MoveSpeed = 150.f;

	/** Stick dead zone (small drift does not move the player). */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float StickDeadzone = 0.15f;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair VR|State")
	TObjectPtr<URepairHandComponent> LeftHand;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair VR|State")
	TObjectPtr<URepairHandComponent> RightHand;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	URepairHandComponent* CreateHand(FName ControllerName, const TCHAR* HandName);
	void TryBindInput();

	void GrabLeft();
	void ReleaseLeft();
	void GrabRight();
	void ReleaseRight();

	void Locomotion(const FInputActionValue& Value);

	void UseLeftAxis(const FInputActionValue& Value);
	void UseLeftCompleted(const FInputActionValue& Value);
	void UseRightAxis(const FInputActionValue& Value);
	void UseRightCompleted(const FInputActionValue& Value);
	void UpdateUse(URepairHandComponent* Hand, bool& bPressedState, float AxisValue);

	UPROPERTY(Transient)
	TObjectPtr<URepairGogglesComponent> Goggles;

	FTimerHandle BindRetryTimer;
	int32 BindAttempts = 0;
	bool bInputBound = false;
	bool bUseLeftPressed = false;
	bool bUseRightPressed = false;
};
