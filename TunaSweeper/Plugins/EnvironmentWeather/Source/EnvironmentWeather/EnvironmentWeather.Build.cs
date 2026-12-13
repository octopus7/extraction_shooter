using UnrealBuildTool;

public class EnvironmentWeather : ModuleRules
{
    public EnvironmentWeather(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "ProceduralMeshComponent", "RHI", "RenderCore" });
    }
}
