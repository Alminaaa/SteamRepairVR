// SteamRepairVR - Jester duck (soytari): a duck with a party whistle.
//
//   Click 1 and 2 : BoingSound (whistle toot). While it plays, WhistleLong is shown instead
//                   of WhistleShort, then it goes back to the short one.
//   Click 3       : SpinSound (blowing). The duck spins, shows WhistleLong and grows.
//                   When SpinSound ends it pops: the whole duck disappears, PopSounds +
//                   ConfettiSound (long, separate) play and ConfettiEffect bursts.
//                   After RespawnDelay seconds the duck is back (short whistle, normal size).
//
// Setup in the Blueprint:
//   DuckMesh      = the jester duck.
//   WhistleShort  = short whistle mesh, WhistleLong = long whistle mesh (both under Body,
//                   put them at the mouth; they move with the duck).
//   ConfettiEffect= Niagara confetti (Auto Activate off).
//   Sounds: BoingSound (toot), SpinSound (blow, NOT looping), PopSounds, ConfettiSound.

#pragma once

#include "CoreMinimal.h"
#include "RepairDuck.h"
#include "RepairJesterDuck.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class USoundBase;

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairJesterDuck : public ARepairDuck
{
	GENERATED_BODY()

public:
	ARepairJesterDuck();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck|Jester")
	TObjectPtr<UStaticMeshComponent> WhistleShort;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck|Jester")
	TObjectPtr<UStaticMeshComponent> WhistleLong;

	/** Confetti burst when the duck pops (does not move with the duck). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck|Jester")
	TObjectPtr<UNiagaraComponent> ConfettiEffect;

	/** Size at the moment it pops (1.8 = 80 percent bigger). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Jester", meta = (ClampMin = "1.0"))
	float PopScale = 1.8f;

	/** Seconds until the duck comes back after popping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Jester", meta = (ClampMin = "0.1"))
	float RespawnDelay = 2.f;

	/** Long whistle time when BoingSound is empty (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Jester", meta = (ClampMin = "0.1"))
	float WhistleTimeWithoutSound = 0.8f;

	/** The pop (explosion). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Jester|Audio")
	TArray<TObjectPtr<USoundBase>> PopSounds;

	/** Long confetti sound, plays together with the pop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duck|Jester|Audio")
	TObjectPtr<USoundBase> ConfettiSound;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Duck|Jester|State")
	bool bPopped = false;

	virtual void StopSpin() override;
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override { return !bSpinning && !bPopped; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void StartBoing() override;
	virtual void StartSpin() override;
	virtual void ExtraAnimStep(float Now, float DeltaTime) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck|Jester", meta = (DisplayName = "On Popped"))
	void ReceivePopped();

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck|Jester", meta = (DisplayName = "On Respawned"))
	void ReceiveRespawned();

private:
	void ShowLongWhistle(bool bLong);
	void EndToot();
	void Pop();
	void Respawn();

	FTimerHandle TootTimer;
	FTimerHandle RespawnTimer;
};
