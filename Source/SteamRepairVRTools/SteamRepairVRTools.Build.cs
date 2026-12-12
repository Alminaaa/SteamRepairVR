// SteamRepairVR - Editor-only tools (content builder). Not part of the packaged game.

using UnrealBuildTool;

public class SteamRepairVRTools : ModuleRules
{
	public SteamRepairVRTools(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			"AssetTools",
			"AssetRegistry",
			"GameplayTags",
			"Niagara",
			"MaterialEditor",
			"EnhancedInput",
			"InputCore",
			"EngineSettings",
			"SteamRepairVR"
		});
	}
}
