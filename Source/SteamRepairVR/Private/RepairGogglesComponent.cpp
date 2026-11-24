// SteamRepairVR - Magnifying goggles (both eyes).

#include "RepairGogglesComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInterface.h"
#include "RepairAudio.h"

URepairGogglesComponent::URepairGogglesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ZoomLevels = { 1.2f, 1.4f, 1.f };
}

void URepairGogglesComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* OwnerActor = GetOwner();
	Camera = OwnerActor ? OwnerActor->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Goggles] no camera found on %s"), OwnerActor ? *OwnerActor->GetName() : TEXT("?"));
		return;
	}

	if (GogglesMesh)
	{
		GogglesMeshComp = NewObject<UStaticMeshComponent>(OwnerActor, TEXT("GogglesMesh"));
		GogglesMeshComp->SetStaticMesh(GogglesMesh);
		GogglesMeshComp->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		GogglesMeshComp->SetCastShadow(false);
		GogglesMeshComp->SetupAttachment(Camera);
		GogglesMeshComp->RegisterComponent();
	}

	if (UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		LensPlane = NewObject<UStaticMeshComponent>(OwnerActor, TEXT("GogglesLensPlane"));
		LensPlane->SetStaticMesh(PlaneMesh);
		LensPlane->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		LensPlane->SetCastShadow(false);
		LensPlane->SetupAttachment(Camera);
		LensPlane->SetRelativeLocation(LensOffset);
		LensPlane->SetRelativeRotation(FRotator(90.f, 0.f, 0.f)); // plane faces the camera
		LensPlane->SetRelativeScale3D(FVector(LensSize / 100.f));
		if (ZoomLensMaterial)
		{
			LensPlane->SetMaterial(0, ZoomLensMaterial);
		}
		LensPlane->RegisterComponent();
	}

	ZoomCapture = NewObject<USceneCaptureComponent2D>(OwnerActor, TEXT("GogglesZoomCapture"));
	ZoomCapture->SetupAttachment(Camera);
	ZoomCapture->bCaptureEveryFrame = false;
	ZoomCapture->bCaptureOnMovement = false;
	ZoomCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	ZoomCapture->TextureTarget = ZoomRenderTarget;
	ZoomCapture->RegisterComponent();
	if (LensPlane)
	{
		ZoomCapture->HideComponent(LensPlane);
	}
	if (GogglesMeshComp)
	{
		ZoomCapture->HideComponent(GogglesMeshComp);
	}

	ApplyState();
}

float URepairGogglesComponent::GetCurrentZoom() const
{
	if (!bWorn || !ZoomLevels.IsValidIndex(CurrentLensIndex))
	{
		return 1.f;
	}
	return FMath::Max(1.f, ZoomLevels[CurrentLensIndex]);
}

// ------------------------------------------------------------
// Put on / take off / lenses
// ------------------------------------------------------------
void URepairGogglesComponent::PutOn()
{
	if (bWorn)
	{
		return;
	}
	bWorn = true;
	CurrentLensIndex = 0;
	RepairAudio::PlayRandom2D(this, PutOnSounds);
	ApplyState();
}

void URepairGogglesComponent::TakeOff()
{
	if (!bWorn)
	{
		return;
	}
	bWorn = false;
	RepairAudio::PlayRandom2D(this, TakeOffSounds);
	ApplyState();
}

void URepairGogglesComponent::NextLens()
{
	if (!bWorn || ZoomLevels.Num() == 0)
	{
		return;
	}
	CurrentLensIndex = (CurrentLensIndex + 1) % ZoomLevels.Num();
	RepairAudio::PlayRandom2D(this, SwitchLensSounds);
	ApplyState();
}

void URepairGogglesComponent::PutOnOrNextLens()
{
	if (bWorn)
	{
		NextLens();
	}
	else
	{
		PutOn();
	}
}

void URepairGogglesComponent::ApplyState()
{
	const float Zoom = GetCurrentZoom();
	const bool bZooming = bWorn && Zoom > 1.001f && ZoomRenderTarget && ZoomLensMaterial;

	if (bWorn && Zoom > 1.001f && (!ZoomRenderTarget || !ZoomLensMaterial) && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Orange, TEXT("[Goggles] zoom needs Zoom Render Target + Zoom Lens Material"));
	}

	if (ZoomCapture)
	{
		ZoomCapture->bCaptureEveryFrame = bZooming; // only costs while zooming
		ZoomCapture->FOVAngle = BaseFieldOfView / Zoom;
	}
	if (LensPlane)
	{
		LensPlane->SetVisibility(bZooming);
	}
	if (GogglesMeshComp)
	{
		GogglesMeshComp->SetRelativeTransform(bWorn ? WornMeshOffset : ForeheadMeshOffset);
		GogglesMeshComp->SetVisibility(bWorn || bShowOnForeheadWhenOff);
	}

	ReceiveGogglesChanged(bWorn, Zoom);
	if (GEngine && HasBegunPlay())
	{
		const FString Text = bWorn
			? FString::Printf(TEXT("[Goggles] on - zoom %d%%"), FMath::RoundToInt((Zoom - 1.f) * 100.f))
			: FString(TEXT("[Goggles] off"));
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, Text);
	}
}

// ------------------------------------------------------------
// VR gesture
// ------------------------------------------------------------
float URepairGogglesComponent::GetHandHeight(const USceneComponent* Hand) const
{
	// Height along the head's up axis, so it works when looking down at the desk too.
	return Camera->GetComponentTransform().InverseTransformPosition(Hand->GetComponentLocation()).Z;
}

bool URepairGogglesComponent::BeginGesture(const USceneComponent* Hand)
{
	if (!Hand || !Camera)
	{
		return false;
	}
	const FVector Point = Camera->GetComponentTransform().TransformPosition(bWorn ? EyesPoint : ForeheadPoint);
	if (FVector::Dist(Hand->GetComponentLocation(), Point) > GestureRadius)
	{
		return false;
	}
	GestureHand = Hand;
	GestureStartHeight = GetHandHeight(Hand);
	return true;
}

bool URepairGogglesComponent::EndGesture(const USceneComponent* Hand)
{
	if (!Hand || !GestureHand.IsValid() || GestureHand.Get() != Hand || !Camera)
	{
		return false;
	}
	GestureHand = nullptr;

	const float Delta = GetHandHeight(Hand) - GestureStartHeight;
	if (!bWorn)
	{
		if (Delta <= -SwipeDistance)
		{
			PutOn(); // pulled down over the eyes
		}
	}
	else if (Delta >= SwipeDistance)
	{
		TakeOff(); // pushed up onto the forehead
	}
	else
	{
		NextLens(); // a press in front of the eyes
	}
	return true;
}
