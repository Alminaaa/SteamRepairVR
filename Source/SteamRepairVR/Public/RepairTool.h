// SteamRepairVR - Base class for hand tools (screwdriver, wrench, oiler).
//
// Tools hang on the tool wall. Place each tool in the level at its home spot on the wall.
//   - Released on the desk (or anywhere else) -> stays there.
//   - Released inside a RepairToolWall area   -> goes back to its own home spot.
//   - Thrown into the trash / falls on the floor -> goes back home.
//   - Not introduced yet by the day plan (locked) -> hidden, no collision. Once a day
//     plan introduces a tool it stays available on every later day.
//
// ToolTag says what the tool is (Tool.Screwdriver, Tool.Wrench...). Screws and bolts
// ask for a ToolTag (RepairScrew::RequiredToolTag).

#pragma once

#include "CoreMinimal.h"
#include "RepairPart.h"
#include "RepairTool.generated.h"

UCLASS(Blueprintable)
class STEAMREPAIRVR_API ARepairTool : public ARepairPart
{
	GENERATED_BODY()

public:
	ARepairTool();

	/** What kind of tool this is (Tool.Screwdriver, Tool.Wrench ...). Used by the day plan and by screws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Tool")
	FGameplayTag ToolTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Tool|Audio")
	TArray<TObjectPtr<USoundBase>> ReturnHomeSounds;

	/** Released this close to its home spot (cm) -> hangs itself back, even outside the tool wall area. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Tool", meta = (ClampMin = "0.0"))
	float HomeSnapRadius = 30.f;

	/** Not introduced yet by the day plan: hidden and cannot be grabbed. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Tool|State")
	bool bToolLocked = false;

	/** Hanging at its home spot right now. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Tool|State")
	bool bAtHome = false;

	UFUNCTION(BlueprintCallable, Category = "Repair|Tool")
	void SetToolLocked(bool bLocked);

	/** Teleports the tool back to its home spot (physics off, hangs there). */
	UFUNCTION(BlueprintCallable, Category = "Repair|Tool")
	void ReturnHome();

	/** Home = where the tool was placed in the level. Can be changed at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Tool")
	void SetHomeTransform(const FTransform& NewHome) { HomeTransform = NewHome; bHasHome = true; }

	virtual FString GetLockReason() const override;
	virtual void HandleGrab_Implementation(URepairHandComponent* Hand) override;
	virtual void HandleRelease_Implementation(URepairHandComponent* Hand) override;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	/** Children clean up their own state before going home (screwdriver: disengage). */
	virtual void PrepareForReturnHome() {}

	/** Blueprint: lock state changed (e.g. grey out the tool). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Tool", meta = (DisplayName = "Receive Tool Lock Changed"))
	void ReceiveToolLockChanged(bool bLocked);

private:
	FTransform HomeTransform = FTransform::Identity;
	bool bHasHome = false;
};
