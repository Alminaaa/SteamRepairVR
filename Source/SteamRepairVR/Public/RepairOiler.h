// SteamRepairVR - Oiler (oil can).
//
// Hold it and pour:
//   VR : touch the thumbstick (or A/B) with the thumb = pour, lift the thumb = stop
//        (bVRPourWithThumb; off = the trigger pours, as before).
//   FP : keep E pressed.
// Picking it up never starts the pour: a thumb that already rests on the stick must be
// lifted and put back first. The drip effect is off until pouring (also BP Niagara components).
// Every part that needs oil (RepairPart::bNeedsOil) and is under the spout gets oil;
// after OilRequiredSeconds it counts as oiled. Works on installed and removed parts.
//   VR : the drip goes along the Spout's X axis (rotate the Spout so X points out of the nozzle, down).
//   FP : the drip goes where the camera looks (easier to aim with the mouse).
// The drip effect is a Niagara system (e.g. the water drip effect), shown while dripping.
// It is a normal tool: stays on the desk, goes home from the tool wall.
// No Tick: a short timer runs only while the trigger is held.

#pragma once

#include "CoreMinimal.h"
#include "RepairTool.h"
#include "RepairOiler.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairOiler : public ARepairTool
{
	GENERATED_BODY()

public:
	ARepairOiler();

	/** Nozzle tip. X axis = drip direction. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Oiler")
	TObjectPtr<USceneComponent> Spout;

	/** Drip effect (plays while dripping). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Oiler")
	TObjectPtr<UNiagaraComponent> DripEffect;

	/** Niagara system for the drip (assign the drip / water effect here). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Oiler")
	TObjectPtr<UNiagaraSystem> DripSystem;

	/** How far the oil reaches from the spout (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler", meta = (ClampMin = "1.0"))
	float OilReach = 60.f;

	/** Thickness of the oil stream for hit tests (cm). Bigger = easier to hit in VR. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler", meta = (ClampMin = "0.1"))
	float DripRadius = 6.f;

	/** Parts this close to the spout tip get oil too, in any direction (cm). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler", meta = (ClampMin = "0.0"))
	float TipRadius = 15.f;

	/** Check rate while dripping (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler", meta = (ClampMin = "0.02"))
	float DripInterval = 0.1f;

	/** Played when dripping starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler|Audio")
	TArray<TObjectPtr<USoundBase>> DripSounds;

	/** VR: pour with a thumb touch on the thumbstick / A / B instead of the trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler")
	bool bVRPourWithThumb = true;

	/** VR input: the thumb touched (true) or left (false) the stick. Called by RepairVRInputComponent. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Oiler")
	void SetThumbTouch(bool bTouching);

	/** Draw the oil ray (tuning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Oiler|Debug")
	bool bDrawDebug = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Oiler|State")
	bool bDripping = false;

	virtual void HandleUse_Implementation(bool bPressed) override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PrepareForReturnHome() override { StopDripping(); }

private:
	void StartDripping();
	void StopDripping();
	void DripStep();
	void SetEffectsActive(bool bActive);
	bool IsVRThumbMode() const;

	/** Every Niagara component of the oiler (DripEffect + any added in the Blueprint). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> DripEffects;

	FTimerHandle DripTimer;
};
