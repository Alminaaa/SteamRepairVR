// SteamRepairVR - A repairable object that DOES something when it runs.
//
// Inputs:
//   - Crank (RepairCrank in one of its slots): runs while the crank is turning, stops
//     RunHoldTime seconds after the crank stops. Rotators follow the crank.
//   - One-shot control (RepairValve / button -> HandleActivate): runs for ActivationRunTime
//     seconds, rotators spin at DegreesPerSecond.
//   - Valve wheel (RepairValveWheel -> SetValveOpen): runs while the valve is open AND the
//     machine is repaired; closing the valve stops it.
// Outputs (only while REPAIRED; a broken machine just plays BrokenSounds):
//   - Light (bUseLight) on while running.
//   - Rotators: any scene component (by NAME) on the machine or on its attached parts
//     rotates. Tip: to spin a removable part, rotate the SLOT it sits in (e.g. "Slot_Bird").
//   - Components to turn on while running (by NAME): particle / Niagara effects, extra lights.
//   - A looping running sound.
//   - Blueprint event "Receive Running Changed" for anything else.
// No Tick: crank input is event driven; the timed run uses a timer only while running.
//
// Examples: Flashlight = crank + light. Music box = crank + rotators (bird, drum) + running sound.
// Plant waterer = valve + rotator (pressure needle) + effect component.

#pragma once

#include "CoreMinimal.h"
#include "RepairableBase.h"
#include "RepairMachine.generated.h"

class UPointLightComponent;
class UAudioComponent;

USTRUCT(BlueprintType)
struct FRepairRotatorOutput
{
	GENERATED_BODY()

	/** Name of the scene component to rotate (searched on the machine and its attached parts). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	FName TargetName;

	/** Local axis to rotate around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	FVector LocalAxis = FVector::UpVector;

	/** Crank input: output degrees per crank degree (negative = opposite direction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	float CrankRatio = 1.f;

	/** Timed run (valve / button): degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	float DegreesPerSecond = 180.f;
};

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairMachine : public ARepairableBase
{
	GENERATED_BODY()

public:
	ARepairMachine();

	/** Optional light (move it to the bulb). Only used if bUseLight is on. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Machine")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	bool bUseLight = false;

	/** Crank: keep running this long after the last crank input (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine", meta = (ClampMin = "0.05"))
	float RunHoldTime = 0.6f;

	/** Valve / button: how long one activation runs (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine", meta = (ClampMin = "0.1"))
	float ActivationRunTime = 3.f;

	/** Timed run update rate (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	float TimedRunInterval = 1.f / 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	TArray<FRepairRotatorOutput> RotatorOutputs;

	/** Components (by name) activated while running: effects, extra lights... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine")
	TArray<FName> ActivateWhileRunning;

	/** Looping sound while running (e.g. the music box melody). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine|Audio")
	TObjectPtr<USoundBase> RunningLoopSound;

	/** Played when it starts running. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine|Audio")
	TArray<TObjectPtr<USoundBase>> StartSounds;

	/** Played (now and then) when someone tries to run it while broken. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Machine|Audio")
	TArray<TObjectPtr<USoundBase>> BrokenSounds;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Machine|State")
	bool bRunning = false;

	/** Valve wheel opened / closed. Runs while open and repaired. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Machine")
	void SetValveOpen(bool bOpen);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Machine|State")
	bool bValveOpen = false;

	virtual void HandleCrankInput(float DeltaDegrees) override;
	virtual void HandleActivate() override;
	virtual void NotifyAssemblyChanged() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleRepairStateChanged(bool bRepaired) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Machine", meta = (DisplayName = "Receive Running Changed"))
	void ReceiveRunningChanged(bool bIsRunning);

	void SetRunning(bool bNewRunning);

	/** Finds a scene component by name on the machine or its attached parts (cached). */
	USceneComponent* FindSceneComponent(FName Name);

private:
	void ReportBroken();
	void UpdateValveRun();
	void StopRunning() { SetRunning(false); }
	void TimedRunStep();
	void ApplyRotators(float CrankDegrees, float DeltaSeconds);
	UActorComponent* FindAnyComponent(FName Name) const;

	FTimerHandle RunHoldTimer;
	FTimerHandle TimedRunTimer;
	float TimedRunRemaining = 0.f;
	double LastBrokenReportTime = -100.0;
	bool bValveRunning = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RunningAudio;

	TMap<FName, TWeakObjectPtr<USceneComponent>> ComponentCache;
};
