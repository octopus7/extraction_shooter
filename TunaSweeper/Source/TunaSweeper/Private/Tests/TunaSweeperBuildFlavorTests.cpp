#if WITH_DEV_AUTOMATION_TESTS

#include "Settings/TunaSweeperBuildFlavor.h"
#include "Settings/TunaSweeperRaidLevels.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/AssetManager.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Misc/ScopeExit.h"
#include "Engine/StaticMesh.h"
#include "Interaction/TunaSweeperBlockedIntakeScreenActor.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Settings/TunaSweeperBuildTargetSettings.h"

namespace TunaSweeperBuildFlavorTests
{
	constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTunaSweeperBuildFlavorPathTest,
	"TunaSweeper.BuildFlavor.Paths",
	TunaSweeperBuildFlavorTests::TestFlags)

bool FTunaSweeperBuildFlavorPathTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UTunaSweeperBuildTargetSettings* Settings = GetMutableDefault<UTunaSweeperBuildTargetSettings>();
	const ETunaSweeperBuildTarget OriginalTarget = Settings->BuildTarget;
	const bool bOriginalUseBoxRaidLevel = Settings->bUseBoxRaidLevel;

	Settings->BuildTarget = ETunaSweeperBuildTarget::NoStoreDemo;
	Settings->bUseBoxRaidLevel = false;
	TestTrue(TEXT("Demo target is Demo flavor"), TunaSweeperBuildFlavor::IsDemo());
	TestEqual(TEXT("Demo flavor name"), TunaSweeperBuildFlavor::GetName(), FName(TEXT("Demo")));
	TestTrue(
		TEXT("Demo saves use Demo root"),
		TunaSweeperBuildFlavor::GetSaveGameDirectory().EndsWith(TEXT("SaveGames/Demo")));
	TestTrue(
		TEXT("Demo quest definitions are public Content data"),
		TunaSweeperBuildFlavor::GetQuestDefinitionsPath().EndsWith(TEXT("Content/Data/QuestDefinitions.json")));
	TestTrue(
		TEXT("Demo scenarios are public Content data"),
		TunaSweeperBuildFlavor::GetScenarioDefinitionsPath().EndsWith(TEXT("Content/Data/ScenarioDefinitions.json")));
	TestTrue(
		TEXT("Demo scenario strings are public Content data"),
		TunaSweeperBuildFlavor::GetScenarioTextStringsPath().EndsWith(TEXT("Content/Data/ScenarioTextStrings.csv")));
	TestEqual(TEXT("Demo exposes one save slot"), TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex(), 1);
	TestEqual(TEXT("Demo raid role uses DemoRaidMap"), TunaSweeperBuildFlavor::GetRaidGameplayLevelName(), FName(TEXT("DemoRaidMap")));
	TestEqual(
		TEXT("Logical RaidMap resolves to the Demo raid role"),
		TunaSweeperBuildFlavor::ResolveGameplayLevelName(FName(TEXT("RaidMap"))),
		FName(TEXT("DemoRaidMap")));
	TestTrue(
		TEXT("Demo placement data uses public Content data"),
		TunaSweeperBuildFlavor::GetRuntimePlacementDataPath(TEXT("EnemySpawns.json"))
			.EndsWith(TEXT("Content/Data/EnemySpawns.json")));
	TestTrue(
		TEXT("DemoRaidMap asset exists"),
		FPaths::FileExists(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Maps/DemoRaidMap.umap"))));

	TestTrue(TEXT("Demo shop data remains public"), TunaSweeperBuildFlavor::GetShopDefinitionsPath().EndsWith(TEXT("Content/Data/ShopDefinitions.json")));
	Settings->bUseBoxRaidLevel = true;
	TestEqual(
		TEXT("Demo box raid option uses DemoBoxRaidMap"),
		TunaSweeperBuildFlavor::GetRaidGameplayLevelName(),
		FName(TEXT("DemoBoxRaidMap")));
	TestEqual(
		TEXT("Logical RaidMap resolves to the selected demo box raid role"),
		TunaSweeperBuildFlavor::ResolveGameplayLevelName(FName(TEXT("RaidMap"))),
		FName(TEXT("DemoBoxRaidMap")));
	TestTrue(
		TEXT("DemoBoxRaidMap asset exists"),
		FPaths::FileExists(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Maps/DemoBoxRaidMap.umap"))));

	Settings->BuildTarget = ETunaSweeperBuildTarget::NoStoreFull;
	TestFalse(TEXT("Full target is Main flavor"), TunaSweeperBuildFlavor::IsDemo());
	const FString MainShops = FPaths::Combine(TunaSweeperBuildFlavor::GetMainPayloadRoot(), TEXT("Data/ShopDefinitions.json"));
	TestEqual(TEXT("Main shops use optional private dataset with legacy fallback"),
		TunaSweeperBuildFlavor::GetShopDefinitionsPath(), FPaths::FileExists(MainShops) ? MainShops :
		FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/ShopDefinitions.json"))));
	TestEqual(TEXT("Main flavor name"), TunaSweeperBuildFlavor::GetName(), FName(TEXT("Main")));
	TestTrue(
		TEXT("Full game saves use FullGame root without changing serialized Main identity"),
		TunaSweeperBuildFlavor::GetSaveGameDirectory().EndsWith(TEXT("SaveGames/FullGame")));
	TestNotEqual(
		TEXT("Demo and Main save roots are siblings, not the same path"),
		FPaths::GetCleanFilename(TunaSweeperBuildFlavor::GetSaveGameDirectory()),
		FString(TEXT("Demo")));
	TestEqual(TEXT("Main exposes three save slots"), TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex(), 3);
	TestFalse(
		TEXT("Main raid role is not the Demo raid map"),
		TunaSweeperBuildFlavor::GetRaidGameplayLevelName() == FName(TEXT("DemoRaidMap")));
	TestEqual(
		TEXT("Full target ignores the demo box raid option"),
		TunaSweeperBuildFlavor::GetRaidGameplayLevelName(),
		TunaSweeperRaidLevels::TravelPackage(TunaSweeperRaidLevels::Forest));
    TestTrue(TEXT("Forest is a playable raid"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TEXT("UEDPIE_0_RaidForest")));
    TestTrue(TEXT("Village is a playable raid"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TEXT("/Game/MainRaid/RaidVillage")));
    TestTrue(TEXT("Plains is a playable raid"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TEXT("RaidPlains")));
    TestTrue(TEXT("Ant cave keeps active raid state"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TEXT("/Game/MainRaid/UEDPIE_0_RaidAntCave")));
    TestFalse(TEXT("Development RaidMap is not gameplay"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TEXT("RaidMap")));
    TestEqual(TEXT("Legacy travel targets redirect to forest"), TunaSweeperBuildFlavor::ResolveGameplayLevelName(TEXT("RaidMap")), TunaSweeperRaidLevels::TravelPackage(TunaSweeperRaidLevels::Forest));
	TestFalse(
		TEXT("Main placement data does not use the Demo public placement file"),
		TunaSweeperBuildFlavor::GetRuntimePlacementDataPath(TEXT("EnemySpawns.json"))
			.EndsWith(TEXT("Content/Data/EnemySpawns.json")));
	TestFalse(
		TEXT("Main scenarios do not use the Demo public scenario pack"),
		TunaSweeperBuildFlavor::GetScenarioDefinitionsPath().EndsWith(TEXT("Content/Data/ScenarioDefinitions.json")));
	TestFalse(
		TEXT("Main scenario strings do not use the Demo public scenario strings"),
		TunaSweeperBuildFlavor::GetScenarioTextStringsPath().EndsWith(TEXT("Content/Data/ScenarioTextStrings.csv")));

	Settings->BuildTarget = OriginalTarget;
	Settings->bUseBoxRaidLevel = bOriginalUseBoxRaidLevel;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTunaSweeperRegionSwitchTest,
	"TunaSweeper.BuildFlavor.RegionSwitch",
	TunaSweeperBuildFlavorTests::TestFlags)

bool FTunaSweeperRegionSwitchTest::RunTest(const FString& Parameters)
{
	using namespace TunaSweeperRaidLevels;
	using EDestination = ETunaSweeperLevelTravelDestination;
	auto* Settings = GetMutableDefault<UTunaSweeperBuildTargetSettings>();
	TGuardValue<ETunaSweeperBuildTarget> Full(Settings->BuildTarget, ETunaSweeperBuildTarget::NoStoreFull);
	const auto OldForests = Settings->ForestMaps;
	const auto OldVillages = Settings->VillageMaps;
	ON_SCOPE_EXIT { Settings->ForestMaps = OldForests; Settings->VillageMaps = OldVillages; };

	const FName Wildwood(TEXT("/Game/MainRaid/RaidForest_Wildwood"));
	const FName Prairie(TEXT("/Game/MainRaid/RaidVillage_Prairie"));
	const FName OriginalForest(TEXT("/Game/MainRaid/RaidForest"));
	const FName OriginalVillage(TEXT("/Game/MainRaid/RaidVillage"));
	TestTrue(TEXT("Both forests registered"), OldForests.Contains(Wildwood) && OldForests.Contains(OriginalForest));
	TestTrue(TEXT("Both villages registered"), OldVillages.Contains(Prairie) && OldVillages.Contains(OriginalVillage));
	TestEqual(TEXT("Default forest departure"), TravelPackage(Forest), Wildwood);
	TestEqual(TEXT("Default village departure"), TravelPackage(Village), Prairie);
#if WITH_EDITOR
	UAssetManager& Manager = UAssetManager::Get();
	Manager.UpdateManagementDatabase();
	for (const FName Legacy : {OriginalForest, OriginalVillage})
	{
		TestTrue(*Legacy.ToString(), Manager.GetPackageCookRule(Legacy) == EPrimaryAssetCookRule::NeverCook);
	}
	for (const FName Active : {Wildwood, Prairie})
	{
		TestTrue(*Active.ToString(), Manager.GetPackageCookRule(Active) != EPrimaryAssetCookRule::NeverCook);
	}
#endif
	Settings->ForestMaps = {Wildwood, OriginalForest};
	Settings->VillageMaps = {Prairie, OriginalVillage};
	const auto* Game = GetDefault<UTunaSweeperGameInstance>();
	const auto CheckTravel = [&](EDestination Destination, FName Expected)
	{
		FName Package;
		FTunaSweeperLevelTravelPresentationDefinition Presentation;
		TestTrue(TEXT("Resolve travel"), Game->TryResolveLevelTravel(Destination, Package, Presentation));
		TestEqual(TEXT("Selected world"), Package, Expected);
	};
	CheckTravel(EDestination::Raid, Wildwood);
	CheckTravel(EDestination::Forest, Wildwood);
	CheckTravel(EDestination::Village, Prairie);
	Settings->ForestMaps.Swap(0, 1);
	CheckTravel(EDestination::Raid, GIsEditor ? OriginalForest : Wildwood);
	CheckTravel(EDestination::Village, Prairie);
	Settings->VillageMaps.Swap(0, 1);
	CheckTravel(EDestination::Village, GIsEditor ? OriginalVillage : Prairie);
	TestTrue(TEXT("Direct PIE still uses the same logical data"),
		SameLevel(TEXT("/Game/MainRaid/UEDPIE_2_RaidForest_Wildwood"), Forest) &&
		SameLevel(TEXT("RaidVillage_Prairie"), OriginalVillage));
	TestTrue(TEXT("Inactive variants remain raids"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(Wildwood) &&
		TunaSweeperBuildFlavor::IsRaidGameplayLevelName(Prairie));
	TestFalse(TEXT("Different regions"), SameLevel(Prairie, Forest));
	TestFalse(TEXT("Unregistered package with the same leaf"), SameLevel(TEXT("/Game/Tests/RaidForest_Wildwood"), Wildwood));
	TestFalse(TEXT("Suffixes are not aliases"), SameLevel(TEXT("Other_RaidVillage_Prairie"), Village));
	TestEqual(TEXT("Legacy gate identity survives switching layouts"),
		ProgressPackage(TEXT("/Game/MainRaid/UEDPIE_4_RaidForest_Wildwood")), OriginalForest);
	TestEqual(TEXT("Village flags keep the original save namespace"), ProgressPackage(Prairie), OriginalVillage);
	TestEqual(TEXT("Other maps retain their own flags"),
		ProgressPackage(TEXT("/Game/Tests/UEDPIE_0_RaidForest")), FName(TEXT("/Game/Tests/RaidForest")));
	TestEqual(TEXT("Base preloading resolves the world used for return travel"),
		ShortName(TunaSweeperBuildFlavor::GetBunkerPackage()), TunaSweeperBuildFlavor::GetBunkerLevelName());
	const FName Grove(TEXT("/Game/Tests/GreenGrove"));
	Settings->ForestMaps = {Grove, OriginalForest};
	CheckTravel(EDestination::Raid, Grove);
	TestTrue(TEXT("Configured maps need no name prefix"), SameLevel(TEXT("UEDPIE_1_GreenGrove"), Forest));
	TestFalse(TEXT("Unregistered maps are not inferred from their name"), SameLevel(Wildwood, Forest));
	Settings->ForestMaps.Reset();
	Settings->VillageMaps.Reset();
	CheckTravel(EDestination::Forest, Wildwood);
	CheckTravel(EDestination::Village, Prairie);
	TestTrue(TEXT("Default worlds retain region identity without configuration"),
		SameLevel(Wildwood, Forest) && SameLevel(Prairie, Village));
	Settings->VillageMaps = {Prairie, OriginalVillage};
	Settings->BuildTarget = ETunaSweeperBuildTarget::NoStoreDemo;
	TestFalse(TEXT("Main variants never become demo raids"), TunaSweeperBuildFlavor::IsRaidGameplayLevelName(Prairie));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTunaSweeperWaterIntakeAssetTest,
	"TunaSweeper.Interaction.WaterIntake.Assets",
	TunaSweeperBuildFlavorTests::TestFlags)

bool FTunaSweeperWaterIntakeAssetTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UBlueprint* WaterIntakeBlueprint = LoadObject<UBlueprint>(
		nullptr,
		TEXT("/Game/Interaction/BP_WaterIntake.BP_WaterIntake"));
	TestNotNull(TEXT("BP_WaterIntake loads"), WaterIntakeBlueprint);
	if (!WaterIntakeBlueprint || !WaterIntakeBlueprint->GeneratedClass)
	{
		return false;
	}

	TestTrue(
		TEXT("BP_WaterIntake uses the water intake actor parent"),
		WaterIntakeBlueprint->GeneratedClass->IsChildOf(ATunaSweeperBlockedIntakeScreenActor::StaticClass()));

	const ATunaSweeperBlockedIntakeScreenActor* WaterIntakeDefaults =
		Cast<ATunaSweeperBlockedIntakeScreenActor>(WaterIntakeBlueprint->GeneratedClass->GetDefaultObject());
	TestNotNull(TEXT("BP_WaterIntake has valid defaults"), WaterIntakeDefaults);
	if (!WaterIntakeDefaults)
	{
		return false;
	}

	const UStaticMeshComponent* FacilityMesh = WaterIntakeDefaults->GetFacilityMeshComponent();
	const UStaticMeshComponent* ScreenMesh = WaterIntakeDefaults->GetScreenMeshComponent();
	const UStaticMeshComponent* DebrisMesh = WaterIntakeDefaults->GetDebrisMeshComponent();
	TestNotNull(TEXT("Permanent facility mesh component exists"), FacilityMesh);
	TestNotNull(TEXT("Permanent screen mesh component exists"), ScreenMesh);
	TestNotNull(TEXT("Debris mesh component exists"), DebrisMesh);
	if (FacilityMesh && FacilityMesh->GetStaticMesh())
	{
		TestEqual(
			TEXT("Permanent facility uses renamed mesh"),
			FacilityMesh->GetStaticMesh()->GetPathName(),
			FString(TEXT("/Game/Meshes/Props/WaterIntake/SM_WaterIntake.SM_WaterIntake")));
	}
	else
	{
		AddError(TEXT("Permanent facility mesh is not assigned"));
	}

	if (ScreenMesh && ScreenMesh->GetStaticMesh())
	{
		TestEqual(
			TEXT("Permanent screen uses renamed screen mesh"),
			ScreenMesh->GetStaticMesh()->GetPathName(),
			FString(TEXT("/Game/Environment/Water/SM_WaterIntakeScreen.SM_WaterIntakeScreen")));
	}
	else
	{
		AddError(TEXT("Permanent screen mesh is not assigned"));
	}
	if (DebrisMesh && DebrisMesh->GetStaticMesh())
	{
		TestEqual(
			TEXT("Debris uses the authored screen debris mesh"),
			DebrisMesh->GetStaticMesh()->GetPathName(),
			FString(TEXT("/Game/Meshes/Props/WaterIntake/SM_ScreenDebris.SM_ScreenDebris")));
	}
	else
	{
		AddError(TEXT("Screen debris mesh is not assigned"));
	}


	TestEqual(TEXT("Crowbar is the clear-debris tool"), WaterIntakeDefaults->GetClearDebrisRequiredItemId(), 6003);
	TestEqual(TEXT("Replacement handle repairs the valve"), WaterIntakeDefaults->GetRepairValveRequiredItemId(), 6004);
	return true;
}

#endif
