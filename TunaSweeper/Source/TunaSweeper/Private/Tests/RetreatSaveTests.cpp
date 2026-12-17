#if WITH_DEV_AUTOMATION_TESTS
#include "Game/TunaSweeperGameInstance.h"
#include "Game/TunaSweeperSafeSave.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Retreat/RetreatSave.h"
#include "Settings/TunaSweeperBuildFlavor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatSaveTest, "TunaSweeper.Save.Retreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatSaveTest::RunTest(const FString& Parameters)
{
	const FString Root = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense/Retreat") / FGuid::NewGuid().ToString();
	if (!TestTrue(TEXT("Use isolated storage"), TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Root)))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(FString());
		IFileManager::Get().DeleteDirectory(*Root, false, true);
	};

	const FString Main = Root / TEXT("TunaSweeperSave_Slot01.sav");
	const FString Primary = URetreatSave::FilePath(1);
	const FString Previous = TunaSweeperSafeSave::GetPreviousFilePath(Primary);
	const TArray<uint8> Original = {45, 50, 90, 150};
	TestTrue(TEXT("Fixture"), FFileHelper::SaveArrayToFile(Original, *Main));
	auto* One = URetreatSave::Load(1);
	if (!TestNotNull(TEXT("Initial slot"), One)) return false;
	TestTrue(TEXT("No write before the first edit"), One->ClearedIds.IsEmpty() && !URetreatSave::Exists(1));
	One->ClearedIds = {TEXT("Tree.001"), TEXT("Weeds.001"), TEXT("Path.001"), TEXT("Bed.001")};
	const auto Legacy = [](const USaveGame& Object)
	{
		const auto* Save = Cast<URetreatSave>(&Object);
		return Save && Save->Version == 1 && Save->Buildings.IsEmpty();
	};
	if (!TestTrue(TEXT("Empty building list in version 1"), TunaSweeperSafeSave::SaveGameFileFailClosed(
			One, Primary, Legacy, TunaSweeperSafeSave::EReadPolicy::RequireEnvelope))) return false;
	One = URetreatSave::Load(1);
	if (!TestTrue(TEXT("Preserve legacy clearing on read"), One && One->Version == 1 &&
		One->ClearedIds.Num() == 4 && One->Buildings.IsEmpty())) return false;
	FRetreatPlan& Cabin = One->Buildings.AddDefaulted_GetRef();
	Cabin.Id = FGuid::NewGuid();
	Cabin.Floors.Add(FIntPoint(0, 0), ERetreatFloor::Interior);
	Cabin.Floors.Add(FIntPoint(1, 0), ERetreatFloor::Porch);
	const FGuid BuildingId = Cabin.Id;
	One->Version = 2;
	const auto FirstFloor = [](const USaveGame& Object)
	{
		const auto* Save = Cast<URetreatSave>(&Object);
		return Save && (Save->Version == 1 || Save->Version == 2);
	};
	if (!TestTrue(TEXT("Save a first-floor-only home"), TunaSweeperSafeSave::SaveGameFileFailClosed(
		One, Primary, FirstFloor, TunaSweeperSafeSave::EReadPolicy::RequireEnvelope))) return false;
	One = URetreatSave::Load(1);
	if (!TestTrue(TEXT("Read version 2 without changing the old plan"), One && One->Version == 2 &&
		One->Buildings.Num() == 1 && One->Buildings[0].Id == BuildingId && One->Buildings[0].Stairs.IsEmpty() &&
		One->Buildings[0].UpperFloors.IsEmpty() && One->ClearedIds.Num() == 4)) return false;
	One->Buildings[0].UpperFloors.Add(FIntPoint(0, 0));
	One->Version = 3;
	if (!TestTrue(TEXT("Write version 3 fixture"), TunaSweeperSafeSave::SaveGameFileFailClosed(
		One, Primary, [](const USaveGame& Object)
		{
			const auto* Save = Cast<URetreatSave>(&Object);
			return Save && (Save->Version == 2 || Save->Version == 3);
		}, TunaSweeperSafeSave::EReadPolicy::RequireEnvelope))) return false;
	One = URetreatSave::Load(1);
	if (!TestTrue(TEXT("Version 3 starts with green space"), One && One->Paths.IsEmpty() &&
		One->Buildings.Num() == 1 && One->Buildings[0].UpperFloors.Contains({0,0}))) return false;
	One->Paths.Add({-1, 0}, ERetreatPath::Dirt);
	One->Paths.Add({-2, 0}, ERetreatPath::Stone);
	One->Version = 4;
	if (!TestTrue(TEXT("Write version 4 paths"), TunaSweeperSafeSave::SaveGameFileFailClosed(
		One, Primary, [](const USaveGame& Object)
		{
			const auto* Save = Cast<URetreatSave>(&Object);
			return Save && (Save->Version == 3 || Save->Version == 4);
		}, TunaSweeperSafeSave::EReadPolicy::RequireEnvelope))) return false;
	One = URetreatSave::Load(1);
	if (!TestTrue(TEXT("Preserve legacy paths without inventing a dirt underlay"), One && One->Version == 4 &&
		One->Paths.FindRef({-1,0}) == ERetreatPath::Dirt && One->Paths.FindRef({-2,0}) == ERetreatPath::Stone &&
		One->Garden.IsEmpty())) return false;
	One->Paths.Add({-3, 0}, ERetreatPath::StoneOnDirt);
	auto& Fence = One->Garden.AddDefaulted_GetRef();
	Fence.Id = FGuid::NewGuid();
	Fence.Length = 0;
	TestFalse(TEXT("No zero-length fences"), One->Write());
	Fence.Length = 230;
	Fence.Yaw = 37.f;
	if (!TestTrue(TEXT("Upgrade on first layered edit"), One->Write() && One->Version == 5)) return false;
	auto* Two = URetreatSave::Load(2);
	if (!TestNotNull(TEXT("Second slot"), Two)) return false;
	TestTrue(TEXT("Slot isolation"), Two->ClearedIds.IsEmpty() && Two->Buildings.IsEmpty());
	Two->ClearedIds.Add(TEXT("Tree.099"));
	TestTrue(TEXT("Other slot can save"), Two->Write());
	One->ClearedIds.Add(TEXT("Tree.002"));
	TestTrue(TEXT("Second edit"), One->Write());
	auto* Loaded = URetreatSave::Load(1);
	if (!TestNotNull(TEXT("Reload"), Loaded)) return false;
	TestEqual(TEXT("All cleared objects"), Loaded->ClearedIds.Num(), 5);

	TestTrue(TEXT("Replace primary with damaged bytes"), FFileHelper::SaveArrayToFile(Original, *Primary));
	Loaded = URetreatSave::Load(1);
	if (!TestNotNull(TEXT("Recover previous"), Loaded)) return false;
	TestEqual(TEXT("Recovered edits"), Loaded->ClearedIds.Num(), 4);
	TestTrue(TEXT("Recovered house and porch"), Loaded->Version == 5 && Loaded->Buildings.Num() == 1 &&
		Loaded->Buildings[0].Id == BuildingId && Loaded->Buildings[0].Inside({0, 0}) &&
		Loaded->Buildings[0].UpperFloors.Contains({0, 0}) &&
		Loaded->Buildings[0].Floors.FindRef({1, 0}) == ERetreatFloor::Porch);
	TestTrue(TEXT("Recovered both ground layers"), Loaded->Paths.OrderIndependentCompareEqual(One->Paths));
	TestTrue(TEXT("Recovered fence"), Loaded->Garden.Num() == 1 && Loaded->Garden[0].Id == Fence.Id &&
	         Loaded->Garden[0].Length == 230 && Loaded->Garden[0].Yaw == 37.f);
	TestTrue(TEXT("Recovered path and weeds"), Loaded->ClearedIds.Contains(TEXT("Path.001")) &&
		Loaded->ClearedIds.Contains(TEXT("Weeds.001")));
	TestTrue(TEXT("Detect other slot"), IFileManager::Get().Copy(*Primary, *URetreatSave::FilePath(2)) == COPY_OK);
	TestTrue(TEXT("Damage previous"), FFileHelper::SaveArrayToFile(Original, *Previous));
	TestNull(TEXT("Do not open another slot or reset the plot"), URetreatSave::Load(1));
	TestFalse(TEXT("Fail closed on mismatch"), One->Write());
	TArray<uint8> After;
	TestTrue(TEXT("No progress changes"), FFileHelper::LoadFileToArray(After, *Main) && After == Original);
	TestTrue(TEXT("Delete sidecar-only slot"), NewObject<UTunaSweeperGameInstance>()->DeleteSaveSlot(1));
	TestFalse(TEXT("No previous or primary remains"), URetreatSave::Exists(1));
	TestTrue(TEXT("Other slot untouched"), URetreatSave::Exists(2));
	return true;
}
#endif
