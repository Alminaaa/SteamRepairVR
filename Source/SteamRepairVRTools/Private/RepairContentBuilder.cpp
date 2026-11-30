// SteamRepairVR - Editor content builder (see RepairContentBuilder.h).
//
// Everything is made of engine basic shapes so it works right away; swap the meshes later
// and move the slots (orange spheres) to the right spots on the new meshes.
// Sizes and offsets below are in centimetres.

#include "RepairContentBuilder.h"

#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factories/BlueprintFactory.h"
#include "Factories/DataAssetFactory.h"
#include "Factories/MaterialInstanceConstantFactoryNew.h"
#include "FileHelpers.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"

#include "RepairDayManager.h"
#include "RepairDayPlan.h"
#include "RepairDebugCharacter.h"
#include "RepairDebugGameMode.h"
#include "RepairCrank.h"
#include "RepairDrawer.h"
#include "RepairEndScreen.h"
#include "RepairGogglesComponent.h"
#include "RepairHatch.h"
#include "RepairInteractButton.h"
#include "RepairMachine.h"
#include "RepairOiler.h"
#include "RepairPart.h"
#include "RepairReturnVolume.h"
#include "RepairScale.h"
#include "RepairScrew.h"
#include "RepairScrewBucket.h"
#include "RepairScrewdriver.h"
#include "RepairSlotComponent.h"
#include "RepairTool.h"
#include "RepairToolWall.h"
#include "RepairTrash.h"
#include "RepairValve.h"
#include "RepairWorkbench.h"

namespace RepairContentBuilder
{
// ------------------------------------------------------------
// Paths
// ------------------------------------------------------------
static const TCHAR* RepairFolder   = TEXT("/Game/Blueprints/Repair");
static const TCHAR* GadgetsFolder  = TEXT("/Game/Gadgets");
static const TCHAR* SharedFolder   = TEXT("/Game/Gadgets/Shared");
static const TCHAR* MaterialFolder = TEXT("/Game/Gadgets/Materials");
static const TCHAR* FPFolder       = TEXT("/Game/Blueprints/Repair/FP");

// ------------------------------------------------------------
// Small helpers
// ------------------------------------------------------------
static IAssetTools& AssetTools()
{
	return FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
}

template <typename T>
static T* FindAsset(const FString& Folder, const FString& Name)
{
	const FString PackageName = Folder / Name;
	const FString ObjectPath = PackageName + TEXT(".") + Name;
	if (T* InMemory = FindObject<T>(nullptr, *ObjectPath))
	{
		return InMemory;
	}
	if (!FPackageName::DoesPackageExist(PackageName))
	{
		return nullptr;
	}
	return LoadObject<T>(nullptr, *ObjectPath);
}

static FGameplayTag Tag(const FString& Name)
{
	if (Name.IsEmpty())
	{
		return FGameplayTag();
	}
	return FGameplayTag::RequestGameplayTag(FName(*Name), false);
}

static UStaticMesh* BasicShape(const FString& Shape)
{
	const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), *Shape, *Shape);
	return LoadObject<UStaticMesh>(nullptr, *Path);
}

static FVector SafeScale(const FVector& SizeCm)
{
	return FVector(FMath::Max(SizeCm.X, 0.01), FMath::Max(SizeCm.Y, 0.01), FMath::Max(SizeCm.Z, 0.01)) / 100.0;
}

// ------------------------------------------------------------
// Definitions
// ------------------------------------------------------------
enum class EAttachMode : uint8
{
	Bottom, // AttachPoint at the bottom of the shape (sits on the slot)
	Native  // keep the C++ default (screws: head, crank: end of the bar)
};

struct FPartDef
{
	FString Name;
	FString Folder;
	UClass* NativeParent = nullptr;
	FString BrokenOf;          // broken variant: name of the good part (child Blueprint)
	FString PartTag;
	FString FitTag;
	FString Shape = TEXT("Cube");
	FVector Size = FVector(10.f);
	EAttachMode Attach = EAttachMode::Bottom;
	bool bBroken = false;
	bool bNeedsOil = false;
	bool bExternal = false;    // already exists elsewhere, only referenced
};

struct FSlotDef
{
	FString Owner;
	FString Name;
	FString TagSuffix;         // "Flashlight.Cog" -> Fit.Flashlight.Cog / Part.Flashlight.Cog
	FString Initial;           // part Blueprint name, empty = slot starts empty
	FVector Offset = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	TArray<FString> BlockedBy;
	float Radius = 5.f;
};

struct FBuildState
{
	TArray<FPartDef> Parts;
	TArray<FSlotDef> Slots;
	TMap<FString, UBlueprint*> Blueprints;
	TSet<FString> Created;
	TArray<UPackage*> Dirty;
	TArray<FString> Report;
	UMaterialInterface* BrokenMaterial = nullptr;

	const FPartDef* FindDef(const FString& Name) const
	{
		return Parts.FindByPredicate([&Name](const FPartDef& D) { return D.Name == Name; });
	}

	UClass* ClassOf(const FString& Name) const
	{
		UBlueprint* const* Found = Blueprints.Find(Name);
		return (Found && *Found) ? (*Found)->GeneratedClass.Get() : nullptr;
	}

	void MarkDirty(UObject* Asset)
	{
		if (Asset)
		{
			Asset->MarkPackageDirty();
			Dirty.AddUnique(Asset->GetOutermost());
		}
	}
};

// Adds a part definition. TagName = "Flashlight.Cog" -> Part.Flashlight.Cog / Fit.Flashlight.Cog
static FPartDef& AddPart(FBuildState& S, const FString& Folder, const FString& Name, UClass* Parent,
	const FString& TagName, const FString& Shape, const FVector& Size)
{
	FPartDef& D = S.Parts.AddDefaulted_GetRef();
	D.Name = Name;
	D.Folder = Folder;
	D.NativeParent = Parent;
	D.PartTag = TagName.IsEmpty() ? FString() : TEXT("Part.") + TagName;
	D.FitTag = TagName.IsEmpty() ? FString() : TEXT("Fit.") + TagName;
	D.Shape = Shape;
	D.Size = Size;
	return D;
}

static void AddBroken(FBuildState& S, const FString& GoodName)
{
	const FPartDef* Good = S.FindDef(GoodName);
	if (!Good)
	{
		return;
	}
	FPartDef Copy = *Good;
	Copy.Name = GoodName + TEXT("_Broken");
	Copy.BrokenOf = GoodName;
	Copy.bBroken = true;
	S.Parts.Add(Copy);
}

static FSlotDef& AddSlot(FBuildState& S, const FString& Owner, const FString& Name, const FString& TagSuffix,
	const FString& Initial, const FVector& Offset)
{
	FSlotDef& D = S.Slots.AddDefaulted_GetRef();
	D.Owner = Owner;
	D.Name = Name;
	D.TagSuffix = TagSuffix;
	D.Initial = Initial;
	D.Offset = Offset;
	return D;
}

static FPartDef& AddGadget(FBuildState& S, const FString& Folder, const FString& Name, UClass* Parent,
	const FString& Shape, const FVector& Size)
{
	FPartDef& D = AddPart(S, Folder, Name, Parent, FString(), Shape, Size);
	D.FitTag = TEXT("Fit.Workbench"); // sits on the workbench
	return D;
}

// ------------------------------------------------------------
// The six gadgets
// ------------------------------------------------------------
static void DefineGadgets(FBuildState& S)
{
	const FString Screw = TEXT("BP_Screw");
	const FString Bolt = TEXT("BP_Bolt");
	const FString ScrewTag = TEXT("Screw.Small");
	const FString BoltTag = TEXT("Bolt.Small");

	// Shared fasteners
	{
		FPartDef& D = S.Parts.AddDefaulted_GetRef();
		D.Name = Screw;
		D.Folder = FString(RepairFolder) / TEXT("Test");
		D.bExternal = true;
	}
	{
		FPartDef& D = AddPart(S, SharedFolder, Bolt, ARepairScrew::StaticClass(), BoltTag, TEXT("Cylinder"), FVector(3.f, 3.f, 4.f));
		D.Attach = EAttachMode::Native;
	}

	// ---------- 1. Hand crank flashlight ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("Flashlight");
		AddGadget(S, F, TEXT("BP_Flashlight"), ARepairMachine::StaticClass(), TEXT("Cube"), FVector(24.f, 10.f, 10.f));
		AddPart(S, F, TEXT("BP_Flashlight_Handle"), ARepairPart::StaticClass(), TEXT("Flashlight.Handle"), TEXT("Cube"), FVector(10.f, 3.f, 3.f));
		AddPart(S, F, TEXT("BP_Flashlight_Crank"), ARepairCrank::StaticClass(), TEXT("Flashlight.Crank"), TEXT("Cube"), FVector(2.f, 10.f, 2.f)).Attach = EAttachMode::Native;
		AddPart(S, F, TEXT("BP_Flashlight_Bulb"), ARepairPart::StaticClass(), TEXT("Flashlight.Bulb"), TEXT("Sphere"), FVector(5.f));
		AddPart(S, F, TEXT("BP_Flashlight_Plate"), ARepairPart::StaticClass(), TEXT("Flashlight.Plate"), TEXT("Cube"), FVector(14.f, 9.f, 1.f));
		AddPart(S, F, TEXT("BP_Flashlight_Mechanism"), ARepairPart::StaticClass(), TEXT("Flashlight.Mechanism"), TEXT("Cube"), FVector(12.f, 7.f, 2.f));
		AddPart(S, F, TEXT("BP_Flashlight_Cog"), ARepairPart::StaticClass(), TEXT("Flashlight.Cog"), TEXT("Cylinder"), FVector(3.f, 3.f, 1.f));
		AddBroken(S, TEXT("BP_Flashlight_Cog"));

		AddSlot(S, TEXT("BP_Flashlight"), TEXT("Slot_Handle"), TEXT("Flashlight.Handle"), TEXT("BP_Flashlight_Handle"), FVector(-8.f, 0.f, 5.f));
		AddSlot(S, TEXT("BP_Flashlight"), TEXT("Slot_Crank"), TEXT("Flashlight.Crank"), TEXT("BP_Flashlight_Crank"), FVector(-6.f, 5.f, 0.f));
		AddSlot(S, TEXT("BP_Flashlight"), TEXT("Slot_Bulb"), TEXT("Flashlight.Bulb"), TEXT("BP_Flashlight_Bulb"), FVector(12.f, 0.f, -2.5f));
		AddSlot(S, TEXT("BP_Flashlight"), TEXT("Slot_Plate"), TEXT("Flashlight.Plate"), TEXT("BP_Flashlight_Plate"), FVector(4.f, 0.f, 5.f));
		AddSlot(S, TEXT("BP_Flashlight"), TEXT("Slot_Mechanism"), TEXT("Flashlight.Mechanism"), TEXT("BP_Flashlight_Mechanism"), FVector(4.f, 0.f, 2.f)).BlockedBy = { TEXT("Slot_Plate") };

		AddSlot(S, TEXT("BP_Flashlight_Plate"), TEXT("Slot_Screw1"), ScrewTag, Screw, FVector(6.f, 3.5f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Flashlight_Plate"), TEXT("Slot_Screw2"), ScrewTag, Screw, FVector(6.f, -3.5f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Flashlight_Plate"), TEXT("Slot_Screw3"), ScrewTag, Screw, FVector(-6.f, 3.5f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Flashlight_Plate"), TEXT("Slot_Screw4"), ScrewTag, Screw, FVector(-6.f, -3.5f, 0.5f)).Radius = 3.f;

		AddSlot(S, TEXT("BP_Flashlight_Mechanism"), TEXT("Slot_Cog1"), TEXT("Flashlight.Cog"), TEXT("BP_Flashlight_Cog"), FVector(-4.f, 0.f, 1.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Flashlight_Mechanism"), TEXT("Slot_Cog2"), TEXT("Flashlight.Cog"), TEXT("BP_Flashlight_Cog"), FVector(0.f, 0.f, 1.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Flashlight_Mechanism"), TEXT("Slot_Cog3"), TEXT("Flashlight.Cog"), TEXT("BP_Flashlight_Cog_Broken"), FVector(4.f, 0.f, 1.f)).Radius = 3.f;
	}

	// ---------- 2. Wound up music box ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("MusicBox");
		AddGadget(S, F, TEXT("BP_MusicBox"), ARepairMachine::StaticClass(), TEXT("Cube"), FVector(20.f, 20.f, 10.f));
		AddPart(S, F, TEXT("BP_MusicBox_PedestalLid"), ARepairPart::StaticClass(), TEXT("MusicBox.PedestalLid"), TEXT("Cube"), FVector(20.f, 20.f, 1.5f));
		AddPart(S, F, TEXT("BP_MusicBox_Cage"), ARepairPart::StaticClass(), TEXT("MusicBox.Cage"), TEXT("Cylinder"), FVector(14.f, 14.f, 18.f));
		AddPart(S, F, TEXT("BP_MusicBox_BirdStand"), ARepairPart::StaticClass(), TEXT("MusicBox.BirdStand"), TEXT("Cylinder"), FVector(2.f, 2.f, 10.f));
		AddPart(S, F, TEXT("BP_MusicBox_Bird"), ARepairPart::StaticClass(), TEXT("MusicBox.Bird"), TEXT("Sphere"), FVector(4.f));
		AddPart(S, F, TEXT("BP_MusicBox_Drum"), ARepairPart::StaticClass(), TEXT("MusicBox.Drum"), TEXT("Cylinder"), FVector(4.f, 4.f, 8.f));
		AddBroken(S, TEXT("BP_MusicBox_Drum"));
		AddPart(S, F, TEXT("BP_MusicBox_Pin"), ARepairPart::StaticClass(), TEXT("MusicBox.Pin"), TEXT("Cube"), FVector(6.f, 1.f, 1.f));
		AddPart(S, F, TEXT("BP_MusicBox_Crank"), ARepairCrank::StaticClass(), TEXT("MusicBox.Crank"), TEXT("Cube"), FVector(2.f, 10.f, 2.f)).Attach = EAttachMode::Native;

		AddSlot(S, TEXT("BP_MusicBox"), TEXT("Slot_PedestalLid"), TEXT("MusicBox.PedestalLid"), TEXT("BP_MusicBox_PedestalLid"), FVector(0.f, 0.f, 5.f));
		AddSlot(S, TEXT("BP_MusicBox"), TEXT("Slot_Drum"), TEXT("MusicBox.Drum"), TEXT("BP_MusicBox_Drum_Broken"), FVector(0.f, -4.f, -2.f)).BlockedBy = { TEXT("Slot_PedestalLid") };
		AddSlot(S, TEXT("BP_MusicBox"), TEXT("Slot_Pin"), TEXT("MusicBox.Pin"), TEXT("BP_MusicBox_Pin"), FVector(0.f, 4.f, -2.f)).BlockedBy = { TEXT("Slot_PedestalLid") };
		AddSlot(S, TEXT("BP_MusicBox"), TEXT("Slot_Crank"), TEXT("MusicBox.Crank"), TEXT("BP_MusicBox_Crank"), FVector(0.f, 10.f, 0.f));

		AddSlot(S, TEXT("BP_MusicBox_PedestalLid"), TEXT("Slot_Screw1"), ScrewTag, Screw, FVector(8.5f, 8.5f, 0.75f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_MusicBox_PedestalLid"), TEXT("Slot_Screw2"), ScrewTag, Screw, FVector(-8.5f, -8.5f, 0.75f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_MusicBox_PedestalLid"), TEXT("Slot_BirdStand"), TEXT("MusicBox.BirdStand"), TEXT("BP_MusicBox_BirdStand"), FVector(0.f, 0.f, 0.75f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_MusicBox_PedestalLid"), TEXT("Slot_Cage"), TEXT("MusicBox.Cage"), TEXT("BP_MusicBox_Cage"), FVector(0.f, 0.f, 0.75f)).Radius = 8.f;
		AddSlot(S, TEXT("BP_MusicBox_BirdStand"), TEXT("Slot_Bird"), TEXT("MusicBox.Bird"), TEXT("BP_MusicBox_Bird"), FVector(0.f, 0.f, 5.f)).Radius = 3.f;
	}

	// ---------- 3. Automatic plant waterer ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("PlantWaterer");
		AddGadget(S, F, TEXT("BP_PlantWaterer"), ARepairMachine::StaticClass(), TEXT("Cube"), FVector(30.f, 20.f, 6.f));
		AddPart(S, F, TEXT("BP_Waterer_Bottom"), ARepairPart::StaticClass(), TEXT("Waterer.Bottom"), TEXT("Cylinder"), FVector(14.f, 14.f, 2.f));
		AddPart(S, F, TEXT("BP_Waterer_Filter"), ARepairPart::StaticClass(), TEXT("Waterer.Filter"), TEXT("Cylinder"), FVector(12.f, 12.f, 0.5f));
		AddBroken(S, TEXT("BP_Waterer_Filter"));
		AddPart(S, F, TEXT("BP_Waterer_Lid"), ARepairPart::StaticClass(), TEXT("Waterer.Lid"), TEXT("Cylinder"), FVector(14.f, 14.f, 1.f));
		AddPart(S, F, TEXT("BP_Waterer_GlassTank"), ARepairPart::StaticClass(), TEXT("Waterer.GlassTank"), TEXT("Cylinder"), FVector(12.f, 12.f, 16.f));
		AddPart(S, F, TEXT("BP_Waterer_Plant"), ARepairPart::StaticClass(), TEXT("Waterer.Plant"), TEXT("Cone"), FVector(6.f, 6.f, 8.f));
		AddPart(S, F, TEXT("BP_Waterer_WaterTank"), ARepairPart::StaticClass(), TEXT("Waterer.WaterTank"), TEXT("Cylinder"), FVector(8.f, 8.f, 14.f));
		AddPart(S, F, TEXT("BP_Waterer_Pipes"), ARepairPart::StaticClass(), TEXT("Waterer.Pipes"), TEXT("Cube"), FVector(16.f, 2.f, 2.f));
		AddPart(S, F, TEXT("BP_Waterer_Gauge"), ARepairPart::StaticClass(), TEXT("Waterer.Gauge"), TEXT("Cylinder"), FVector(5.f, 5.f, 1.f));
		AddPart(S, F, TEXT("BP_Waterer_Valve"), ARepairValve::StaticClass(), TEXT("Waterer.Valve"), TEXT("Cylinder"), FVector(4.f, 4.f, 2.f));

		AddSlot(S, TEXT("BP_PlantWaterer"), TEXT("Slot_Bottom"), TEXT("Waterer.Bottom"), TEXT("BP_Waterer_Bottom"), FVector(-6.f, 0.f, 3.f)).Radius = 6.f;
		AddSlot(S, TEXT("BP_PlantWaterer"), TEXT("Slot_WaterTank"), TEXT("Waterer.WaterTank"), TEXT("BP_Waterer_WaterTank"), FVector(9.f, -5.f, 3.f));
		AddSlot(S, TEXT("BP_PlantWaterer"), TEXT("Slot_Pipes"), TEXT("Waterer.Pipes"), TEXT("BP_Waterer_Pipes"), FVector(2.f, 0.f, 20.f));
		AddSlot(S, TEXT("BP_PlantWaterer"), TEXT("Slot_Gauge"), TEXT("Waterer.Gauge"), TEXT("BP_Waterer_Gauge"), FVector(5.f, 6.f, 3.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_PlantWaterer"), TEXT("Slot_Valve"), TEXT("Waterer.Valve"), TEXT("BP_Waterer_Valve"), FVector(12.f, 6.f, 3.f)).Radius = 3.f;

		AddSlot(S, TEXT("BP_Waterer_Bottom"), TEXT("Slot_Filter"), TEXT("Waterer.Filter"), TEXT("BP_Waterer_Filter_Broken"), FVector(0.f, 0.f, 1.f)).BlockedBy = { TEXT("Slot_Lid") };
		AddSlot(S, TEXT("BP_Waterer_Bottom"), TEXT("Slot_Lid"), TEXT("Waterer.Lid"), TEXT("BP_Waterer_Lid"), FVector(0.f, 0.f, 1.5f));

		AddSlot(S, TEXT("BP_Waterer_Lid"), TEXT("Slot_Bolt1"), BoltTag, Bolt, FVector(6.5f, 0.f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Waterer_Lid"), TEXT("Slot_Bolt2"), BoltTag, Bolt, FVector(-6.5f, 0.f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Waterer_Lid"), TEXT("Slot_Bolt3"), BoltTag, Bolt, FVector(0.f, 6.5f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Waterer_Lid"), TEXT("Slot_Bolt4"), BoltTag, Bolt, FVector(0.f, -6.5f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Waterer_Lid"), TEXT("Slot_GlassTank"), TEXT("Waterer.GlassTank"), TEXT("BP_Waterer_GlassTank"), FVector(0.f, 0.f, 0.5f)).Radius = 6.f;
		AddSlot(S, TEXT("BP_Waterer_GlassTank"), TEXT("Slot_Plant"), TEXT("Waterer.Plant"), TEXT("BP_Waterer_Plant"), FVector(0.f, 0.f, -8.f));
	}

	// ---------- 4. Mechanical weighing scale ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("Scale");
		AddGadget(S, F, TEXT("BP_Scale"), ARepairScale::StaticClass(), TEXT("Cube"), FVector(24.f, 24.f, 10.f));
		AddPart(S, F, TEXT("BP_Scale_BottomScale"), ARepairPart::StaticClass(), TEXT("Scale.BottomScale"), TEXT("Cube"), FVector(28.f, 28.f, 1.f));
		AddPart(S, F, TEXT("BP_Scale_Springs"), ARepairPart::StaticClass(), TEXT("Scale.Springs"), TEXT("Cube"), FVector(16.f, 16.f, 4.f)).bNeedsOil = true;
		AddPart(S, F, TEXT("BP_Scale_TopScale"), ARepairPart::StaticClass(), TEXT("Scale.TopScale"), TEXT("Cube"), FVector(24.f, 24.f, 1.f));
		AddPart(S, F, TEXT("BP_Scale_MeterRod"), ARepairPart::StaticClass(), TEXT("Scale.MeterRod"), TEXT("Cylinder"), FVector(2.f, 2.f, 12.f));
		AddPart(S, F, TEXT("BP_Scale_Meter"), ARepairPart::StaticClass(), TEXT("Scale.Meter"), TEXT("Cylinder"), FVector(10.f, 10.f, 2.f));

		AddSlot(S, TEXT("BP_Scale"), TEXT("Slot_BottomScale"), TEXT("Scale.BottomScale"), TEXT("BP_Scale_BottomScale"), FVector(0.f, 0.f, -5.f)).Radius = 8.f;
		AddSlot(S, TEXT("BP_Scale"), TEXT("Slot_Springs"), TEXT("Scale.Springs"), TEXT("BP_Scale_Springs"), FVector(0.f, 0.f, -3.f)).BlockedBy = { TEXT("Slot_BottomScale") };
		AddSlot(S, TEXT("BP_Scale"), TEXT("Slot_TopScale"), TEXT("Scale.TopScale"), TEXT("BP_Scale_TopScale"), FVector(0.f, 0.f, 5.f)).Radius = 8.f;
		AddSlot(S, TEXT("BP_Scale"), TEXT("Slot_MeterRod"), TEXT("Scale.MeterRod"), TEXT("BP_Scale_MeterRod"), FVector(14.f, 0.f, -5.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Scale_MeterRod"), TEXT("Slot_Meter"), TEXT("Scale.Meter"), TEXT("BP_Scale_Meter"), FVector(0.f, 0.f, 6.f)).Radius = 4.f;

		AddSlot(S, TEXT("BP_Scale_BottomScale"), TEXT("Slot_Screw1"), ScrewTag, Screw, FVector(13.f, 13.f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Scale_BottomScale"), TEXT("Slot_Screw2"), ScrewTag, Screw, FVector(13.f, -13.f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Scale_BottomScale"), TEXT("Slot_Screw3"), ScrewTag, Screw, FVector(-13.f, 13.f, 0.5f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_Scale_BottomScale"), TEXT("Slot_Screw4"), ScrewTag, Screw, FVector(-13.f, -13.f, 0.5f)).Radius = 3.f;
	}

	// ---------- 5. Periscope ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("Periscope");
		AddGadget(S, F, TEXT("BP_Periscope"), ARepairMachine::StaticClass(), TEXT("Cube"), FVector(10.f, 10.f, 4.f));
		AddPart(S, F, TEXT("BP_Periscope_Pipe1"), ARepairPart::StaticClass(), TEXT("Periscope.Pipe1"), TEXT("Cylinder"), FVector(6.f, 6.f, 20.f));
		AddPart(S, F, TEXT("BP_Periscope_Pipe2"), ARepairPart::StaticClass(), TEXT("Periscope.Pipe2"), TEXT("Cylinder"), FVector(6.f, 6.f, 20.f));
		AddPart(S, F, TEXT("BP_Periscope_Pipe3"), ARepairPart::StaticClass(), TEXT("Periscope.Pipe3"), TEXT("Cylinder"), FVector(6.f, 6.f, 20.f));
		AddPart(S, F, TEXT("BP_Periscope_TopLens"), ARepairPart::StaticClass(), TEXT("Periscope.TopLens"), TEXT("Cylinder"), FVector(5.f, 5.f, 1.f));
		AddPart(S, F, TEXT("BP_Periscope_BottomLens"), ARepairPart::StaticClass(), TEXT("Periscope.BottomLens"), TEXT("Cylinder"), FVector(5.f, 5.f, 1.f));
		AddPart(S, F, TEXT("BP_Periscope_Mirror"), ARepairPart::StaticClass(), TEXT("Periscope.Mirror"), TEXT("Cube"), FVector(4.f, 4.f, 0.5f));
		AddBroken(S, TEXT("BP_Periscope_Mirror"));

		AddSlot(S, TEXT("BP_Periscope"), TEXT("Slot_Pipe1"), TEXT("Periscope.Pipe1"), TEXT("BP_Periscope_Pipe1"), FVector(0.f, 0.f, 2.f));

		FSlotDef& BottomLens = AddSlot(S, TEXT("BP_Periscope_Pipe1"), TEXT("Slot_BottomLens"), TEXT("Periscope.BottomLens"), TEXT("BP_Periscope_BottomLens"), FVector(3.f, 0.f, -6.f));
		BottomLens.Rotation = FRotator(-90.f, 0.f, 0.f);
		BottomLens.Radius = 3.f;
		AddSlot(S, TEXT("BP_Periscope_Pipe1"), TEXT("Slot_MirrorBottom"), TEXT("Periscope.Mirror"), TEXT("BP_Periscope_Mirror_Broken"), FVector(0.f, 0.f, -6.f)).BlockedBy = { TEXT("Slot_BottomLens") };
		AddSlot(S, TEXT("BP_Periscope_Pipe1"), TEXT("Slot_Pipe2"), TEXT("Periscope.Pipe2"), TEXT("BP_Periscope_Pipe2"), FVector(0.f, 0.f, 10.f));
		AddSlot(S, TEXT("BP_Periscope_Pipe2"), TEXT("Slot_Pipe3"), TEXT("Periscope.Pipe3"), TEXT("BP_Periscope_Pipe3"), FVector(0.f, 0.f, 10.f));

		FSlotDef& TopLens = AddSlot(S, TEXT("BP_Periscope_Pipe3"), TEXT("Slot_TopLens"), TEXT("Periscope.TopLens"), TEXT("BP_Periscope_TopLens"), FVector(-3.f, 0.f, 6.f));
		TopLens.Rotation = FRotator(90.f, 0.f, 0.f);
		TopLens.Radius = 3.f;
		AddSlot(S, TEXT("BP_Periscope_Pipe3"), TEXT("Slot_MirrorTop"), TEXT("Periscope.Mirror"), TEXT("BP_Periscope_Mirror_Broken"), FVector(0.f, 0.f, 6.f)).BlockedBy = { TEXT("Slot_TopLens") };
	}

	// ---------- 6. Manual coffee grinder ----------
	{
		const FString F = FString(GadgetsFolder) / TEXT("CoffeeGrinder");
		AddGadget(S, F, TEXT("BP_CoffeeGrinder"), ARepairMachine::StaticClass(), TEXT("Cube"), FVector(14.f, 14.f, 18.f));
		AddPart(S, F, TEXT("BP_Grinder_Bowl"), ARepairPart::StaticClass(), TEXT("Grinder.Bowl"), TEXT("Cylinder"), FVector(9.f, 9.f, 5.f));
		AddPart(S, F, TEXT("BP_Grinder_Bar"), ARepairPart::StaticClass(), TEXT("Grinder.Bar"), TEXT("Cube"), FVector(2.f, 2.f, 12.f));
		AddPart(S, F, TEXT("BP_Grinder_Mechanism"), ARepairPart::StaticClass(), TEXT("Grinder.Mechanism"), TEXT("Cube"), FVector(12.f, 12.f, 3.f));
		AddPart(S, F, TEXT("BP_Grinder_Cog"), ARepairPart::StaticClass(), TEXT("Grinder.Cog"), TEXT("Cylinder"), FVector(3.5f, 3.5f, 1.f)).bNeedsOil = true;
		AddBroken(S, TEXT("BP_Grinder_Cog"));
		AddPart(S, F, TEXT("BP_Grinder_Crank"), ARepairCrank::StaticClass(), TEXT("Grinder.Crank"), TEXT("Cube"), FVector(2.f, 10.f, 2.f)).Attach = EAttachMode::Native;

		AddSlot(S, TEXT("BP_CoffeeGrinder"), TEXT("Slot_Bowl"), TEXT("Grinder.Bowl"), TEXT("BP_Grinder_Bowl"), FVector(0.f, 0.f, 9.f)).Radius = 5.f;
		AddSlot(S, TEXT("BP_CoffeeGrinder"), TEXT("Slot_Bar1"), TEXT("Grinder.Bar"), TEXT("BP_Grinder_Bar"), FVector(6.f, 0.f, 9.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_CoffeeGrinder"), TEXT("Slot_Bar2"), TEXT("Grinder.Bar"), TEXT("BP_Grinder_Bar"), FVector(-6.f, 0.f, 9.f)).Radius = 3.f;
		AddSlot(S, TEXT("BP_CoffeeGrinder"), TEXT("Slot_Mechanism"), TEXT("Grinder.Mechanism"), TEXT("BP_Grinder_Mechanism"), FVector(0.f, 0.f, 3.f)).BlockedBy = { TEXT("Slot_Bar1"), TEXT("Slot_Bar2") };

		AddSlot(S, TEXT("BP_Grinder_Bar"), TEXT("Slot_Screw"), ScrewTag, Screw, FVector(0.f, 0.f, 6.f)).Radius = 3.f;

		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Cog1"), TEXT("Grinder.Cog"), TEXT("BP_Grinder_Cog"), FVector(-4.f, -4.f, 1.5f)).Radius = 2.5f;
		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Cog2"), TEXT("Grinder.Cog"), TEXT("BP_Grinder_Cog_Broken"), FVector(0.f, -4.f, 1.5f)).Radius = 2.5f;
		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Cog3"), TEXT("Grinder.Cog"), TEXT("BP_Grinder_Cog"), FVector(4.f, -4.f, 1.5f)).Radius = 2.5f;
		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Cog4"), TEXT("Grinder.Cog"), TEXT("BP_Grinder_Cog_Broken"), FVector(-4.f, 4.f, 1.5f)).Radius = 2.5f;
		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Cog5"), TEXT("Grinder.Cog"), TEXT("BP_Grinder_Cog"), FVector(4.f, 4.f, 1.5f)).Radius = 2.5f;
		AddSlot(S, TEXT("BP_Grinder_Mechanism"), TEXT("Slot_Crank"), TEXT("Grinder.Crank"), TEXT("BP_Grinder_Crank"), FVector(0.f, 0.f, 1.5f)).Radius = 3.f;
	}
}

// Machine behaviour (after the class defaults are set)
static FRepairRotatorOutput Rotator(const TCHAR* Target, const FVector& Axis, float CrankRatio, float DegreesPerSecond)
{
	FRepairRotatorOutput R;
	R.TargetName = FName(Target);
	R.LocalAxis = Axis;
	R.CrankRatio = CrankRatio;
	R.DegreesPerSecond = DegreesPerSecond;
	return R;
}

static void ConfigureMachine(const FString& Name, ARepairMachine* M)
{
	const FVector Up(0.f, 0.f, 1.f);
	if (Name == TEXT("BP_Flashlight"))
	{
		M->bUseLight = true;
		M->Light->SetRelativeLocation(FVector(14.f / 0.24f, 0.f, 0.f)); // in front of the bulb
		M->RotatorOutputs = {
			Rotator(TEXT("Slot_Cog1"), Up, 1.f, 0.f),
			Rotator(TEXT("Slot_Cog2"), Up, -1.f, 0.f),
			Rotator(TEXT("Slot_Cog3"), Up, 1.f, 0.f) };
	}
	else if (Name == TEXT("BP_MusicBox"))
	{
		M->RotatorOutputs = {
			Rotator(TEXT("Slot_Bird"), Up, 2.f, 0.f),
			Rotator(TEXT("Slot_Drum"), Up, 1.f, 0.f) };
	}
	else if (Name == TEXT("BP_PlantWaterer"))
	{
		M->ActivationRunTime = 3.f;
		M->RotatorOutputs = { Rotator(TEXT("Slot_Gauge"), Up, 0.f, 120.f) };
		M->ActivateWhileRunning = { FName(TEXT("Spray")) };
	}
	else if (Name == TEXT("BP_CoffeeGrinder"))
	{
		M->RotatorOutputs = {
			Rotator(TEXT("Slot_Cog1"), Up, 1.f, 0.f),
			Rotator(TEXT("Slot_Cog2"), Up, -1.f, 0.f),
			Rotator(TEXT("Slot_Cog3"), Up, 1.f, 0.f),
			Rotator(TEXT("Slot_Cog4"), Up, -1.f, 0.f),
			Rotator(TEXT("Slot_Cog5"), Up, 1.f, 0.f) };
	}
	else if (ARepairScale* Scale = Cast<ARepairScale>(M))
	{
		Scale->NeedleName = TEXT("Needle");
		Scale->NeedleAxis = Up;
		Scale->DegreesPerKg = 30.f;
		Scale->WeighArea->SetRelativeLocation(FVector(0.f, 0.f, 12.f / 0.1f)); // just above the top plate
		Scale->WeighArea->SetBoxExtent(FVector(12.f, 12.f, 6.f));
	}
}

// Extra components that are not slots
static void AddExtraComponents(const FString& Name, UBlueprint* BP, const FVector& OwnerSize)
{
	USimpleConstructionScript* SCS = BP->SimpleConstructionScript;
	if (!SCS)
	{
		return;
	}
	const FVector Scale = SafeScale(OwnerSize);

	if (Name == TEXT("BP_PlantWaterer"))
	{
		// Spray effect above the dome (assign the Niagara system in the Blueprint).
		USCS_Node* Node = SCS->CreateNode(UNiagaraComponent::StaticClass(), TEXT("Spray"));
		if (UNiagaraComponent* Spray = Cast<UNiagaraComponent>(Node->ComponentTemplate))
		{
			Spray->SetAutoActivate(false);
			Spray->SetRelativeLocation(FVector(-6.f, 0.f, 30.f) / Scale);
		}
		SCS->AddNode(Node);
	}
	else if (Name == TEXT("BP_Scale_Meter"))
	{
		// Needle pivot on the meter face + the visible needle bar.
		USCS_Node* Pivot = SCS->CreateNode(USceneComponent::StaticClass(), TEXT("Needle"));
		if (USceneComponent* PivotComp = Cast<USceneComponent>(Pivot->ComponentTemplate))
		{
			PivotComp->SetRelativeLocation(FVector(0.f, 0.f, 1.1f) / Scale);
		}
		SCS->AddNode(Pivot);

		USCS_Node* Bar = SCS->CreateNode(UStaticMeshComponent::StaticClass(), TEXT("NeedleMesh"));
		if (UStaticMeshComponent* BarComp = Cast<UStaticMeshComponent>(Bar->ComponentTemplate))
		{
			BarComp->SetStaticMesh(BasicShape(TEXT("Cube")));
			BarComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BarComp->SetRelativeLocation(FVector(2.f, 0.f, 0.15f) / Scale);
			BarComp->SetRelativeScale3D(FVector(0.04f, 0.004f, 0.003f) / Scale);
		}
		Pivot->AddChildNode(Bar);
	}
}

// ------------------------------------------------------------
// Passes
// ------------------------------------------------------------
static UBlueprint* CreateBlueprintAsset(UClass* Parent, const FString& Folder, const FString& Name)
{
	UBlueprintFactory* Factory = NewObject<UBlueprintFactory>();
	Factory->ParentClass = Parent;
	return Cast<UBlueprint>(AssetTools().CreateAsset(Name, Folder, UBlueprint::StaticClass(), Factory));
}

static void PassCreateBlueprints(FBuildState& S)
{
	for (const FPartDef& D : S.Parts)
	{
		if (UBlueprint* Existing = FindAsset<UBlueprint>(D.Folder, D.Name))
		{
			S.Blueprints.Add(D.Name, Existing);
			if (!D.bExternal)
			{
				S.Report.Add(FString::Printf(TEXT("kept (already exists): %s"), *D.Name));
			}
			continue;
		}
		if (D.bExternal)
		{
			S.Report.Add(FString::Printf(TEXT("MISSING: %s/%s (needed for screw slots)"), *D.Folder, *D.Name));
			continue;
		}

		UClass* Parent = D.NativeParent;
		if (!D.BrokenOf.IsEmpty())
		{
			Parent = S.ClassOf(D.BrokenOf);
		}
		if (!Parent)
		{
			S.Report.Add(FString::Printf(TEXT("ERROR: no parent class for %s"), *D.Name));
			continue;
		}

		UBlueprint* BP = CreateBlueprintAsset(Parent, D.Folder, D.Name);
		if (!BP)
		{
			S.Report.Add(FString::Printf(TEXT("ERROR: could not create %s"), *D.Name));
			continue;
		}
		S.Blueprints.Add(D.Name, BP);
		S.Created.Add(D.Name);
		S.MarkDirty(BP);
	}
}

static void PassAddSlots(FBuildState& S)
{
	// Owners that are new get their slots (+ extra components), then compile.
	TSet<FString> Owners;
	for (const FSlotDef& Slot : S.Slots)
	{
		Owners.Add(Slot.Owner);
	}
	Owners.Add(TEXT("BP_PlantWaterer"));
	Owners.Add(TEXT("BP_Scale_Meter"));

	for (const FString& OwnerName : Owners)
	{
		if (!S.Created.Contains(OwnerName))
		{
			continue;
		}
		UBlueprint* BP = S.Blueprints.FindRef(OwnerName);
		const FPartDef* OwnerDef = S.FindDef(OwnerName);
		if (!BP || !OwnerDef || !BP->SimpleConstructionScript)
		{
			continue;
		}
		const FVector OwnerScale = SafeScale(OwnerDef->Size);

		for (const FSlotDef& Slot : S.Slots)
		{
			if (Slot.Owner != OwnerName)
			{
				continue;
			}
			USCS_Node* Node = BP->SimpleConstructionScript->CreateNode(URepairSlotComponent::StaticClass(), FName(*Slot.Name));
			URepairSlotComponent* T = Cast<URepairSlotComponent>(Node->ComponentTemplate);
			if (T)
			{
				T->AcceptedFitTag = Tag(TEXT("Fit.") + Slot.TagSuffix);
				T->CorrectPartID = Tag(TEXT("Part.") + Slot.TagSuffix);
				T->bIsRequired = true;
				T->bDebugMessages = false;
				for (const FString& Blocker : Slot.BlockedBy)
				{
					T->BlockedBySlots.Add(FName(*Blocker));
				}
				if (!Slot.Initial.IsEmpty())
				{
					T->InitialPartClass = S.ClassOf(Slot.Initial);
					if (!T->InitialPartClass)
					{
						S.Report.Add(FString::Printf(TEXT("WARNING: %s.%s: part %s not found"), *OwnerName, *Slot.Name, *Slot.Initial));
					}
				}
				T->InitSphereRadius(Slot.Radius);
				// Slots sit under the scaled root mesh: divide the cm offset by the mesh scale.
				T->SetRelativeLocation(Slot.Offset / OwnerScale);
				T->SetRelativeRotation(Slot.Rotation);
				if (!T->AcceptedFitTag.IsValid() || !T->CorrectPartID.IsValid())
				{
					S.Report.Add(FString::Printf(TEXT("WARNING: tag missing for %s.%s (%s)"), *OwnerName, *Slot.Name, *Slot.TagSuffix));
				}
			}
			BP->SimpleConstructionScript->AddNode(Node);
		}

		AddExtraComponents(OwnerName, BP, OwnerDef->Size);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		S.MarkDirty(BP);
	}
}

static void ConfigureDefaults(FBuildState& S, const FPartDef& D, UBlueprint* BP)
{
	ARepairPart* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject<ARepairPart>() : nullptr;
	if (!CDO)
	{
		return;
	}
	CDO->Modify();
	CDO->PartID = Tag(D.PartTag);
	CDO->FitTag = Tag(D.FitTag);
	CDO->bIsBroken = D.bBroken;
	CDO->BrokenMaterial = D.bBroken ? S.BrokenMaterial : nullptr;
	CDO->bNeedsOil = D.bNeedsOil;
	CDO->bDebugSlotSearch = false;

	if (CDO->PartMesh)
	{
		CDO->PartMesh->Modify();
		if (UStaticMesh* Mesh = BasicShape(D.Shape))
		{
			CDO->PartMesh->SetStaticMesh(Mesh);
		}
		CDO->PartMesh->SetRelativeScale3D(SafeScale(D.Size));
	}
	if (D.Attach == EAttachMode::Bottom && CDO->AttachPoint)
	{
		CDO->AttachPoint->Modify();
		CDO->AttachPoint->SetRelativeLocation(FVector(0.f, 0.f, -50.f)); // bottom face of the basic shape
	}

	if (ARepairScrew* Screw = Cast<ARepairScrew>(CDO))
	{
		Screw->RequiredToolTag = Tag(D.Name == TEXT("BP_Bolt") ? TEXT("Tool.Wrench") : TEXT("Tool.Screwdriver"));
	}
	if (ARepairMachine* Machine = Cast<ARepairMachine>(CDO))
	{
		ConfigureMachine(D.Name, Machine);
	}
	S.MarkDirty(BP);
}

static void PassConfigureDefaults(FBuildState& S)
{
	for (const FPartDef& D : S.Parts)
	{
		if (S.Created.Contains(D.Name))
		{
			ConfigureDefaults(S, D, S.Blueprints.FindRef(D.Name));
		}
	}
}

// ------------------------------------------------------------
// Other assets
// ------------------------------------------------------------
static void EnsureBrokenMaterial(FBuildState& S)
{
	const FString Name = TEXT("MI_Broken_Placeholder");
	if (UMaterialInterface* Existing = FindAsset<UMaterialInterface>(MaterialFolder, Name))
	{
		S.BrokenMaterial = Existing;
		return;
	}
	UMaterialInstanceConstantFactoryNew* Factory = NewObject<UMaterialInstanceConstantFactoryNew>();
	Factory->InitialParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceConstant* MI = Cast<UMaterialInstanceConstant>(
		AssetTools().CreateAsset(Name, MaterialFolder, UMaterialInstanceConstant::StaticClass(), Factory));
	if (MI)
	{
		MI->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Color")), FLinearColor(0.22f, 0.07f, 0.02f)); // dark rust
		S.BrokenMaterial = MI;
		S.MarkDirty(MI);
		S.Report.Add(TEXT("created: MI_Broken_Placeholder (dark rust look for broken parts)"));
	}
}

static void FillDayPlan(FBuildState& S)
{
	URepairDayPlan* Plan = FindAsset<URepairDayPlan>(RepairFolder, TEXT("DA_DayPlan"));
	if (!Plan)
	{
		UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
		Factory->DataAssetClass = URepairDayPlan::StaticClass();
		Plan = Cast<URepairDayPlan>(AssetTools().CreateAsset(TEXT("DA_DayPlan"), RepairFolder, URepairDayPlan::StaticClass(), Factory));
	}
	if (!Plan)
	{
		S.Report.Add(TEXT("ERROR: DA_DayPlan could not be created"));
		return;
	}

	for (const FRepairDayDefinition& Day : Plan->Days)
	{
		if (Day.Items.Num() > 0)
		{
			S.Report.Add(TEXT("kept: DA_DayPlan already has orders (not changed)"));
			return;
		}
	}

	auto Item = [&S](const TCHAR* Gadget, std::initializer_list<const TCHAR*> Spares)
	{
		FRepairDayItem Order;
		Order.Item = TSubclassOf<ARepairableBase>(S.ClassOf(Gadget));
		for (const TCHAR* Spare : Spares)
		{
			if (UClass* SpareClass = S.ClassOf(Spare))
			{
				Order.SpareParts.Add(TSubclassOf<ARepairPart>(SpareClass));
			}
		}
		return Order;
	};
	auto Tools = [](std::initializer_list<const TCHAR*> Names)
	{
		FGameplayTagContainer C;
		for (const TCHAR* N : Names)
		{
			const FGameplayTag T = Tag(N);
			if (T.IsValid())
			{
				C.AddTag(T);
			}
		}
		return C;
	};

	Plan->Modify();
	Plan->Days.Reset();

	FRepairDayDefinition Day1;
	Day1.Items.Add(Item(TEXT("BP_Flashlight"), { TEXT("BP_Flashlight_Cog") }));
	Day1.NewTools = Tools({ TEXT("Tool.Screwdriver") });
	Plan->Days.Add(Day1);

	FRepairDayDefinition Day2;
	Day2.Items.Add(Item(TEXT("BP_Periscope"), { TEXT("BP_Periscope_Mirror"), TEXT("BP_Periscope_Mirror") }));
	Day2.Items.Add(Item(TEXT("BP_MusicBox"), { TEXT("BP_MusicBox_Drum") }));
	Plan->Days.Add(Day2);

	FRepairDayDefinition Day3;
	Day3.Items.Add(Item(TEXT("BP_PlantWaterer"), { TEXT("BP_Waterer_Filter") }));
	Day3.NewTools = Tools({ TEXT("Tool.Wrench") });
	Plan->Days.Add(Day3);

	FRepairDayDefinition Day4;
	Day4.Items.Add(Item(TEXT("BP_Scale"), {}));
	Day4.Items.Add(Item(TEXT("BP_CoffeeGrinder"), { TEXT("BP_Grinder_Cog"), TEXT("BP_Grinder_Cog") }));
	Day4.NewTools = Tools({ TEXT("Tool.Oiler") });
	Plan->Days.Add(Day4);

	S.MarkDirty(Plan);
	S.Report.Add(TEXT("filled: DA_DayPlan (4 days)"));
}

static void SetupGoggles(FBuildState& S)
{
	UTextureRenderTarget2D* RT = FindAsset<UTextureRenderTarget2D>(RepairFolder, TEXT("RT_GogglesZoom"));
	UMaterial* Lens = FindAsset<UMaterial>(RepairFolder, TEXT("M_GogglesLens"));
	if (!RT)
	{
		S.Report.Add(TEXT("MISSING: RT_GogglesZoom (Render Target)"));
	}
	if (!Lens)
	{
		S.Report.Add(TEXT("MISSING: M_GogglesLens (Material)"));
	}

	// Lens material: unlit, render target -> emissive.
	if (Lens && RT && !UMaterialEditingLibrary::GetMaterialPropertyInputNode(Lens, MP_EmissiveColor))
	{
		Lens->Modify();
		Lens->SetShadingModel(MSM_Unlit);
		UMaterialExpressionTextureSample* Sample = Cast<UMaterialExpressionTextureSample>(
			UMaterialEditingLibrary::CreateMaterialExpression(Lens, UMaterialExpressionTextureSample::StaticClass(), -350, 0));
		if (Sample)
		{
			Sample->Texture = RT;
			Sample->SamplerType = SAMPLERTYPE_Color;
			UMaterialEditingLibrary::ConnectMaterialProperty(Sample, TEXT("RGB"), MP_EmissiveColor);
		}
		UMaterialEditingLibrary::RecompileMaterial(Lens);
		S.MarkDirty(Lens);
		S.Report.Add(TEXT("fixed: M_GogglesLens (unlit, shows RT_GogglesZoom)"));
	}

	if (RT && (RT->SizeX < 64 || RT->SizeY < 64))
	{
		RT->Modify();
		RT->ResizeTarget(512, 512);
		S.MarkDirty(RT);
	}

	// VR pawn: goggles component in the Blueprint.
	if (UBlueprint* Pawn = FindAsset<UBlueprint>(FString(RepairFolder) / TEXT("VR"), TEXT("BP_RepairXRPawn")))
	{
		bool bFound = false;
		bool bChanged = false;
		if (Pawn->SimpleConstructionScript)
		{
			for (USCS_Node* Node : Pawn->SimpleConstructionScript->GetAllNodes())
			{
				URepairGogglesComponent* G = Node ? Cast<URepairGogglesComponent>(Node->ComponentTemplate) : nullptr;
				if (!G)
				{
					continue;
				}
				bFound = true;
				G->Modify();
				if (!G->ZoomRenderTarget && RT) { G->ZoomRenderTarget = RT; bChanged = true; }
				if (!G->ZoomLensMaterial && Lens) { G->ZoomLensMaterial = Lens; bChanged = true; }
			}
		}
		if (!bFound)
		{
			S.Report.Add(TEXT("MISSING: Repair Goggles component on BP_RepairXRPawn (add it, then run again)"));
		}
		else if (bChanged)
		{
			FBlueprintEditorUtils::MarkBlueprintAsModified(Pawn);
			FKismetEditorUtilities::CompileBlueprint(Pawn);
			S.MarkDirty(Pawn);
			S.Report.Add(TEXT("set: goggles assets on BP_RepairXRPawn"));
		}
	}

	// FP test character + game mode.
	UBlueprint* Character = FindAsset<UBlueprint>(FPFolder, TEXT("BP_RepairDebugCharacter"));
	if (!Character)
	{
		Character = CreateBlueprintAsset(ARepairDebugCharacter::StaticClass(), FPFolder, TEXT("BP_RepairDebugCharacter"));
		if (Character)
		{
			if (ARepairDebugCharacter* CDO = Character->GeneratedClass->GetDefaultObject<ARepairDebugCharacter>())
			{
				if (CDO->Goggles)
				{
					CDO->Goggles->Modify();
					CDO->Goggles->ZoomRenderTarget = RT;
					CDO->Goggles->ZoomLensMaterial = Lens;
				}
			}
			S.MarkDirty(Character);
			S.Report.Add(TEXT("created: FP/BP_RepairDebugCharacter"));
		}
	}

	if (!FindAsset<UBlueprint>(FPFolder, TEXT("BP_RepairDebugGameMode")) && Character)
	{
		if (UBlueprint* Mode = CreateBlueprintAsset(ARepairDebugGameMode::StaticClass(), FPFolder, TEXT("BP_RepairDebugGameMode")))
		{
			if (AGameModeBase* CDO = Mode->GeneratedClass->GetDefaultObject<AGameModeBase>())
			{
				CDO->Modify();
				CDO->DefaultPawnClass = Character->GeneratedClass.Get();
			}
			S.MarkDirty(Mode);
			S.Report.Add(TEXT("created: FP/BP_RepairDebugGameMode"));
		}
	}
}

static void CheckTools(FBuildState& S)
{
	struct FToolCheck { const TCHAR* Name; const TCHAR* ToolTag; };
	const FToolCheck Checks[] = {
		{ TEXT("BP_Screwdriver"), TEXT("Tool.Screwdriver") },
		{ TEXT("BP_Wrench"), TEXT("Tool.Wrench") },
		{ TEXT("BP_Oiler"), TEXT("Tool.Oiler") } };

	for (const FToolCheck& C : Checks)
	{
		UBlueprint* BP = FindAsset<UBlueprint>(RepairFolder, C.Name);
		if (!BP)
		{
			S.Report.Add(FString::Printf(TEXT("MISSING: %s"), C.Name));
			continue;
		}
		ARepairTool* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject<ARepairTool>() : nullptr;
		if (CDO && !CDO->ToolTag.IsValid())
		{
			CDO->Modify();
			CDO->ToolTag = Tag(C.ToolTag);
			S.MarkDirty(BP);
			S.Report.Add(FString::Printf(TEXT("set: %s Tool Tag = %s"), C.Name, C.ToolTag));
		}
		if (ARepairOiler* Oiler = Cast<ARepairOiler>(CDO))
		{
			if (!Oiler->DripSystem)
			{
				S.Report.Add(TEXT("TODO: BP_Oiler -> Drip System (assign the Niagara drip effect)"));
			}
		}
	}

	// The shared screw must need the screwdriver (otherwise the wrench can turn it too).
	if (UBlueprint* ScrewBP = S.Blueprints.FindRef(TEXT("BP_Screw")))
	{
		ARepairScrew* Screw = ScrewBP->GeneratedClass ? ScrewBP->GeneratedClass->GetDefaultObject<ARepairScrew>() : nullptr;
		if (Screw && !Screw->RequiredToolTag.IsValid())
		{
			Screw->Modify();
			Screw->RequiredToolTag = Tag(TEXT("Tool.Screwdriver"));
			S.MarkDirty(ScrewBP);
			S.Report.Add(TEXT("set: BP_Screw Required Tool Tag = Tool.Screwdriver"));
		}
	}

	// Day manager Blueprint: default day plan.
	if (UBlueprint* DM = FindAsset<UBlueprint>(RepairFolder, TEXT("BP_DayManager")))
	{
		ARepairDayManager* CDO = DM->GeneratedClass ? DM->GeneratedClass->GetDefaultObject<ARepairDayManager>() : nullptr;
		URepairDayPlan* Plan = FindAsset<URepairDayPlan>(RepairFolder, TEXT("DA_DayPlan"));
		if (CDO && !CDO->DayPlan && Plan)
		{
			CDO->Modify();
			CDO->DayPlan = Plan;
			S.MarkDirty(DM);
		}
	}
}

static void ShowReport(const FString& Title, const TArray<FString>& Lines)
{
	FString Text = Title + TEXT("\n\n");
	for (const FString& Line : Lines)
	{
		UE_LOG(LogTemp, Display, TEXT("[RepairBuilder] %s"), *Line);
		Text += Line + TEXT("\n");
	}
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text));
}

// ------------------------------------------------------------
// Entry points
// ------------------------------------------------------------
void BuildContent()
{
	FBuildState S;
	EnsureBrokenMaterial(S);
	DefineGadgets(S);
	PassCreateBlueprints(S);
	PassAddSlots(S);
	PassConfigureDefaults(S);
	FillDayPlan(S);
	SetupGoggles(S);
	CheckTools(S);

	S.Report.Insert(FString::Printf(TEXT("created %d gadget / part Blueprints"), S.Created.Num()), 0);

	if (S.Dirty.Num() > 0)
	{
		UEditorLoadingAndSavingUtils::SavePackages(S.Dirty, false);
		S.Report.Add(FString::Printf(TEXT("saved %d assets"), S.Dirty.Num()));
	}
	ShowReport(TEXT("Repair.BuildContent finished"), S.Report);
}

void SetupLevel()
{
	TArray<FString> Report;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		ShowReport(TEXT("Repair.SetupLevel"), { TEXT("ERROR: no editor level open") });
		return;
	}

	auto FindFirst = [World](UClass* Class) -> AActor*
	{
		for (TActorIterator<AActor> It(World, Class); It; ++It)
		{
			return *It;
		}
		return nullptr;
	};

	ARepairDayManager* DayManager = Cast<ARepairDayManager>(FindFirst(ARepairDayManager::StaticClass()));
	ARepairHatch* Hatch = Cast<ARepairHatch>(FindFirst(ARepairHatch::StaticClass()));
	ARepairDrawer* Drawer = Cast<ARepairDrawer>(FindFirst(ARepairDrawer::StaticClass()));
	ARepairEndScreen* EndScreen = Cast<ARepairEndScreen>(FindFirst(ARepairEndScreen::StaticClass()));
	ARepairTrash* Trash = Cast<ARepairTrash>(FindFirst(ARepairTrash::StaticClass()));
	ARepairReturnVolume* ReturnVolume = Cast<ARepairReturnVolume>(FindFirst(ARepairReturnVolume::StaticClass()));
	ARepairScrewBucket* Bucket = Cast<ARepairScrewBucket>(FindFirst(ARepairScrewBucket::StaticClass()));
	ARepairToolWall* ToolWall = Cast<ARepairToolWall>(FindFirst(ARepairToolWall::StaticClass()));
	AActor* Workbench = FindFirst(ARepairWorkbench::StaticClass());

	// Exit door: the interact button that is not inside anything else (first one).
	ARepairInteractButton* Door = Cast<ARepairInteractButton>(FindFirst(ARepairInteractButton::StaticClass()));

	auto Need = [&Report](const UObject* Obj, const TCHAR* What)
	{
		if (!Obj)
		{
			Report.Add(FString::Printf(TEXT("MISSING in level: %s"), What));
		}
		return Obj != nullptr;
	};
	Need(DayManager, TEXT("Day Manager (BP_DayManager)"));
	Need(Hatch, TEXT("Hatch (BP_Hatch)"));
	Need(Door, TEXT("Exit door (BP_ExitDoor)"));
	Need(Drawer, TEXT("Drawer (BP_Drawer)"));
	Need(EndScreen, TEXT("End screen (BP_EndScreen)"));
	Need(Trash, TEXT("Trash (BP_Trash)"));
	Need(ReturnVolume, TEXT("Return volume (RepairReturnVolume)"));
	Need(Bucket, TEXT("Screw bucket (BP_ScrewBucket)"));
	Need(ToolWall, TEXT("Tool wall (BP_ToolWall)"));
	Need(Workbench, TEXT("Workbench (BP_Workbench)"));

	if (Hatch && Hatch->GetClass() == ARepairHatch::StaticClass())
	{
		Report.Add(TEXT("NOTE: the hatch in the level is the plain C++ class, not BP_Hatch (works, but meshes are set on BP_Hatch)"));
	}

	if (DayManager)
	{
		DayManager->Modify();
		if (!DayManager->DayPlan)
		{
			DayManager->DayPlan = FindAsset<URepairDayPlan>(RepairFolder, TEXT("DA_DayPlan"));
		}
		if (!DayManager->Hatch && Hatch) { DayManager->Hatch = Hatch; Report.Add(TEXT("linked: Day Manager -> Hatch")); }
		if (!DayManager->ExitDoor && Door) { DayManager->ExitDoor = Door; Report.Add(TEXT("linked: Day Manager -> Exit Door")); }
		if (!DayManager->SpareDrawer && Drawer) { DayManager->SpareDrawer = Drawer; Report.Add(TEXT("linked: Day Manager -> Spare Drawer")); }
		if (!DayManager->EndScreen && EndScreen) { DayManager->EndScreen = EndScreen; Report.Add(TEXT("linked: Day Manager -> End Screen")); }
	}
	if (Trash && !Trash->Hatch && Hatch)
	{
		Trash->Modify();
		Trash->Hatch = Hatch;
		Report.Add(TEXT("linked: Trash -> Hatch"));
	}
	if (ReturnVolume && !ReturnVolume->ScrewBucket && Bucket)
	{
		ReturnVolume->Modify();
		ReturnVolume->ScrewBucket = Bucket;
		Report.Add(TEXT("linked: Return Volume -> Screw Bucket"));
	}

	// Tools: place the missing ones at the tool wall (their placement = home position).
	const TCHAR* ToolNames[] = { TEXT("BP_Screwdriver"), TEXT("BP_Wrench"), TEXT("BP_Oiler") };
	int32 ToolIndex = 0;
	for (const TCHAR* ToolName : ToolNames)
	{
		UBlueprint* BP = FindAsset<UBlueprint>(RepairFolder, ToolName);
		UClass* ToolClass = BP ? BP->GeneratedClass.Get() : nullptr;
		const int32 ThisIndex = ToolIndex++;
		if (!ToolClass)
		{
			continue;
		}
		if (FindFirst(ToolClass))
		{
			continue;
		}
		FTransform Where = ToolWall ? ToolWall->GetActorTransform() : FTransform(FVector(0.f, 0.f, 120.f));
		Where.SetLocation(Where.GetLocation() + Where.GetRotation().RotateVector(FVector(0.f, -25.f + ThisIndex * 25.f, 0.f)));
		Where.SetScale3D(FVector::OneVector);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (World->SpawnActor<AActor>(ToolClass, Where, Params))
		{
			Report.Add(FString::Printf(TEXT("placed: %s at the tool wall (move it to its hook)"), ToolName));
		}
	}

	World->MarkPackageDirty();
	Report.Add(TEXT("Save the level now (Ctrl+S)."));
	ShowReport(TEXT("Repair.SetupLevel finished"), Report);
}
} // namespace RepairContentBuilder
