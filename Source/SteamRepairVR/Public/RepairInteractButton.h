// SteamRepairVR - Simple one-shot interaction (exit door, buttons, levers...).
//
// Grab it (grip in VR, left click in FP) -> "Activated" fires once and the hand lets go
// right away. Bind to Activated in C++ / Blueprint, or use "Receive Activated".
// The day manager uses one of these as the exit door.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RepairInteractable.h"
#include "RepairInteractButton.generated.h"

class UStaticMeshComponent;
class USoundBase;
class URepairHandComponent;
class ARepairInteractButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRepairButtonSignature, ARepairInteractButton*, Button);

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairInteractButton : public AActor, public IRepairInteractable
{
	GENERATED_BODY()

public:
	ARepairInteractButton();

	/** What the player touches (default: a small cube, replace it with the door handle etc.). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair|Button")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Disabled buttons cannot be grabbed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Button")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Button|Audio")
	TArray<TObjectPtr<USoundBase>> ActivateSounds;

	/** Fired every time the button is used. */
	UPROPERTY(BlueprintAssignable, Category = "Repair|Button")
	FRepairButtonSignature Activated;

	// ---------- IRepairInteractable ----------
	virtual bool CanGrab_Implementation(URepairHandComponent* Hand) override { return bEnabled; }
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override {}
	virtual void ApplyRotation_Implementation(float DeltaDegrees) override {}
	virtual void HandleUse_Implementation(bool bPressed) override {}

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Button", meta = (DisplayName = "Receive Activated"))
	void ReceiveActivated();
};
