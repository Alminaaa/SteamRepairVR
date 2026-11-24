// SteamRepairVR - Magnifying goggles (both eyes).
//
// VR (right hand, grip):
//   Put on   : right hand on top of the head (forehead), press grip, move the hand DOWN, release.
//   Take off : right hand in front of the eyes, press grip, move the hand UP, release.
//   Next lens: right hand in front of the eyes, press and release grip without moving much.
// FP: G = put on / next lens, H = take off.
//
// Lenses = zoom levels (ZoomLevels, default 1.2 / 1.4 / 1.0 = 20% / 40% / 0%). The list loops;
// the goggles only come off with the "up" move. At 1.0 the goggles stay on but do not zoom.
//
// Zoom: a small camera renders a magnified view into ZoomRenderTarget, shown on a lens plane
// in front of the eyes (one picture for both eyes; low resolution is fine on Quest).
// The capture only runs while a zoom level > 1 is active. No Tick.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RepairGogglesComponent.generated.h"

class UCameraComponent;
class UMaterialInterface;
class USceneCaptureComponent2D;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent))
class STEAMREPAIRVR_API URepairGogglesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URepairGogglesComponent();

	// ---------- Lenses ----------

	/** Zoom factor of each lens, in order (1.2 = 20%). 1.0 = no zoom. Loops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles")
	TArray<float> ZoomLevels;

	/** Render target the zoom camera draws into (Render Target asset, 512 x 512 is enough). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Zoom")
	TObjectPtr<UTextureRenderTarget2D> ZoomRenderTarget;

	/** Unlit material that shows ZoomRenderTarget (shown on the lens plane). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Zoom")
	TObjectPtr<UMaterialInterface> ZoomLensMaterial;

	/** Field of view of the lens picture without zoom (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Zoom")
	float BaseFieldOfView = 40.f;

	/** Lens plane position in camera space (in front of both eyes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Zoom")
	FVector LensOffset = FVector(12.f, 0.f, 0.f);

	/** Lens plane size (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Zoom")
	float LensSize = 8.f;

	// ---------- Look ----------

	/** Optional goggles mesh. Sits on the forehead while off, in front of the eyes while on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles")
	TObjectPtr<UStaticMesh> GogglesMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles")
	FTransform WornMeshOffset = FTransform(FVector(6.f, 0.f, 0.f));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles")
	FTransform ForeheadMeshOffset = FTransform(FRotator(30.f, 0.f, 0.f), FVector(4.f, 0.f, 11.f));

	/** Show the mesh on the forehead while the goggles are off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles")
	bool bShowOnForeheadWhenOff = true;

	// ---------- Gesture (camera space, cm) ----------

	/** Where the hand grabs the goggles while they are off (top of the head / forehead). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Gesture")
	FVector ForeheadPoint = FVector(4.f, 0.f, 12.f);

	/** Where the hand grabs the goggles while they are on (in front of the eyes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Gesture")
	FVector EyesPoint = FVector(8.f, 0.f, 0.f);

	/** The hand must be this close to the point when grip is pressed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Gesture")
	float GestureRadius = 15.f;

	/** Vertical move needed for "down = put on" / "up = take off". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Gesture")
	float SwipeDistance = 7.f;

	// ---------- Audio ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Audio")
	TArray<TObjectPtr<USoundBase>> PutOnSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Audio")
	TArray<TObjectPtr<USoundBase>> SwitchLensSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair|Goggles|Audio")
	TArray<TObjectPtr<USoundBase>> TakeOffSounds;

	// ---------- State ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Goggles|State")
	bool bWorn = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair|Goggles|State")
	int32 CurrentLensIndex = 0;

	UFUNCTION(BlueprintPure, Category = "Repair|Goggles")
	bool IsWorn() const { return bWorn; }

	UFUNCTION(BlueprintPure, Category = "Repair|Goggles")
	float GetCurrentZoom() const;

	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	void PutOn();

	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	void TakeOff();

	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	void NextLens();

	/** FP shortcut: put on, or next lens if already on. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	void PutOnOrNextLens();

	/** VR grip pressed: starts the gesture if the hand is at the goggles. Returns true if it did. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	bool BeginGesture(const USceneComponent* Hand);

	/** VR grip released: finishes the gesture. Returns true if a gesture was running for this hand. */
	UFUNCTION(BlueprintCallable, Category = "Repair|Goggles")
	bool EndGesture(const USceneComponent* Hand);

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Repair|Goggles", meta = (DisplayName = "Receive Goggles Changed"))
	void ReceiveGogglesChanged(bool bIsWorn, float Zoom);

private:
	void ApplyState();
	float GetHandHeight(const USceneComponent* Hand) const;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> GogglesMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LensPlane;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> ZoomCapture;

	TWeakObjectPtr<const USceneComponent> GestureHand;
	float GestureStartHeight = 0.f;
};
