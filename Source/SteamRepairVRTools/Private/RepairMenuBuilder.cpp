// SteamRepairVR - Editor builder for the main menu level and the VR input (see RepairMenuBuilder.h).
// Sizes in centimetres. The player stands at the origin looking along +X.

#include "RepairMenuBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Factories/MaterialFactoryNew.h"
#include "FileHelpers.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputTriggers.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Sound/SoundClass.h"
#include "UObject/Package.h"

#include "RepairMainMenu.h"
#include "RepairMenuButton.h"
#include "RepairSettingsPanel.h"

namespace RepairMenuBuilder
{
static const TCHAR* MenuFolder = TEXT("/Game/Maps/MainMenu");
static const TCHAR* MenuMapPath = TEXT("/Game/Maps/L_MainMenu");
static const TCHAR* VRFolder = TEXT("/Game/Blueprints/Repair/VR");

// ------------------------------------------------------------
// Helpers
// ------------------------------------------------------------
static void ShowReport(const FString& Title, const TArray<FString>& Lines)
{
	FString Text = Title + TEXT("\n\n");
	for (const FString& Line : Lines)
	{
		UE_LOG(LogTemp, Display, TEXT("[RepairMenuBuilder] %s"), *Line);
		Text += Line + TEXT("\n");
	}
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text));
}

template <typename T>
static T* FindAssetAt(const FString& Folder, const FString& Name)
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

/** Finds the asset or creates a new empty one (no factory needed). */
template <typename T>
static T* FindOrCreateAsset(const FString& Folder, const FString& Name, TArray<UPackage*>& Dirty, TArray<FString>& Report, bool& bOutCreated)
{
	bOutCreated = false;
	if (T* Existing = FindAssetAt<T>(Folder, Name))
	{
		return Existing;
	}
	UPackage* Package = CreatePackage(*(Folder / Name));
	if (!Package)
	{
		return nullptr;
	}
	Package->FullyLoad();
	T* Asset = NewObject<T>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
	if (Asset)
	{
		FAssetRegistryModule::AssetCreated(Asset);
		Package->MarkPackageDirty();
		Dirty.AddUnique(Package);
		Report.Add(FString::Printf(TEXT("created: %s/%s"), *Folder, *Name));
		bOutCreated = true;
	}
	return Asset;
}

static UMaterial* MakeMaterial(const FString& Name, const FLinearColor& BaseColor, float Metallic, float Roughness,
	const FLinearColor& Emissive, TArray<UPackage*>& Dirty, TArray<FString>& Report)
{
	if (UMaterial* Existing = FindAssetAt<UMaterial>(MenuFolder, Name))
	{
		return Existing;
	}
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
	UMaterial* Material = Cast<UMaterial>(AssetTools.CreateAsset(Name, MenuFolder, UMaterial::StaticClass(), Factory));
	if (!Material)
	{
		Report.Add(FString::Printf(TEXT("ERROR: could not create %s"), *Name));
		return nullptr;
	}

	auto Vector = [Material](const FLinearColor& Color, int32 Y) -> UMaterialExpression*
	{
		UMaterialExpressionConstant3Vector* Expr = Cast<UMaterialExpressionConstant3Vector>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant3Vector::StaticClass(), -400, Y));
		if (Expr)
		{
			Expr->Constant = Color;
		}
		return Expr;
	};
	auto Scalar = [Material](float Value, int32 Y) -> UMaterialExpression*
	{
		UMaterialExpressionConstant* Expr = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, Y));
		if (Expr)
		{
			Expr->R = Value;
		}
		return Expr;
	};

	if (UMaterialExpression* Expr = Vector(BaseColor, 0))     { UMaterialEditingLibrary::ConnectMaterialProperty(Expr, TEXT(""), MP_BaseColor); }
	if (UMaterialExpression* Expr = Scalar(Metallic, 150))    { UMaterialEditingLibrary::ConnectMaterialProperty(Expr, TEXT(""), MP_Metallic); }
	if (UMaterialExpression* Expr = Scalar(Roughness, 250))   { UMaterialEditingLibrary::ConnectMaterialProperty(Expr, TEXT(""), MP_Roughness); }
	if (!Emissive.IsAlmostBlack())
	{
		if (UMaterialExpression* Expr = Vector(Emissive, 350)) { UMaterialEditingLibrary::ConnectMaterialProperty(Expr, TEXT(""), MP_EmissiveColor); }
	}
	UMaterialEditingLibrary::RecompileMaterial(Material);
	Material->MarkPackageDirty();
	Dirty.AddUnique(Material->GetOutermost());
	Report.Add(FString::Printf(TEXT("created: %s/%s"), MenuFolder, *Name));
	return Material;
}

static UStaticMesh* BasicShape(const TCHAR* Shape)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape));
}

/** A static mesh block: engine shapes are 100 cm, centred. Size in cm. */
static AStaticMeshActor* Block(UWorld* World, UStaticMesh* Mesh, const FVector& Center, const FVector& SizeCm,
	const FRotator& Rotation, UMaterialInterface* Material, const TCHAR* Label, bool bCollision = true)
{
	if (!World || !Mesh)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Center, Rotation, Params);
	if (!Actor)
	{
		return nullptr;
	}
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Static);
	Comp->SetStaticMesh(Mesh);
	Comp->SetWorldScale3D(SizeCm / 100.f);
	if (Material)
	{
		Comp->SetMaterial(0, Material);
	}
	if (!bCollision)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Actor->SetActorLabel(Label);
	Actor->SetFolderPath(TEXT("MainMenu/Room"));
	return Actor;
}

static APointLight* Lamp(UWorld* World, const FVector& Location, float Candela, float Radius, bool bShadows, const TCHAR* Label)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APointLight* Light = World->SpawnActor<APointLight>(Location, FRotator::ZeroRotator, Params);
	if (!Light)
	{
		return nullptr;
	}
	if (UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent()))
	{
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->IntensityUnits = ELightUnits::Candelas;
		Comp->SetIntensity(Candela);
		Comp->SetLightColor(FLinearColor(1.f, 0.66f, 0.36f));
		Comp->SetAttenuationRadius(Radius);
		Comp->SetCastShadows(bShadows);
	}
	Light->SetActorLabel(Label);
	Light->SetFolderPath(TEXT("MainMenu/Lights"));
	return Light;
}

static ARepairMenuButton* MenuButton(UWorld* World, const FVector& Location, const FString& Text, ERepairMenuAction Action,
	const FVector& Size, float TextSize, float Depth, bool bPlate, bool bPressable, const TCHAR* Label)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Yaw 180: the text (+X) faces the player at the origin.
	ARepairMenuButton* Button = World->SpawnActor<ARepairMenuButton>(Location, FRotator(0.f, 180.f, 0.f), Params);
	if (!Button)
	{
		return nullptr;
	}
	Button->Label = FText::FromString(Text);
	Button->Action = Action;
	Button->ButtonSize = Size;
	Button->TextSize = TextSize;
	Button->TextDepth = Depth;
	Button->bShowPlate = bPlate;
	Button->bPressable = bPressable;
	Button->RefreshLook();
	Button->SetActorLabel(Label);
	Button->SetFolderPath(TEXT("MainMenu/Menu"));
	return Button;
}

// ------------------------------------------------------------
// Repair.BuildMenuLevel
// ------------------------------------------------------------
void BuildMenuLevel()
{
	TArray<FString> Report;
	TArray<UPackage*> Dirty;

	if (FPackageName::DoesPackageExist(MenuMapPath))
	{
		ShowReport(TEXT("Repair.BuildMenuLevel"), {
			TEXT("L_MainMenu already exists - nothing changed."),
			TEXT("To build it again: delete /Game/Maps/L_MainMenu (and keep /Game/Maps/MainMenu materials) and run the command again.") });
		return;
	}

	// --- Materials + music sound class ---
	UMaterial* Brass  = MakeMaterial(TEXT("M_Menu_Brass"),  FLinearColor(0.75f, 0.50f, 0.20f), 1.f, 0.32f, FLinearColor::Black, Dirty, Report);
	UMaterial* Copper = MakeMaterial(TEXT("M_Menu_Copper"), FLinearColor(0.70f, 0.32f, 0.16f), 1.f, 0.40f, FLinearColor::Black, Dirty, Report);
	UMaterial* Iron   = MakeMaterial(TEXT("M_Menu_Iron"),   FLinearColor(0.06f, 0.06f, 0.07f), 0.8f, 0.60f, FLinearColor::Black, Dirty, Report);
	UMaterial* Wood   = MakeMaterial(TEXT("M_Menu_Wood"),   FLinearColor(0.16f, 0.08f, 0.035f), 0.f, 0.70f, FLinearColor::Black, Dirty, Report);
	UMaterial* Glow   = MakeMaterial(TEXT("M_Menu_Glow"),   FLinearColor(0.f, 0.f, 0.f), 0.f, 1.f, FLinearColor(6.f, 3.2f, 1.2f), Dirty, Report);

	bool bCreated = false;
	if (USoundClass* Music = FindOrCreateAsset<USoundClass>(TEXT("/Game/Audio"), TEXT("SC_Music"), Dirty, Report, bCreated))
	{
		if (bCreated)
		{
			Report.Add(TEXT("  -> set Sound Class = SC_Music on the music sounds so the Music Volume setting works"));
		}
	}

	if (Dirty.Num() > 0)
	{
		UEditorLoadingAndSavingUtils::SavePackages(Dirty, false);
	}

	// Remember the game level before the new map replaces the open one.
	const FString GameMap = UGameMapsSettings::GetGameDefaultMap();

	// --- New empty level (asks to save the open level first) ---
	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(true);
	if (!World)
	{
		ShowReport(TEXT("Repair.BuildMenuLevel"), { TEXT("ERROR: could not create a new level (cancelled?)") });
		return;
	}

	UStaticMesh* Cube = BasicShape(TEXT("Cube"));
	UStaticMesh* Cylinder = BasicShape(TEXT("Cylinder"));
	UStaticMesh* Sphere = BasicShape(TEXT("Sphere"));

	// --- Room: 10 x 10 m, 4.4 m high. The player stands at the origin, looking at +X. ---
	Block(World, Cube, FVector(0.f, 0.f, -10.f), FVector(1000.f, 1000.f, 20.f), FRotator::ZeroRotator, Wood, TEXT("Floor"));
	Block(World, Cube, FVector(0.f, 0.f, 450.f), FVector(1000.f, 1000.f, 20.f), FRotator::ZeroRotator, Iron, TEXT("Ceiling"));
	Block(World, Cube, FVector(450.f, 0.f, 220.f), FVector(20.f, 1000.f, 440.f), FRotator::ZeroRotator, Iron, TEXT("Wall_Front"));
	Block(World, Cube, FVector(-450.f, 0.f, 220.f), FVector(20.f, 1000.f, 440.f), FRotator::ZeroRotator, Iron, TEXT("Wall_Back"));
	Block(World, Cube, FVector(0.f, 500.f, 220.f), FVector(1000.f, 20.f, 440.f), FRotator::ZeroRotator, Iron, TEXT("Wall_Right"));
	Block(World, Cube, FVector(0.f, -500.f, 220.f), FVector(1000.f, 20.f, 440.f), FRotator::ZeroRotator, Iron, TEXT("Wall_Left"));
	// Wooden wainscot along the front wall.
	Block(World, Cube, FVector(436.f, 0.f, 50.f), FVector(8.f, 980.f, 100.f), FRotator::ZeroRotator, Wood, TEXT("Wainscot"));

	// Copper pipes along the front wall (cylinder axis is Z: roll 90 = along Y).
	Block(World, Cylinder, FVector(428.f, 0.f, 380.f), FVector(14.f, 14.f, 980.f), FRotator(0.f, 0.f, 90.f), Copper, TEXT("Pipe_Top"), false);
	Block(World, Cylinder, FVector(428.f, 0.f, 352.f), FVector(9.f, 9.f, 980.f), FRotator(0.f, 0.f, 90.f), Brass, TEXT("Pipe_Top2"), false);
	Block(World, Cylinder, FVector(428.f, -330.f, 220.f), FVector(12.f, 12.f, 440.f), FRotator::ZeroRotator, Copper, TEXT("Pipe_Left"), false);
	Block(World, Cylinder, FVector(428.f, 330.f, 220.f), FVector(12.f, 12.f, 440.f), FRotator::ZeroRotator, Copper, TEXT("Pipe_Right"), false);

	// Big gears on the wall (pitch 90 = axis along X, facing the player).
	Block(World, Cylinder, FVector(432.f, -230.f, 250.f), FVector(150.f, 150.f, 6.f), FRotator(90.f, 0.f, 0.f), Brass, TEXT("Gear_Big"), false);
	Block(World, Cylinder, FVector(428.f, -230.f, 250.f), FVector(40.f, 40.f, 10.f), FRotator(90.f, 0.f, 0.f), Iron, TEXT("Gear_Big_Hub"), false);
	Block(World, Cylinder, FVector(432.f, 250.f, 175.f), FVector(100.f, 100.f, 6.f), FRotator(90.f, 0.f, 0.f), Copper, TEXT("Gear_Small"), false);
	Block(World, Cylinder, FVector(428.f, 250.f, 175.f), FVector(28.f, 28.f, 10.f), FRotator(90.f, 0.f, 0.f), Iron, TEXT("Gear_Small_Hub"), false);
	for (int32 Tooth = 0; Tooth < 12; ++Tooth)
	{
		const float A = Tooth * 30.f;
		const FVector Offset(0.f, FMath::Cos(FMath::DegreesToRadians(A)) * 80.f, FMath::Sin(FMath::DegreesToRadians(A)) * 80.f);
		Block(World, Cube, FVector(432.f, -230.f, 250.f) + Offset, FVector(6.f, 18.f, 18.f), FRotator(0.f, 0.f, A), Brass,
			*FString::Printf(TEXT("Gear_Big_Tooth%d"), Tooth), false);
	}

	// Title board behind the title.
	Block(World, Cube, FVector(436.f, 0.f, 290.f), FVector(6.f, 420.f, 120.f), FRotator::ZeroRotator, Wood, TEXT("TitleBoard"), false);
	Block(World, Cube, FVector(433.f, 0.f, 352.f), FVector(6.f, 430.f, 6.f), FRotator::ZeroRotator, Brass, TEXT("TitleBoard_TrimTop"), false);
	Block(World, Cube, FVector(433.f, 0.f, 228.f), FVector(6.f, 430.f, 6.f), FRotator::ZeroRotator, Brass, TEXT("TitleBoard_TrimBottom"), false);

	// --- Lectern with the buttons, within arm's reach (buttons at X = 55). ---
	Block(World, Cube, FVector(62.f, 0.f, 116.f), FVector(4.f, 50.f, 84.f), FRotator::ZeroRotator, Iron, TEXT("Lectern_Board"));
	Block(World, Cube, FVector(61.f, 0.f, 160.f), FVector(8.f, 54.f, 5.f), FRotator::ZeroRotator, Brass, TEXT("Lectern_TrimTop"), false);
	Block(World, Cube, FVector(61.f, 0.f, 72.f), FVector(8.f, 54.f, 5.f), FRotator::ZeroRotator, Brass, TEXT("Lectern_TrimBottom"), false);
	Block(World, Cube, FVector(68.f, 0.f, 36.f), FVector(14.f, 14.f, 72.f), FRotator::ZeroRotator, Wood, TEXT("Lectern_Post"));
	Block(World, Cylinder, FVector(68.f, 0.f, 2.f), FVector(50.f, 50.f, 4.f), FRotator::ZeroRotator, Brass, TEXT("Lectern_Base"));

	// Lamps: glowing bulbs + warm movable lights (no baking needed).
	Block(World, Sphere, FVector(70.f, -45.f, 170.f), FVector(8.f, 8.f, 8.f), FRotator::ZeroRotator, Glow, TEXT("Bulb_Left"), false);
	Block(World, Sphere, FVector(70.f, 45.f, 170.f), FVector(8.f, 8.f, 8.f), FRotator::ZeroRotator, Glow, TEXT("Bulb_Right"), false);
	Block(World, Cylinder, FVector(70.f, -45.f, 120.f), FVector(2.f, 2.f, 96.f), FRotator::ZeroRotator, Brass, TEXT("Bulb_Left_Stand"), false);
	Block(World, Cylinder, FVector(70.f, 45.f, 120.f), FVector(2.f, 2.f, 96.f), FRotator::ZeroRotator, Brass, TEXT("Bulb_Right_Stand"), false);
	Lamp(World, FVector(70.f, -45.f, 170.f), 12.f, 400.f, false, TEXT("Light_BulbLeft"));
	Lamp(World, FVector(70.f, 45.f, 170.f), 12.f, 400.f, false, TEXT("Light_BulbRight"));
	Lamp(World, FVector(320.f, 0.f, 380.f), 60.f, 700.f, false, TEXT("Light_Title"));
	Lamp(World, FVector(0.f, 0.f, 400.f), 40.f, 1200.f, true, TEXT("Light_Room"));
	Block(World, Sphere, FVector(0.f, 0.f, 430.f), FVector(16.f, 16.f, 16.f), FRotator::ZeroRotator, Glow, TEXT("Bulb_Ceiling"), false);

	// --- Post process: auto exposure kept in a safe range, no motion blur / lens flares (VR). ---
	{
		FActorSpawnParameters Params;
		APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (PP)
		{
			PP->bUnbound = true;
			PP->Settings.bOverride_MotionBlurAmount = true;
			PP->Settings.MotionBlurAmount = 0.f;
			PP->Settings.bOverride_LensFlareIntensity = true;
			PP->Settings.LensFlareIntensity = 0.f;
			PP->Settings.bOverride_BloomIntensity = true;
			PP->Settings.BloomIntensity = 0.4f;
			PP->Settings.bOverride_VignetteIntensity = true;
			PP->Settings.VignetteIntensity = 0.25f;
			PP->Settings.bOverride_AutoExposureMinBrightness = true;
			PP->Settings.AutoExposureMinBrightness = 0.5f;
			PP->Settings.bOverride_AutoExposureMaxBrightness = true;
			PP->Settings.AutoExposureMaxBrightness = 2.f;
			PP->SetActorLabel(TEXT("PostProcess"));
			PP->SetFolderPath(TEXT("MainMenu/Lights"));
		}
	}

	// --- Menu: title on the wall, buttons on the lectern, settings panel, logic. ---
	MenuButton(World, FVector(425.f, 0.f, 300.f), TEXT("Tinker & Tangle"), ERepairMenuAction::None,
		FVector(1.f, 1.f, 1.f), 46.f, 5.f, false, false, TEXT("Menu_Title"));
	MenuButton(World, FVector(425.f, 0.f, 252.f), TEXT("A Steampunk Repair Shop"), ERepairMenuAction::None,
		FVector(1.f, 1.f, 1.f), 13.f, 1.5f, false, false, TEXT("Menu_Subtitle"));

	MenuButton(World, FVector(57.f, 0.f, 138.f), TEXT("Start"), ERepairMenuAction::StartGame,
		FVector(4.f, 38.f, 14.f), 8.f, 1.2f, true, true, TEXT("Menu_Start"));
	MenuButton(World, FVector(57.f, 0.f, 117.f), TEXT("Settings"), ERepairMenuAction::Settings,
		FVector(4.f, 38.f, 14.f), 8.f, 1.2f, true, true, TEXT("Menu_Settings"));
	MenuButton(World, FVector(57.f, 0.f, 96.f), TEXT("Quit"), ERepairMenuAction::Quit,
		FVector(4.f, 38.f, 14.f), 8.f, 1.2f, true, true, TEXT("Menu_Quit"));

	{
		FActorSpawnParameters Params;
		ARepairSettingsPanel* Panel = World->SpawnActor<ARepairSettingsPanel>(FVector(57.f, 0.f, 117.f), FRotator(0.f, 180.f, 0.f), Params);
		if (Panel)
		{
			Panel->PanelScale = 0.75f;
			Panel->bStartHidden = true;
			Panel->SetActorLabel(TEXT("Menu_SettingsPanel"));
			Panel->SetFolderPath(TEXT("MainMenu/Menu"));
		}

		ARepairMainMenu* Menu = World->SpawnActor<ARepairMainMenu>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
		if (Menu)
		{
			if (!GameMap.IsEmpty() && !GameMap.Contains(TEXT("L_MainMenu")))
			{
				Menu->GameLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(GameMap));
			}
			Menu->SetActorLabel(TEXT("Menu_Logic"));
			Menu->SetFolderPath(TEXT("MainMenu/Menu"));
			Report.Add(FString::Printf(TEXT("Start opens: %s (change it on Menu_Logic -> Game Level)"), *Menu->GameLevel.ToString()));
		}

		APlayerStart* Start = World->SpawnActor<APlayerStart>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
		if (Start)
		{
			Start->SetFolderPath(TEXT("MainMenu"));
		}
	}

	// --- World settings: VR game mode, no baked lighting needed. ---
	if (AWorldSettings* Settings = World->GetWorldSettings())
	{
		Settings->bForceNoPrecomputedLighting = true;
		if (UBlueprint* GameModeBP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Blueprints/Repair/VR/BP_RepairXRGameMode.BP_RepairXRGameMode")))
		{
			Settings->DefaultGameMode = TSubclassOf<AGameModeBase>(GameModeBP->GeneratedClass.Get());
			Report.Add(TEXT("GameMode Override = BP_RepairXRGameMode"));
		}
		else
		{
			Report.Add(TEXT("MISSING: BP_RepairXRGameMode - set World Settings -> GameMode Override by hand"));
		}
	}

	if (UEditorLoadingAndSavingUtils::SaveMap(World, MenuMapPath))
	{
		Report.Add(TEXT("saved: /Game/Maps/L_MainMenu"));
	}
	else
	{
		Report.Add(TEXT("ERROR: could not save /Game/Maps/L_MainMenu - use File -> Save Current Level As"));
	}
	Report.Add(TEXT("Next: Project Settings -> Maps & Modes -> Game Default Map = L_MainMenu"));
	ShowReport(TEXT("Repair.BuildMenuLevel finished"), Report);
}

// ------------------------------------------------------------
// Repair.SetupVRInput
// ------------------------------------------------------------
void SetupVRInput()
{
	TArray<FString> Report;
	TArray<UPackage*> Dirty;
	bool bCreated = false;

	UInputAction* TurnAction = FindOrCreateAsset<UInputAction>(VRFolder, TEXT("IA_RepairTurn"), Dirty, Report, bCreated);
	if (TurnAction && bCreated)
	{
		TurnAction->ValueType = EInputActionValueType::Axis1D;
	}

	UInputAction* MenuAction = FindOrCreateAsset<UInputAction>(VRFolder, TEXT("IA_RepairMenu"), Dirty, Report, bCreated);
	if (MenuAction && bCreated)
	{
		MenuAction->ValueType = EInputActionValueType::Boolean;
		MenuAction->Triggers.Add(NewObject<UInputTriggerPressed>(MenuAction));
	}

	UInputMappingContext* IMC = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/XRFramework/Input/IMC_Default.IMC_Default"));
	if (!IMC || !TurnAction || !MenuAction)
	{
		Report.Add(TEXT("ERROR: IMC_Default or the new input actions could not be loaded"));
		ShowReport(TEXT("Repair.SetupVRInput"), Report);
		return;
	}

	IMC->Modify();

	// Template turn + template menu (B / Y / menu button) off.
	const TCHAR* TemplateActions[] = {
		TEXT("/Game/XRFramework/Input/Actions/IA_Turn.IA_Turn"),
		TEXT("/Game/XRFramework/Input/Actions/IA_Menu_Toggle_Left.IA_Menu_Toggle_Left"),
		TEXT("/Game/XRFramework/Input/Actions/IA_Menu_Toggle_Right.IA_Menu_Toggle_Right") };
	for (const TCHAR* Path : TemplateActions)
	{
		if (UInputAction* Old = LoadObject<UInputAction>(nullptr, Path))
		{
			IMC->UnmapAllKeysFromAction(Old);
			Report.Add(FString::Printf(TEXT("removed from IMC_Default: %s"), *Old->GetName()));
		}
	}

	// Our actions (mapped again from scratch, so running the command twice is fine).
	IMC->UnmapAllKeysFromAction(TurnAction);
	IMC->UnmapAllKeysFromAction(MenuAction);

	const TCHAR* TurnKeys[] = { TEXT("OculusTouch_Left_Thumbstick_X"), TEXT("PICO_Left_Thumbstick_X"), TEXT("ValveIndex_Left_Thumbstick_X") };
	for (const TCHAR* KeyName : TurnKeys)
	{
		const FKey Key(KeyName);
		if (Key.IsValid())
		{
			IMC->MapKey(TurnAction, Key);
			Report.Add(FString::Printf(TEXT("mapped: IA_RepairTurn <- %s"), KeyName));
		}
	}
	const TCHAR* MenuKeys[] = { TEXT("OculusTouch_Right_Thumbstick_Click"), TEXT("PICO_Right_Thumbstick_Click"), TEXT("ValveIndex_Right_Thumbstick_Click") };
	for (const TCHAR* KeyName : MenuKeys)
	{
		const FKey Key(KeyName);
		if (Key.IsValid())
		{
			IMC->MapKey(MenuAction, Key);
			Report.Add(FString::Printf(TEXT("mapped: IA_RepairMenu <- %s"), KeyName));
		}
	}

	IMC->MarkPackageDirty();
	Dirty.AddUnique(IMC->GetOutermost());
	UEditorLoadingAndSavingUtils::SavePackages(Dirty, false);
	Report.Add(TEXT("saved. Left stick X = turn (Settings: snap / smooth), right stick click = in-game menu."));
	ShowReport(TEXT("Repair.SetupVRInput finished"), Report);
}
}
