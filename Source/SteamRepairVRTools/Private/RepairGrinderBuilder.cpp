// SteamRepairVR - Coffee grinder setup with the real meshes (see RepairGrinderBuilder.h).

#include "RepairGrinderBuilder.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "FileHelpers.h"
#include "GameplayTagContainer.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/MessageDialog.h"

#include "RepairCollision.h"
#include "RepairCrank.h"
#include "RepairDayPlan.h"
#include "RepairMachine.h"
#include "RepairPart.h"
#include "RepairSlotComponent.h"

namespace RepairGrinderBuilder
{
static const TCHAR* BPFolder = TEXT("/Game/Gadgets/CoffeeGrinder");
static const TCHAR* MeshFolder = TEXT("/Game/Game_ReadyAssets/PVR_Manual_Coffee_Grinder/StaticMeshes");

static UBlueprint* LoadBP(const TCHAR* Name)
{
	return LoadObject<UBlueprint>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), BPFolder, Name, Name));
}

static UStaticMesh* LoadMesh(const TCHAR* Name, TArray<FString>& Report)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), MeshFolder, Name, Name));
	if (!Mesh)
	{
		Report.Add(FString::Printf(TEXT("MISSING mesh: %s"), Name));
	}
	return Mesh;
}

static FGameplayTag Tag(const FString& Name, TArray<FString>& Report)
{
	const FGameplayTag Result = FGameplayTag::RequestGameplayTag(FName(*Name), false);
	if (!Result.IsValid())
	{
		Report.Add(FString::Printf(TEXT("WARNING: gameplay tag missing: %s"), *Name));
	}
	return Result;
}

/** Removes every component added in the Blueprint (the C++ ones - PartMesh, AttachPoint - stay). */
static void ClearComponents(UBlueprint* BP)
{
	USimpleConstructionScript* SCS = BP ? BP->SimpleConstructionScript : nullptr;
	if (!SCS)
	{
		return;
	}
	const TArray<USCS_Node*> Nodes = SCS->GetAllNodes();
	for (USCS_Node* Node : Nodes)
	{
		if (Node)
		{
			SCS->RemoveNode(Node);
		}
	}
}

/** A fixed mesh inside the Blueprint (part of the same object, not grabbable on its own). */
static void AddMesh(UBlueprint* BP, const TCHAR* Name, UStaticMesh* Mesh, bool bClickThrough)
{
	USimpleConstructionScript* SCS = BP ? BP->SimpleConstructionScript : nullptr;
	if (!SCS || !Mesh)
	{
		return;
	}
	USCS_Node* Node = SCS->CreateNode(UStaticMeshComponent::StaticClass(), FName(Name));
	if (UStaticMeshComponent* Comp = Cast<UStaticMeshComponent>(Node->ComponentTemplate))
	{
		Comp->SetStaticMesh(Mesh);
		if (bClickThrough)
		{
			// Solid, but the FP click and the camera go through it (to reach the parts inside).
			Comp->SetCollisionResponseToChannel(ECC_Interact, ECR_Ignore);
			Comp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
	}
	SCS->AddNode(Node);
}

static void AddSlot(UBlueprint* BP, const TCHAR* Name, const FString& TagSuffix, UClass* InitialPart, float Radius, TArray<FString>& Report)
{
	USimpleConstructionScript* SCS = BP ? BP->SimpleConstructionScript : nullptr;
	if (!SCS)
	{
		return;
	}
	USCS_Node* Node = SCS->CreateNode(URepairSlotComponent::StaticClass(), FName(Name));
	if (URepairSlotComponent* Slot = Cast<URepairSlotComponent>(Node->ComponentTemplate))
	{
		Slot->AcceptedFitTag = Tag(TEXT("Fit.") + TagSuffix, Report);
		Slot->CorrectPartID = Tag(TEXT("Part.") + TagSuffix, Report);
		Slot->bIsRequired = true;
		Slot->bDebugMessages = false;
		Slot->InitialPartClass = InitialPart;
		Slot->InitSphereRadius(Radius);
		Slot->SetRelativeLocation(FVector::ZeroVector); // move it in the Blueprint
	}
	SCS->AddNode(Node);
}

static void Compile(UBlueprint* BP)
{
	if (BP)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
	}
}

template <typename T>
static T* CDOOf(UBlueprint* BP)
{
	return (BP && BP->GeneratedClass) ? BP->GeneratedClass->GetDefaultObject<T>() : nullptr;
}

/** Common part defaults: mesh at scale 1, attach point at the mesh origin. */
static ARepairPart* SetupPart(UBlueprint* BP, UStaticMesh* Mesh, const FString& TagSuffix, TArray<FString>& Report)
{
	ARepairPart* CDO = CDOOf<ARepairPart>(BP);
	if (!CDO)
	{
		return nullptr;
	}
	CDO->Modify();
	CDO->PartID = Tag(TEXT("Part.") + TagSuffix, Report);
	CDO->FitTag = Tag(TEXT("Fit.") + TagSuffix, Report);
	CDO->bNeedsOil = false;
	CDO->bIsBroken = false;
	CDO->BrokenMaterial = nullptr;
	if (CDO->PartMesh)
	{
		CDO->PartMesh->Modify();
		if (Mesh)
		{
			CDO->PartMesh->SetStaticMesh(Mesh);
		}
		CDO->PartMesh->SetRelativeScale3D(FVector::OneVector);
	}
	if (CDO->AttachPoint)
	{
		CDO->AttachPoint->Modify();
		CDO->AttachPoint->SetRelativeLocation(FVector::ZeroVector);
		CDO->AttachPoint->SetRelativeRotation(FRotator::ZeroRotator);
	}
	BP->MarkPackageDirty();
	return CDO;
}

void SetupCoffeeGrinder()
{
	TArray<FString> Report;

	UBlueprint* MachineBP = LoadBP(TEXT("BP_CoffeeGrinder"));
	UBlueprint* MechanismBP = LoadBP(TEXT("BP_Grinder_Mechanism"));
	UBlueprint* CogBP = LoadBP(TEXT("BP_Grinder_Cog"));
	UBlueprint* BrokenBP = LoadBP(TEXT("BP_Grinder_Cog_Broken"));
	UBlueprint* CrankBP = LoadBP(TEXT("BP_Grinder_Crank"));
	if (!MachineBP || !MechanismBP || !CogBP || !BrokenBP || !CrankBP)
	{
		FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(TEXT(
			"Repair.SetupCoffeeGrinder: a grinder Blueprint is missing in /Game/Gadgets/CoffeeGrinder.\n"
			"Needed: BP_CoffeeGrinder, BP_Grinder_Mechanism, BP_Grinder_Cog, BP_Grinder_Cog_Broken, BP_Grinder_Crank.")));
		return;
	}

	UStaticMesh* Box = LoadMesh(TEXT("CG_Box"), Report);
	UStaticMesh* Bowl = LoadMesh(TEXT("CG_Bowl"), Report);
	UStaticMesh* Drawer = LoadMesh(TEXT("CG_Drawer_001"), Report);
	UStaticMesh* Grinder = LoadMesh(TEXT("CG_Grinder_002"), Report);
	UStaticMesh* Crush = LoadMesh(TEXT("CG_Crush"), Report);
	UStaticMesh* GoodGearFixed = LoadMesh(TEXT("CG_Gear"), Report);
	UStaticMesh* SpareGear = LoadMesh(TEXT("CG_Gear_001"), Report);
	UStaticMesh* BrokenGear = LoadMesh(TEXT("CG_Broken_Gear"), Report);
	UStaticMesh* Handle = LoadMesh(TEXT("CG_handle"), Report);

	// --- 1. Components: old ones out, new ones in. ---
	ClearComponents(MachineBP);
	ClearComponents(MechanismBP);
	ClearComponents(CogBP);
	ClearComponents(BrokenBP);
	ClearComponents(CrankBP);

	// Parts without slots first (the slots point at their classes).
	Compile(CogBP);
	Compile(BrokenBP);
	Compile(CrankBP);

	// Mechanism = grinder shaft + crush + the good gear, one piece; broken gear and handle sit on it.
	AddMesh(MechanismBP, TEXT("Crush"), Crush, false);
	AddMesh(MechanismBP, TEXT("Gear"), GoodGearFixed, false);
	AddSlot(MechanismBP, TEXT("Slot_Cog"), TEXT("Grinder.Cog"), BrokenBP->GeneratedClass.Get(), 3.f, Report);
	AddSlot(MechanismBP, TEXT("Slot_Crank"), TEXT("Grinder.Crank"), CrankBP->GeneratedClass.Get(), 3.f, Report);
	Compile(MechanismBP);

	// Machine = box + fixed bowl + fixed drawer; the mechanism goes into the bowl.
	AddMesh(MachineBP, TEXT("Bowl"), Bowl, true);
	AddMesh(MachineBP, TEXT("Drawer"), Drawer, true);
	AddSlot(MachineBP, TEXT("Slot_Mechanism"), TEXT("Grinder.Mechanism"), MechanismBP->GeneratedClass.Get(), 6.f, Report);
	Compile(MachineBP);

	// --- 2. Defaults (after compiling, on the new class defaults). ---
	SetupPart(CogBP, SpareGear, TEXT("Grinder.Cog"), Report);

	if (ARepairPart* Broken = SetupPart(BrokenBP, BrokenGear, TEXT("Grinder.Cog"), Report))
	{
		Broken->bIsBroken = true; // its own broken mesh, no broken material needed
	}

	if (ARepairCrank* Crank = Cast<ARepairCrank>(SetupPart(CrankBP, Handle, TEXT("Grinder.Crank"), Report)))
	{
		Crank->TurnAxis = ECrankTurnAxis::SlotZ; // turns around the slot's blue arrow (point it along the shaft)
		Crank->bTurnByWristTwist = false;        // VR: turned in a circle
	}

	SetupPart(MechanismBP, Grinder, TEXT("Grinder.Mechanism"), Report);

	// Machine: only the mesh and the outputs (its tags - it sits on the workbench - stay).
	if (ARepairMachine* Machine = CDOOf<ARepairMachine>(MachineBP))
	{
		Machine->Modify();
		if (Machine->PartMesh && Box)
		{
			Machine->PartMesh->Modify();
			Machine->PartMesh->SetStaticMesh(Box);
			Machine->PartMesh->SetRelativeScale3D(FVector::OneVector);
		}
		Machine->RotatorOutputs.Reset();
		Machine->ActivateWhileRunning.Reset();
		Machine->bUseLight = false;
		MachineBP->MarkPackageDirty();
	}

	TArray<UPackage*> Dirty = {
		MachineBP->GetOutermost(), MechanismBP->GetOutermost(), CogBP->GetOutermost(),
		BrokenBP->GetOutermost(), CrankBP->GetOutermost() };

	// --- 3. Day plan: one spare gear for the grinder. ---
	if (URepairDayPlan* Plan = LoadObject<URepairDayPlan>(nullptr, TEXT("/Game/Blueprints/Repair/DA_DayPlan.DA_DayPlan")))
	{
		bool bChanged = false;
		for (FRepairDayDefinition& Day : Plan->Days)
		{
			for (FRepairDayItem& Item : Day.Items)
			{
				if (Item.Item.Get() == MachineBP->GeneratedClass.Get())
				{
					Plan->Modify();
					Item.SpareParts.Reset();
					Item.SpareParts.Add(TSubclassOf<ARepairPart>(CogBP->GeneratedClass.Get()));
					bChanged = true;
				}
			}
		}
		if (bChanged)
		{
			Plan->MarkPackageDirty();
			Dirty.Add(Plan->GetOutermost());
			Report.Add(TEXT("DA_DayPlan: coffee grinder spare parts = 1 x BP_Grinder_Cog"));
		}
		else
		{
			Report.Add(TEXT("DA_DayPlan: no coffee grinder order found (add it to day 4 by hand)"));
		}
	}

	UEditorLoadingAndSavingUtils::SavePackages(Dirty, false);

	Report.Insert(TEXT("Coffee grinder Blueprints rebuilt and saved."), 0);
	Report.Add(TEXT(""));
	Report.Add(TEXT("Now in the Blueprints (all points start at the mesh origin):"));
	Report.Add(TEXT("- BP_CoffeeGrinder: Slot_Mechanism where the mechanism sits in the bowl."));
	Report.Add(TEXT("- BP_Grinder_Mechanism: Slot_Cog on the crush (broken gear), Slot_Crank on top of the shaft."));
	Report.Add(TEXT("- BP_Grinder_Crank: AttachPoint at the hole of the handle (where it turns)."));
	Report.Add(TEXT("- Running Loop Sound on BP_CoffeeGrinder (Looping on): plays only while the handle turns, once repaired."));
	Report.Add(TEXT("- BP_Grinder_Bowl and BP_Grinder_Bar are not used any more (you can delete them)."));

	FString Text;
	for (const FString& Line : Report)
	{
		UE_LOG(LogTemp, Display, TEXT("[RepairGrinderBuilder] %s"), *Line);
		Text += Line + TEXT("\n");
	}
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text));
}
}
