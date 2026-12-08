// SteamRepairVR - Submarine style exit door.
//
// A door with a hand wheel on it. It replaces the simple exit door handle:
//   1. Day not finished: grabbing the door does nothing except the "door locked" feedback
//      (the day manager plays DoorLockedSounds and shows how many orders are left).
//   2. Day finished: grab the WHEEL and turn it (VR: move the hand around the wheel like a
//      steering wheel, or grab the hub and twist the wrist; FP: mouse wheel).
//      After WheelDegreesToUnlock the door is unlocked.
//   3. Grab the door again and PULL it towards you (VR: move the hand back; FP: mouse wheel
//      down). When it is open more than OpenAngleToExit the day ends.
// Without turning the wheel the door does not open.
//
// HINGE: a separate marker. Put the "Hinge" component on the door's hinge edge with its
// BLUE arrow (Z) along the hinge line (upright). Moving it does NOT move the door: the door
// (DoorPivot + Door + wheel) keeps its Blueprint pose as "closed" and swings around the Hinge.
// Pull to open: by default the door opens towards whoever grabs it (bOpenTowardsPlayer).
// The wheel turns around WheelPivot's X (auto-centred on the wheel mesh, bAutoCenterWheel).
// Hand tracking runs on a timer ONLY while held in VR (no Tick).
//
// The day manager uses this as its Exit Door (it is a RepairInteractButton).

#pragma once

#include "CoreMinimal.h"
#include "RepairInteractButton.h"
#include "RepairExitDoor.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairExitDoor : public ARepairInteractButton
{
	GENERATED_BODY()

public:
	ARepairExitDoor();

	// ---------- Components ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<USceneComponent> Root;

	/** Hinge line: the door swings around this component's Z axis (blue arrow). Does not move the door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<USceneComponent> Hinge;

	/** The moving door frame (Door and the wheel are under it). Its Blueprint pose = closed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<USceneComponent> DoorPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<UStaticMeshComponent> Door;

	/** Wheel centre: the wheel turns around this component's X axis (red arrow). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<USceneComponent> WheelPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|ExitDoor")
	TObjectPtr<UStaticMeshComponent> Wheel;

	// ---------- Settings ----------

	/** How far the wheel must be turned (either direction) to unlock the door (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor", meta = (ClampMin = "10.0"))
	float WheelDegreesToUnlock = 360.f;

	/** Fully open angle of the door (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor", meta = (ClampMin = "10.0", ClampMax = "170.0"))
	float MaxOpenAngle = 100.f;

	/** The day ends when the door is pulled open this far (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	float OpenAngleToExit = 30.f;

	/** FP: wheel degrees per mouse wheel degree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	float FPWheelScale = 1.f;

	/** FP: door degrees per mouse wheel degree. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	float FPDoorScale = 0.33f;

	/** VR: hand tracking interval while held (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	float VRUpdateInterval = 1.f / 45.f;

	/** VR: the hand lets go when it is this far from the wheel / door handle area (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	float VRReleaseDistance = 60.f;

	/** Testing: the door can be opened even if the day is not finished. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	bool bAlwaysOpenable = false;

	/**
	 * On start, move WheelPivot to the CENTRE of the wheel mesh and point its X along the
	 * wheel's thinnest side (its turning axis). The wheel itself does not move.
	 * Use it when the wheel mesh pivot is not in the middle of the wheel (e.g. exported at
	 * the door's origin). Turn off to use WheelPivot exactly as placed in the Blueprint.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	bool bAutoCenterWheel = true;

	/** The door swings towards the player who grabs it (pull to open). Off: use bInvertOpenDirection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	bool bOpenTowardsPlayer = true;

	/** Only when bOpenTowardsPlayer is off: tick if the door opens the wrong way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor")
	bool bInvertOpenDirection = false;

	// ---------- Audio ----------

	/** Played every WheelSoundStep degrees while the wheel turns (squeak / clank). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor|Audio")
	TArray<TObjectPtr<USoundBase>> WheelTurnSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor|Audio")
	float WheelSoundStep = 90.f;

	/** The wheel reached the end: the lock opens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor|Audio")
	TArray<TObjectPtr<USoundBase>> UnlockSounds;

	/** The door starts to open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|ExitDoor|Audio")
	TArray<TObjectPtr<USoundBase>> DoorOpenSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|ExitDoor|State")
	bool bCanOpen = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|ExitDoor|State")
	float WheelAngle = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|ExitDoor|State")
	bool bUnlocked = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|ExitDoor|State")
	float OpenAngle = 0.f;

	/** Called by the day manager when the day's work is done. */
	UFUNCTION(BlueprintCallable, Category = "Repair|ExitDoor")
	void SetCanOpen(bool bNewCanOpen);

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool IsOpenable() const { return bCanOpen || bAlwaysOpenable; }
	void TurnWheel(float DeltaDegrees);
	void AutoCenterWheel();
	void SetDoorAngle(float NewAngle);
	void StopVR();
	void VRUpdate();
	bool GetWheelHandReference(FVector& OutRef) const;
	bool GetWheelTwistReference(FVector& OutRef) const;
	static float SignedAngleAround(const FVector& From, const FVector& To, const FVector& Axis);
	void BeginDoorMode();
	FVector GetHingeAxisWorld() const;
	bool GetDoorHandReference(FVector& OutRef) const;
	void Message(const FString& Text, const FColor& Color = FColor::Cyan) const;

	UPROPERTY(Transient)
	TObjectPtr<URepairHandComponent> HoldingHand;

	FTimerHandle VRTimer;
	/** Wheel rotation set in the Blueprint (the spin is added on top). */
	FQuat WheelPivotBaseRotation = FQuat::Identity;
	/** DoorPivot pose in the Blueprint (closed), relative to Root. */
	FTransform DoorClosedPose = FTransform::Identity;
	/** +1 / -1: which way "open" turns around the hinge axis. */
	float OpenSign = 1.f;
	bool bOpenSignChosen = false;
	FVector PrevDoorRef = FVector::ZeroVector;
	bool bHasDoorRef = false;
	FVector PrevWheelRef = FVector::ZeroVector;
	bool bHasWheelRef = false;
	/** Wrist twist: the hand axis used as reference (0 = forward, 1 = right, 2 = up). */
	int32 TwistHandAxis = 1;
	FVector PrevTwistRef = FVector::ZeroVector;
	bool bHasTwistRef = false;
	float NextWheelSoundAt = 0.f;
	bool bExitFired = false;
	bool bOpenSoundPlayed = false;
};
