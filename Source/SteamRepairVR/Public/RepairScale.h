// SteamRepairVR - Mechanical weighing scale.
//
// Things lying on the scale (inside WeighArea) turn the needle by their mass.
// While NOT repaired the needle swings wildly left and right (bSwingWhenBroken),
// or stays stuck at BrokenNeedleAngle when that is off.
// Typical repair: unscrew the 4 screws, lift the top, oil the springs (bNeedsOil), put back.
// The oiler cannot reach parts whose slot is blocked (the top must come off first).
//
// Setup (Blueprint child):
//   - Size / place WeighArea just above the top plate.
//   - NeedleName = name of the needle component (on the scale itself or on the meter part).
//     Its rotation in the Blueprint is the "0 kg" position (left end).
//     Tip: make "Needle" a Scene component at the needle's turning point and put the
//     needle mesh under it, so it turns around the right point whatever the mesh pivot is.
//   - NeedleAxis = local axis the needle turns around.
// Only free physics objects count (held items and the scale's own parts do not).
// No Tick: recalculated on overlap changes, plus a short timer while something is on it.

#pragma once

#include "CoreMinimal.h"
#include "RepairMachine.h"
#include "RepairScale.generated.h"

class UBoxComponent;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairScale : public ARepairMachine
{
	GENERATED_BODY()

public:
	ARepairScale();

	/** Things inside this box are weighed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Scale")
	TObjectPtr<UBoxComponent> WeighArea;

	/** Name of the needle component. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale")
	FName NeedleName = TEXT("Needle");

	/** Local axis the needle turns around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale")
	FVector NeedleAxis = FVector(1.f, 0.f, 0.f);

	/** Needle degrees per kg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale")
	float DegreesPerKg = 30.f;

	/** Needle stops here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale")
	float MaxNeedleAngle = 300.f;

	/** Needle angle while broken (stuck). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale")
	float BrokenNeedleAngle = 0.f;

	/** While broken the needle swings wildly instead of being stuck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale|Broken")
	bool bSwingWhenBroken = true;

	/** Broken swing: middle of the swing (degrees from the 0 kg position). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale|Broken")
	float BrokenSwingCenter = 45.f;

	/** Broken swing: how far it goes each way (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale|Broken")
	float BrokenSwingAmplitude = 45.f;

	/** Broken swing: swings per second (roughly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale|Broken", meta = (ClampMin = "0.1"))
	float BrokenSwingSpeed = 2.5f;

	/** Broken swing: update interval (seconds). Runs only while broken. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale|Broken", meta = (ClampMin = "0.01"))
	float BrokenSwingInterval = 1.f / 30.f;

	/** Recheck rate while something lies on the scale (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Scale", meta = (ClampMin = "0.05"))
	float RecheckInterval = 0.25f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Scale|State")
	float CurrentWeightKg = 0.f;

	UFUNCTION(BlueprintCallable, Category = "Repair|Scale")
	void RecalculateWeight();

	virtual void NotifyAssemblyChanged() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleRepairStateChanged(bool bRepaired) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Scale", meta = (DisplayName = "Receive Weight Changed"))
	void ReceiveWeightChanged(float WeightKg);

private:
	UFUNCTION()
	void HandleAreaOverlapChanged(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleAreaEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void SetNeedleAngle(float Degrees);
	void UpdateBrokenSwing();
	void BrokenSwingStep();

	FTimerHandle RecheckTimer;
	FTimerHandle SwingTimer;
	TWeakObjectPtr<USceneComponent> NeedleComp;
	FQuat NeedleRest = FQuat::Identity;
};
