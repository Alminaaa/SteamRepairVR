// SteamRepairVR - Desk duck (a small toy, not part of the repair system).
//
// The duck stays on the desk (it is never picked up). Grab it (grip in VR, left click in FP):
//   click 1 and 2 : BoingSound + squash and stretch "boing" animation
//   click 3       : SpinSound + the duck spins around its own up axis + SpinEffect (Niagara)
//                   The spin ends when SpinSound finishes. Then the count starts again.
// Clicks while spinning are ignored.
//
// Setup in the Blueprint:
//   DuckMesh   = your duck model. Its bottom should sit on the Body origin, so the boing
//                squashes it onto the desk (move DuckMesh up if the pivot is in the middle).
//   SpinEffect = select it and set Niagara System Asset to the red effect. Auto Activate off.
//   BoingSound / SpinSound = your sounds (SpinSound must NOT be looping).
//   SpinDegreesPerSecond = spin speed.
// Animations run on a short timer only while they play (no Tick).
//
// Duck types (Kamo Chan, Carlos, Metalhead, Nikki ...) are Blueprints of this class with
// their own sounds: BoingSound = the normal sound of clicks 1-2, SpinSound = the absurd one
// of click 3. Duck Name + Splash Art are shown on the duck hunt screen (RepairDuckHunt).
// The jester duck has its own class (RepairJesterDuck).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairDuck.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UAudioComponent;
class USoundBase;
class URepairHandComponent;
class UTexture2D;
class ARepairDuck;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRepairDuckEvent, ARepairDuck*, Duck);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairDuck : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairDuck();

	// ---------- Components ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck")
	TObjectPtr<USceneComponent> Root;

	/** Animation pivot: scaled for the boing, rotated for the spin. Keep it at the duck's base. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck")
	TObjectPtr<USceneComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck")
	TObjectPtr<UStaticMeshComponent> DuckMesh;

	/** Red effect while spinning (does not spin itself). Set its Niagara System Asset. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck")
	TObjectPtr<UNiagaraComponent> SpinEffect;

	// ---------- Identity (duck hunt) ----------

	/** Shown on the duck hunt screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Hunt")
	FText DuckName = FText::FromString(TEXT("Duck"));

	/** Picture shown on the duck hunt screen ("find me"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Hunt")
	TObjectPtr<UTexture2D> SplashArt;

	/** Can be the duck to find in the duck hunt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Hunt")
	bool bCanBeHuntTarget = true;

	/** Fires on the special (3rd) interaction. The duck hunt listens to this. */
	UPROPERTY(BlueprintAssignable, Category = "Duck")
	FRepairDuckEvent OnSpecialInteraction;

	/** Click count back to 0 (the duck hunt does this at its start). */
	UFUNCTION(BlueprintCallable, Category = "Duck")
	void ResetClicks() { ClickCount = 0; }

	// ---------- Settings ----------

	/** Spin speed (degrees per second). Negative = the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck")
	float SpinDegreesPerSecond = 720.f;

	/** Which click starts the spin (the clicks before it boing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck", meta = (ClampMin = "1"))
	int32 ClicksForSpin = 3;

	/** After the spin, turn back to face the original direction (short ease). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck")
	bool bFaceFrontAfterSpin = true;

	/** Spin time when SpinSound is empty (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck", meta = (ClampMin = "0.1"))
	float SpinTimeWithoutSound = 3.f;

	/** Boing length (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Boing", meta = (ClampMin = "0.05"))
	float BoingDuration = 0.45f;

	/** How much it squashes / stretches (0.25 = 25 percent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Boing", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float BoingStrength = 0.25f;

	/** Number of wobbles in one boing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Boing", meta = (ClampMin = "0.5"))
	float BoingWobbles = 2.f;

	/** Animation update interval while animating (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck", meta = (ClampMin = "0.005"))
	float AnimInterval = 1.f / 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Audio")
	TObjectPtr<USoundBase> BoingSound;

	/** Long sound of the spin. The spin lasts exactly as long as this sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Audio")
	TObjectPtr<USoundBase> SpinSound;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck|State")
	int32 ClickCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck|State")
	bool bSpinning = false;

	/** Stops the spin now (also called when SpinSound ends). */
	UFUNCTION(BlueprintCallable, Category = "Duck")
	virtual void StopSpin();

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override { return !bSpinning; }
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override {}
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint hooks (optional). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Duck", meta = (DisplayName = "On Boing"))
	void ReceiveBoing();

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck", meta = (DisplayName = "On Spin Started"))
	void ReceiveSpinStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck", meta = (DisplayName = "On Spin Finished"))
	void ReceiveSpinFinished();

	// ---------- For subclasses (jester duck) ----------
	virtual void StartBoing();
	virtual void StartSpin();
	void EnsureAnimTimer();

	/** Extra animation each step (called by the animation timer). */
	virtual void ExtraAnimStep(float Now, float DeltaTime) {}

	/** True while a subclass still animates (keeps the timer running). */
	virtual bool IsExtraAnimating() const { return false; }

	/** Length of the current spin (seconds). */
	float CurrentSpinTime = 0.f;
	float SpinStartTime = 0.f;

private:
	void AnimStep();

	UFUNCTION()
	void HandleSpinSoundFinished();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SpinAudio;

protected:
	FTimerHandle AnimTimer;
	FTimerHandle SpinEndTimer;

	FVector BodyBaseScale = FVector::OneVector;
	FQuat BodyBaseRotation = FQuat::Identity;

	bool bBoinging = false;
	float BoingStartTime = 0.f;

	float SpinAngle = 0.f;
	bool bSettling = false;
	float SettleStartTime = 0.f;
	float SettleStartAngle = 0.f;
	float LastStepTime = 0.f;
};
