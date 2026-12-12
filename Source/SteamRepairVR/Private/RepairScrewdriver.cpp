// SteamRepairVR - Driver tool (screwdriver / wrench).

#include "RepairScrewdriver.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "RepairAudio.h"
#include "RepairCollision.h"
#include "RepairHandComponent.h"
#include "RepairScrew.h"
#include "RepairScrewBucket.h"
#include "RepairSlotComponent.h"

ARepairScrewdriver::ARepairScrewdriver()
{
	// Default look: 3 cm wide, 25 cm long cylinder. Axis = +Z, tip on top.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PartMesh->SetStaticMesh(CylinderMesh.Object);
	}
	PartMesh->SetRelativeScale3D(FVector(0.03f, 0.03f, 0.25f));

	// Tip slot: at the top end of the cylinder. Its Z axis points back to the handle
	// (screw head on the tip, screw body pointing outwards).
	TipSlot = CreateDefaultSubobject<URepairSlotComponent>(TEXT("TipSlot"));
	TipSlot->SetupAttachment(PartMesh);
	TipSlot->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	TipSlot->SetRelativeRotation(FRotator(180.f, 0.f, 0.f));
	TipSlot->InitSphereRadius(6.f);
	TipSlot->bIsToolTip = true;
	TipSlot->bIsRequired = false;
	TipSlot->bDebugMessages = false;
}

void ARepairScrewdriver::BeginPlay()
{
	Super::BeginPlay();
	TipSlot->ToolTipToolTag = ToolTag; // the tip only accepts fasteners for this tool

	// Tool axis = mesh pivot -> tip (the mesh may use any axis).
	const FTransform MeshTransform = PartMesh->GetComponentTransform();
	const FVector ToTip = TipSlot->GetComponentLocation() - MeshTransform.GetLocation();
	if (ToTip.SizeSquared() > 4.f)
	{
		ToolAxisLocal = MeshTransform.InverseTransformVectorNoScale(ToTip).GetSafeNormal();
	}

	// Tip slot Z must point back to the handle: the screw head then faces the handle.
	// A wrench holds the bolt across the jaw: its TipSlot keeps the Blueprint rotation.
	if (!bWrenchStyle && (bAutoOrientTip || bFlipTipScrew))
	{
		FVector SlotZ = bAutoOrientTip ? -GetToolAxis() : TipSlot->GetUpVector();
		if (bFlipTipScrew)
		{
			SlotZ = -SlotZ;
		}
		TipSlot->SetWorldRotation(FRotationMatrix::MakeFromZ(SlotZ).Rotator());
	}
}

void ARepairScrewdriver::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVRMode();
	Super::EndPlay(EndPlayReason);
}

void ARepairScrewdriver::PrepareForReturnHome()
{
	Disengage();
	StopVRMode();
}

ARepairScrew* ARepairScrewdriver::GetTipScrew() const
{
	return TipSlot ? Cast<ARepairScrew>(TipSlot->CurrentPart) : nullptr;
}

void ARepairScrewdriver::Message(const FString& Text, const FColor& Color) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.5f, Color, FString::Printf(TEXT("[%s] %s"), *GetName(), *Text));
	}
}

// ------------------------------------------------------------
// Target selection
// ------------------------------------------------------------
bool ARepairScrewdriver::IsValidTarget(const URepairSlotComponent* Slot) const
{
	if (!Slot || Slot->bIsToolTip)
	{
		return false;
	}

	ARepairScrew* TipScrew = GetTipScrew();
	if (!TipScrew)
	{
		// Empty tip: a hole with a screw this tool can drive (remove / tighten).
		const ARepairScrew* HoleScrew = Cast<ARepairScrew>(Slot->CurrentPart);
		return HoleScrew && HoleScrew->CanBeDrivenBy(ToolTag);
	}

	// Screw on tip: an empty hole that accepts it (insert).
	return Slot->CanAccept(TipScrew);
}

bool ARepairScrewdriver::TryEngageFromAim()
{
	UWorld* World = GetWorld();
	if (!World || !HoldingHand)
	{
		return false;
	}

	FVector Start, Direction;
	HoldingHand->GetAimRay(Start, Direction);
	const FVector End = Start + Direction * HoldingHand->TraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DriverAim), false, this);
	Params.AddIgnoredActor(HoldingHand->GetOwner());
	if (ARepairScrew* TipScrew = GetTipScrew())
	{
		Params.AddIgnoredActor(TipScrew);
	}

	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Interact, Params))
	{
		Message(TEXT("No target - look at a screw or a hole"), FColor::Orange);
		return false;
	}

	if (ARepairScrew* HitScrew = Cast<ARepairScrew>(Hit.GetActor()))
	{
		// A free screw (desk / bucket) with an empty tip: pick it onto the tip (magnet).
		if (!GetTipScrew() && !HitScrew->CurrentSlot && !HitScrew->IsHeld())
		{
			if (TipSlot->AttachPart(HitScrew))
			{
				Message(TEXT("Screw picked onto the tip"), FColor::Green);
				return true;
			}
			Message(TEXT("This tool cannot drive that screw"), FColor::Orange);
			return false;
		}

		// A screw in a hole: engage with its hole.
		if (IsValidTarget(HitScrew->CurrentSlot))
		{
			return TryEngageSlot(HitScrew->CurrentSlot);
		}
	}

	// Otherwise the closest valid hole around the aimed point.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(DriverSearch), false, this);
	World->OverlapMultiByObjectType(Overlaps, Hit.ImpactPoint, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(EngageSearchRadius), OverlapParams);

	URepairSlotComponent* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	TSet<const AActor*> Checked;
	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || Checked.Contains(Other))
		{
			continue;
		}
		Checked.Add(Other);

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!IsValidTarget(Slot))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Hit.ImpactPoint, Slot->GetComponentLocation());
			if (DistSq <= FMath::Square(EngageSearchRadius) && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Slot;
			}
		}
	}

	if (!Best)
	{
		Message(GetTipScrew()
			? TEXT("No free hole for this screw nearby")
			: TEXT("No screw for this tool nearby"), FColor::Orange);
		return false;
	}
	return TryEngageSlot(Best);
}

bool ARepairScrewdriver::TryEngageSlot(URepairSlotComponent* Slot)
{
	if (!IsValidTarget(Slot))
	{
		return false;
	}

	EngagedSlot = Slot;
	ClockwiseTwist = 0.f;
	CounterClockwiseTwist = 0.f;
	bHasTwistReference = GetTwistReference(PrevTwistReference);

	AlignToEngagedSlot();
	RepairAudio::PlayRandomAt(this, EngageSounds, Slot->GetComponentLocation());
	if (HoldingHand)
	{
		HoldingHand->PlayHaptic(0.45f); // tip found the screw / hole
	}

	if (bVRMode)
	{
		const ARepairScrew* HoleScrew = Cast<ARepairScrew>(Slot->CurrentPart);
		Message(GetTipScrew() ? TEXT("Engaged on hole - twist once clockwise")
			: (HoleScrew && !HoleScrew->IsTight()) ? TEXT("Loose screw - twist clockwise to tighten, counter-clockwise to remove")
			: TEXT("Engaged on screw - twist once counter-clockwise"), FColor::Cyan);
	}
	else
	{
		const ARepairScrew* HoleScrew = Cast<ARepairScrew>(Slot->CurrentPart);
		Message(GetTipScrew() ? TEXT("Engaged on hole - wheel UP to insert")
			: (HoleScrew && !HoleScrew->IsTight()) ? TEXT("Loose screw - wheel UP to tighten, DOWN to remove")
			: TEXT("Engaged on screw - wheel DOWN to remove"), FColor::Cyan);
	}
	return true;
}

void ARepairScrewdriver::Disengage()
{
	if (!EngagedSlot)
	{
		return;
	}
	CooldownSlot = EngagedSlot.Get();
	EngagedSlot = nullptr;
	ClockwiseTwist = 0.f;
	CounterClockwiseTwist = 0.f;

	ReturnToHand();
}

// ------------------------------------------------------------
// Placement (FP only)
// ------------------------------------------------------------
void ARepairScrewdriver::AlignToEngagedSlot()
{
	// In VR the tool stays in the hand: no snapping.
	if (bVRMode || !bSnapToTargetWhenEngaged || !EngagedSlot)
	{
		return;
	}

	const FVector SlotUp = EngagedSlot->GetUpVector();

	// Tip position: the head of the screw in the hole, or (screw on tip) one screw length above the hole.
	FVector TipTarget = EngagedSlot->GetComponentLocation();
	if (const ARepairScrew* HoleScrew = Cast<ARepairScrew>(EngagedSlot->CurrentPart))
	{
		TipTarget = HoleScrew->AttachPoint->GetComponentLocation();
	}
	else if (const ARepairScrew* TipScrew = GetTipScrew())
	{
		TipTarget += SlotUp * TipScrew->ScrewLength;
	}

	// Screwdriver: tool axis (pivot -> tip) points into the hole.
	// Wrench: the jaw's bolt axis (TipSlot Z) lines up with the hole axis.
	const FQuat Turn = bWrenchStyle
		? FQuat::FindBetweenNormals(TipSlot->GetUpVector(), SlotUp)
		: FQuat::FindBetweenNormals(GetToolAxis(), -SlotUp);
	SetActorRotation(Turn * GetActorQuat(), ETeleportType::TeleportPhysics);
	const FVector TipOffset = TipSlot->GetComponentLocation() - GetActorLocation();
	SetActorLocation(TipTarget - TipOffset, false, nullptr, ETeleportType::TeleportPhysics);

	// Leave the hand and stick to the screw (so the FP camera can move freely).
	AttachToComponent(EngagedSlot, FAttachmentTransformRules::KeepWorldTransform);
}

void ARepairScrewdriver::ReturnToHand()
{
	if (!HoldingHand || bVRMode)
	{
		return;
	}

	AttachToComponent(HoldingHand, FAttachmentTransformRules::KeepWorldTransform);
	if (HoldingHand->bSnapHeldToHand)
	{
		SetActorRelativeLocation(FVector::ZeroVector);
		SetActorRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // tip points forward
	}
}

// ------------------------------------------------------------
// Turning
// ------------------------------------------------------------
void ARepairScrewdriver::ApplyTurn(float DeltaDegrees)
{
	if (!EngagedSlot)
	{
		Message(TEXT("Engage on a screw first (E)"), FColor::Orange);
		return;
	}
	if (FMath::IsNearlyZero(DeltaDegrees))
	{
		return;
	}

	// VR haptic tick while twisting.
	HapticTwistAccum += FMath::Abs(DeltaDegrees);
	if (HapticStepDegrees > 0.f && HapticTwistAccum >= HapticStepDegrees && HoldingHand)
	{
		HapticTwistAccum = FMath::Fmod(HapticTwistAccum, HapticStepDegrees);
		HoldingHand->PlayHaptic(0.25f);
	}

	// Collect the twist per direction (going back does not cancel it).
	if (DeltaDegrees > 0.f)
	{
		ClockwiseTwist += DeltaDegrees;
	}
	else
	{
		CounterClockwiseTwist -= DeltaDegrees;
	}

	ARepairScrew* HoleScrew = Cast<ARepairScrew>(EngagedSlot->CurrentPart);
	ARepairScrew* TipScrew = GetTipScrew();

	// Which directions mean something right now?
	const bool bCanTighten = (HoleScrew && !HoleScrew->IsTight()) || (!HoleScrew && TipScrew);
	const bool bCanRemove = HoleScrew != nullptr;

	bool bClockwise = false;
	if (bCanTighten && ClockwiseTwist >= TwistDegreesToAct)
	{
		bClockwise = true;
	}
	else if (bCanRemove && CounterClockwiseTwist >= TwistDegreesToAct)
	{
		bClockwise = false;
	}
	else
	{
		return;
	}
	ClockwiseTwist = 0.f;
	CounterClockwiseTwist = 0.f;

	// Screw in / out / tight: strong pulse.
	if (HoldingHand)
	{
		HoldingHand->PlayHaptic(1.f);
	}

	// --- Screw in the hole ---
	if (HoleScrew)
	{
		if (bClockwise)
		{
			// Loose screw (placed by hand): tighten it.
			HoleScrew->SetTurnDegrees(HoleScrew->GetMaxDegrees());
			Message(TEXT("Screw tightened"), FColor::Green);
			Disengage();
			return;
		}

		// Counter-clockwise: out of the hole, onto the tip.
		RepairAudio::PlayRandomAt(this, HoleScrew->TurnSounds, HoleScrew->GetActorLocation());
		EngagedSlot->DetachPart();
		if (TipSlot->AttachPart(HoleScrew))
		{
			Message(TEXT("Screw out - take it from the tip"), FColor::Green);
		}
		else
		{
			EngagedSlot->ForceAttachPart(HoleScrew); // should not happen: put it back
			HoleScrew->SetTurnDegrees(HoleScrew->GetMaxDegrees(), true);
		}
		Disengage();
		return;
	}

	// --- Screw on the tip, empty hole: clockwise inserts it fully tight ---
	if (TipScrew && bClockwise)
	{
		TipSlot->DetachPart();
		if (EngagedSlot->AttachPart(TipScrew))
		{
			TipScrew->SetTurnDegrees(TipScrew->GetMaxDegrees());
			Message(TEXT("Screw in and tight"), FColor::Green);
		}
		else
		{
			TipSlot->ForceAttachPart(TipScrew); // the hole got locked: take it back
		}
		Disengage();
		return;
	}
}

ARepairScrew* ARepairScrewdriver::ReleaseTipScrew()
{
	ARepairScrew* Screw = GetTipScrew();
	if (Screw)
	{
		TipSlot->DetachPart();
	}
	return Screw;
}

// ------------------------------------------------------------
// IRepairInteractable
// ------------------------------------------------------------
void ARepairScrewdriver::HandleGrab_Implementation(URepairHandComponent* Hand)
{
	Disengage();
	StopVRMode();
	Super::HandleGrab_Implementation(Hand);

	if (Hand && Hand->bSnapHeldToHand)
	{
		SetActorRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // FP: tip points forward
	}

	if (Hand && Hand->GrabMode == ERepairGrabMode::Proximity)
	{
		StartVRMode();
	}
}

void ARepairScrewdriver::HandleRelease_Implementation(URepairHandComponent* Hand)
{
	Disengage();
	StopVRMode();
	Super::HandleRelease_Implementation(Hand);
}

void ARepairScrewdriver::ApplyRotation_Implementation(float DeltaDegrees)
{
	ApplyTurn(DeltaDegrees);
}

void ARepairScrewdriver::HandleUse_Implementation(bool bPressed)
{
	if (!bPressed)
	{
		return;
	}

	if (IsEngaged())
	{
		Disengage();
		Message(TEXT("Disengaged"));
	}
	else if (bVRMode)
	{
		TryEngageNearTip();
	}
	else
	{
		TryEngageFromAim();
	}
}

bool ARepairScrewdriver::TryEngageNearTip()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FVector Tip = TipSlot->GetComponentLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DriverTipSearch), false, this);
	World->OverlapMultiByObjectType(Overlaps, Tip, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(EngageSearchRadius * 3.f), Params);

	URepairSlotComponent* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	TSet<const AActor*> Checked;
	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || Checked.Contains(Other))
		{
			continue;
		}
		Checked.Add(Other);

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!IsValidTarget(Slot))
			{
				continue;
			}
			const float Dist = FVector::Dist(Tip, GetTipTargetPoint(Slot));
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = Slot;
			}
		}
	}

	if (Best && BestDist <= EngageSearchRadius)
	{
		return TryEngageSlot(Best);
	}
	if (Best)
	{
		Message(FString::Printf(TEXT("Closest screw is %.0f cm from the tip (TipSlot) - move closer"), BestDist), FColor::Orange);
	}
	else
	{
		Message(GetTipScrew() ? TEXT("No free hole near the tip") : TEXT("No screw for this tool near the tip"), FColor::Orange);
	}
	return false;
}

// ------------------------------------------------------------
// VR mode: a timer that only runs while held by a VR hand
// ------------------------------------------------------------
void ARepairScrewdriver::StartVRMode()
{
	bVRMode = true;
	CooldownSlot = nullptr;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(VRTimer, this, &ARepairScrewdriver::VRUpdate, VRUpdateInterval, true);
	}
}

void ARepairScrewdriver::StopVRMode()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRTimer);
	}
	bVRMode = false;
	bHasTwistReference = false;
}

FVector ARepairScrewdriver::GetToolAxis() const
{
	// Tool axis = mesh pivot -> tip (measured at BeginPlay).
	return PartMesh->GetComponentTransform().TransformVectorNoScale(ToolAxisLocal).GetSafeNormal();
}

FVector ARepairScrewdriver::GetTipTargetPoint(const URepairSlotComponent* Slot) const
{
	if (const ARepairScrew* HoleScrew = Cast<ARepairScrew>(Slot->CurrentPart))
	{
		return HoleScrew->AttachPoint->GetComponentLocation();
	}
	FVector Point = Slot->GetComponentLocation();
	if (const ARepairScrew* TipScrew = GetTipScrew())
	{
		Point += Slot->GetUpVector() * TipScrew->ScrewLength;
	}
	return Point;
}

FVector ARepairScrewdriver::GetTwistAxis() const
{
	// Wrench: always around the bolt.
	if (bWrenchStyle)
	{
		return EngagedSlot ? EngagedSlot->GetUpVector() : FVector::UpVector;
	}
	// VR without alignment: the tool's own axis (pointing out of the hole, like the slot axis).
	if (bVRMode && !bVRRequireAlignment)
	{
		return -GetToolAxis();
	}
	return EngagedSlot ? EngagedSlot->GetUpVector() : FVector::UpVector;
}

bool ARepairScrewdriver::GetTwistReference(FVector& OutRef) const
{
	if (!EngagedSlot)
	{
		return false;
	}
	const FVector Axis = GetTwistAxis();

	// Wrench: the handle direction around the bolt.
	if (bWrenchStyle)
	{
		OutRef = FVector::VectorPlaneProject(GetToolAxis(), Axis);
		if (OutRef.SizeSquared() > 0.01f)
		{
			return OutRef.Normalize();
		}
	}

	// The tool's side axis projected onto the plane perpendicular to the twist axis.
	OutRef = FVector::VectorPlaneProject(PartMesh->GetForwardVector(), Axis);
	if (OutRef.SizeSquared() < KINDA_SMALL_NUMBER)
	{
		OutRef = FVector::VectorPlaneProject(PartMesh->GetRightVector(), Axis);
	}
	return OutRef.Normalize();
}

bool ARepairScrewdriver::TryVRMagnet()
{
	UWorld* World = GetWorld();
	if (!World || GetTipScrew())
	{
		return false;
	}

	// Not inside the bucket (otherwise the screw that was just dropped is picked again).
	TArray<AActor*> Buckets;
	PartMesh->GetOverlappingActors(Buckets, ARepairScrewBucket::StaticClass());
	if (Buckets.Num() > 0)
	{
		return false;
	}

	const FVector Tip = TipSlot->GetComponentLocation();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DriverMagnet), false, this);
	World->OverlapMultiByObjectType(Overlaps, Tip, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(VRMagnetDistance + 3.f), Params);

	for (const FOverlapResult& Result : Overlaps)
	{
		ARepairScrew* Screw = Cast<ARepairScrew>(Result.GetActor());
		if (Screw && !Screw->CurrentSlot && !Screw->IsHeld()
			&& FVector::Dist(Tip, Screw->AttachPoint->GetComponentLocation()) <= VRMagnetDistance)
		{
			if (TipSlot->AttachPart(Screw))
			{
				Message(TEXT("Screw picked onto the tip"), FColor::Green);
				return true;
			}
		}
	}
	return false;
}

void ARepairScrewdriver::VRUpdate()
{
	UWorld* World = GetWorld();
	if (!World || !HoldingHand)
	{
		StopVRMode();
		return;
	}

	const FVector Tip = TipSlot->GetComponentLocation();
	const FVector ToolAxis = GetToolAxis();

	// Cooldown: did we move far enough from the hole we just left?
	if (URepairSlotComponent* Cooling = CooldownSlot.Get())
	{
		if (FVector::Dist(Tip, Cooling->GetComponentLocation()) > VRDisengageDistance + 2.f)
		{
			CooldownSlot = nullptr;
		}
	}

	// --- Engaged: disengage check + wrist twist ---
	if (EngagedSlot)
	{
		const float Dist = FVector::Dist(Tip, GetTipTargetPoint(EngagedSlot));
		const float Align = FVector::DotProduct(ToolAxis, -EngagedSlot->GetUpVector());
		if (Dist > VRDisengageDistance || (bVRRequireAlignment && Align < VRDisengageAlignment))
		{
			Disengage();
			return;
		}

		FVector CurrentRef;
		if (GetTwistReference(CurrentRef))
		{
			if (bHasTwistReference)
			{
				const FVector SlotAxis = GetTwistAxis();
				const float SignedRad = FMath::Atan2(
					FVector::DotProduct(FVector::CrossProduct(PrevTwistReference, CurrentRef), SlotAxis),
					FVector::DotProduct(PrevTwistReference, CurrentRef));
				// Clockwise seen from above = tighten (negative rotation around the axis).
				const float TightenDegrees = -FMath::RadiansToDegrees(SignedRad);
				PrevTwistReference = CurrentRef;
				if (FMath::Abs(TightenDegrees) > VRTwistDeadZone)
				{
					ApplyTurn(TightenDegrees);
				}
			}
			else
			{
				PrevTwistReference = CurrentRef;
				bHasTwistReference = true;
			}
		}
		return;
	}

	// --- Not engaged: magnet first, then a nearby target ---
	if (TryVRMagnet())
	{
		return;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DriverVRSearch), false, this);
	World->OverlapMultiByObjectType(Overlaps, Tip, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_RepairPart), FCollisionShape::MakeSphere(EngageSearchRadius), Params);

	URepairSlotComponent* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	TSet<const AActor*> Checked;
	for (const FOverlapResult& Result : Overlaps)
	{
		const AActor* Other = Result.GetActor();
		if (!Other || Checked.Contains(Other))
		{
			continue;
		}
		Checked.Add(Other);

		TInlineComponentArray<URepairSlotComponent*> Slots(Other);
		for (URepairSlotComponent* Slot : Slots)
		{
			if (!IsValidTarget(Slot) || Slot == CooldownSlot.Get())
			{
				continue;
			}
			const float Dist = FVector::Dist(Tip, GetTipTargetPoint(Slot));
			const float Align = FVector::DotProduct(ToolAxis, -Slot->GetUpVector());
			if (Dist <= VREngageDistance && (!bVRRequireAlignment || Align >= VREngageAlignment) && Dist < BestDist)
			{
				BestDist = Dist;
				Best = Slot;
			}
		}
	}

	if (Best)
	{
		TryEngageSlot(Best);
	}
}
