// SteamRepairVR - Interaction interface.
//
// A hand (FP debug hand or VR hand) only talks to objects through these functions,
// so the repair logic does not depend on VR.
// Naming rule: no "On..." prefix (it clashes with Actor's own OnReleased etc.).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RepairInteractable.generated.h"

class URepairHandComponent;

UINTERFACE(MinimalAPI, Blueprintable)
class URepairInteractable : public UInterface
{
	GENERATED_BODY()
};

class STEAMREPAIRVR_API IRepairInteractable
{
	GENERATED_BODY()

public:
	/** Can this hand grab the object right now? (locks are checked here) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	bool CanGrab(URepairHandComponent* Hand);

	/** The hand grabbed the object. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleGrab(URepairHandComponent* Hand);

	/** The hand released the object. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleRelease(URepairHandComponent* Hand);

	/** Rotation input while held (screwdriver, crank, hatch in FP). Degrees. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void ApplyRotation(float DeltaDegrees);

	/** "Use" button while held (trigger / E key). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Repair|Interaction")
	void HandleUse(bool bPressed);
};
