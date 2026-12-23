#include "Settings/TunaSweeperRaidLevels.h"

#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Settings/TunaSweeperBuildTargetSettings.h"

namespace TunaSweeperRaidLevels
{
	namespace
	{
		const FName OriginalForest(TEXT("/Game/MainRaid/RaidForest"));
		const FName OriginalVillage(TEXT("/Game/MainRaid/RaidVillage"));
		const FName DefaultForest(TEXT("/Game/MainRaid/RaidForest_Wildwood"));
		const FName DefaultVillage(TEXT("/Game/MainRaid/RaidVillage_Prairie"));

		FName SelectedWorld(const TArray<FName>& Maps, FName Original, FName Default)
		{
			if (Maps.IsEmpty() || Maps[0].IsNone()) return Default;
			// The old layout is available only in the editor.
			if (!GIsEditor && Maps[0] == Original) return Default;
			return Maps[0];
		}

		const FName PlainsPackage(TEXT("/Game/MainRaid/RaidPlains"));
		const FName AntCavePackage(TEXT("/Game/MainRaid/RaidAntCave"));
		const FName TideCavePackage(TEXT("/Game/MainRaid/RaidTideCave"));

		FName RegionForPackage(const FString& Name)
		{
			const bool bShort = FPackageName::IsShortPackageName(Name);
			const FName Key(*Name);
			const auto Matches = [Key, bShort](FName Package)
			{
				return Package == Key || (bShort && FPackageName::GetShortFName(Package) == Key);
			};
			if (Matches(OriginalForest)) return Forest;
			if (Matches(OriginalVillage)) return Village;
			if (Matches(PlainsPackage)) return Plains;
			if (Matches(AntCavePackage)) return AntCave;
			if (Matches(TideCavePackage)) return TideCave;
			const auto* Settings = GetDefault<UTunaSweeperBuildTargetSettings>();
			if (Settings->ForestMaps.ContainsByPredicate(Matches) || Matches(SelectedWorld(Settings->ForestMaps, OriginalForest, DefaultForest))) return Forest;
			if (Settings->VillageMaps.ContainsByPredicate(Matches) || Matches(SelectedWorld(Settings->VillageMaps, OriginalVillage, DefaultVillage))) return Village;
			return NAME_None;
		}
	}

	FName RegionForLevel(FName Level)
	{
		return Level.IsNone() ? NAME_None : RegionForPackage(UWorld::RemovePIEPrefix(Level.ToString()));
	}

	FName ShortName(FName Level)
	{
		return FName(*UWorld::RemovePIEPrefix(FPackageName::GetShortName(Level.ToString())));
	}

	FName ProgressPackage(FName Package)
	{
		const FName Region = RegionForLevel(Package);
		if (Region == Forest) return OriginalForest;
		if (Region == Village) return OriginalVillage;
		return FName(*UWorld::RemovePIEPrefix(Package.ToString()));
	}

	FName TravelPackage(FName Region)
	{
		const auto* Settings = GetDefault<UTunaSweeperBuildTargetSettings>();
		if (Region == Forest) return SelectedWorld(Settings->ForestMaps, OriginalForest, DefaultForest);
		if (Region == Village) return SelectedWorld(Settings->VillageMaps, OriginalVillage, DefaultVillage);
		if (Region == Plains) return PlainsPackage;
		if (Region == AntCave) return AntCavePackage;
		if (Region == TideCave) return TideCavePackage;
		return NAME_None;
	}

	bool SameLevel(FName A, FName B)
	{
		if (A.IsNone() || B.IsNone()) return false;
		if (A == B) return true;
		const FString Left = UWorld::RemovePIEPrefix(A.ToString());
		const FString Right = UWorld::RemovePIEPrefix(B.ToString());
		const FName LeftRegion = RegionForPackage(Left);
		const FName RightRegion = RegionForPackage(Right);
		if (!LeftRegion.IsNone() || !RightRegion.IsNone()) return LeftRegion == RightRegion;
		if (FPackageName::IsShortPackageName(Left) || FPackageName::IsShortPackageName(Right))
			return FPackageName::GetShortName(Left) == FPackageName::GetShortName(Right);
		return Left == Right;
	}
}
