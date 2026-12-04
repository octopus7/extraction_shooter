// Copyright Epic Games, Inc. All Rights Reserved.
using UnrealBuildTool;
public class TunaSweeperStoveDemoTarget : TargetRules
{
	public TunaSweeperStoveDemoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		bOverrideBuildEnvironment = true;
		CustomConfig = "StoveDemo";
		GlobalDefinitions.Add("TUNASWEEPER_DEMO=1");
		GlobalDefinitions.Add("CUSTOM_CONFIG=\"StoveDemo\"");
		ExtraModuleNames.Add("TunaSweeper");
	}
}
