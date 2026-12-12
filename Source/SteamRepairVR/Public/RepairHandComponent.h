// SteamRepairVR - Hand.
//
// The same hand component is used by the FP debug character and by the VR pawn.
//   - FP: GrabMode = Trace     (line trace forward from the camera)
//   - VR: GrabMode = Proximity (closest grabbable object around the hand)
// The hand only talks to objects through IRepairInteractable.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "InputCoreTypes.h"
#include "RepairHandComponent.generated.h"

class UHapticFeedbackEffect_Base;

UENUM(BlueprintType)
enum class ERepairGrabMode : uint8
{
	/** Line trace in the look direction (FP debug). */
	Trace,
	/** Closest object around the hand (VR). */
	Proximity
};

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent))
class STEAMREPAIRVR_API URepairHandComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	URepairHandComponent();

	// ---------- Settings ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	ERepairGrabMode GrabMode = ERepairGrabMode::Proximity;

	/** Trace mode: ray length (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	float TraceDistance = 250.f;

	/** Proximity mode: grab radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	float GrabRadius = 10.f;

	/** True: the held object jumps in front of the hand (FP). False: attached where it was grabbed (VR). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	bool bSnapHeldToHand = false;

	/** Tolerance added to slot snap radius for parts released by this hand (cm). Big in FP, small in VR. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand", meta = (ClampMin = "0.0"))
	float SnapAssist = 0.f;

	/** Trace mode: where the ray starts (camera in FP). Empty = the hand itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	TObjectPtr<USceneComponent> TraceOrigin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Debug")
	bool bDrawDebug = false;

	// ---------- Haptics (VR only) ----------

	/** Which controller vibrates (set by the VR input component). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Haptics")
	EControllerHand HapticHand = EControllerHand::Right;

	/** Vibration curve (default: the template's GrabHapticEffect). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Haptics")
	TObjectPtr<UHapticFeedbackEffect_Base> HapticEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Haptics")
	bool bHapticsEnabled = true;

	/** Multiplies every vibration (the template's curve is weak; 1 = as written in the code). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Haptics", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float HapticStrength = 2.5f;

	/** Strength of the short pulse when something is grabbed (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Haptics", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GrabHapticScale = 0.5f;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair Hand|State")
	TObjectPtr<AActor> HeldActor;

	// ---------- Functions ----------

	UFUNCTION(BlueprintPure, Category = "Repair Hand")
	bool IsHolding() const { return IsValid(HeldActor); }

	/** Try to grab something. True on success. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	bool TryGrab();

	/** Release what is held. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void Release();

	/** Release if holding, otherwise try to grab (single FP button). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void ToggleGrab();

	/** Rotates the hand itself, the held object follows (FP inspect). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void RotateHeld(FRotator DeltaRotation);

	/** Sends rotation input to the held object (screwdriver, crank, hatch). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void ApplyRotationToHeld(float DeltaDegrees);

	/** Sends "use" input to the held object. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void UseHeld(bool bPressed);

	/** The hand's aim ray (camera in Trace mode, otherwise the hand itself). */
	UFUNCTION(BlueprintPure, Category = "Repair Hand")
	void GetAimRay(FVector& OutStart, FVector& OutDirection) const;

	/** Called when the object moves to another hand: forget it without releasing. */
	void ForgetHeld() { HeldActor = nullptr; }

	/** VR controller vibration. Scale 0..1. bLoop = keeps going until StopHaptic. Does nothing in FP. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand|Haptics")
	void PlayHaptic(float Scale, bool bLoop = false);

	UFUNCTION(BlueprintCallable, Category = "Repair Hand|Haptics")
	void StopHaptic();

protected:
	virtual void BeginPlay() override;

private:
	AActor* FindTarget() const;
	AActor* FindTargetByTrace() const;
	AActor* FindTargetByProximity() const;
	bool IsGrabbable(AActor* Actor) const;
	void GatherOtherHandsHeldActors(TArray<AActor*>& OutActors) const;

	FRotator InitialRelativeRotation = FRotator::ZeroRotator;
};
