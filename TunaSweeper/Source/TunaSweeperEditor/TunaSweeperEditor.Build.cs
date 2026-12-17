using UnrealBuildTool;

public class TunaSweeperEditor : ModuleRules
{
	public TunaSweeperEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Keep editor tools independent of accidental unity-build includes.
		bUseUnity = false;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"EnhancedInput",
            "AIModule", // Hopper PIE test issues real navigation requests.
            "NavigationSystem", // Wait for navigation readiness before PIE movement checks.
			"Core",
			"CoreUObject",
			"Engine",
			"EngineSettings",
			"ImageCore",
			"Json",
			"JsonUtilities",
			"UnrealEd",
			"AssetTools",
			"AssetRegistry",
			"AudioEditor",
			"AudioMixer", // Render the SSTO gameplay review in step with the captured frames.
			"NonRealtimeAudioRenderer",
			"DeveloperToolSettings",
			"LevelEditor",
			"UMG",
			"UMGEditor",
			"PropertyEditor",
			"ProceduralMeshComponent", // PIE checks the tongue's posed surface and reach.
			"RenderCore",
			"RHI", // Anime-tree render validation checks the active shader platform.
			"MeshDescription",
			"SkeletalMeshDescription",
			"AnimGraph",
			"BlueprintGraph",
			"Slate",
			"SlateCore",
			"ToolMenus",
			"UATHelper",
			"TunaSweeper",
			"CanopyRim",
		});
	}
}
