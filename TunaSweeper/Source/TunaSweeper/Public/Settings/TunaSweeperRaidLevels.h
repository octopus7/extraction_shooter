#pragma once

#include "CoreMinimal.h"

/** Stable gameplay identities. World packages and their baked coordinates remain distinct. */
namespace TunaSweeperRaidLevels
{
	inline const FName Forest(TEXT("RaidForest"));
	inline const FName Village(TEXT("RaidVillage"));
	inline const FName Plains(TEXT("RaidPlains"));
	inline const FName AntCave(TEXT("RaidAntCave"));
	inline const FName TideCave(TEXT("RaidTideCave"));

	/** Returns NAME_None for unregistered maps, including the development RaidMap. */
	TUNASWEEPER_API FName RegionForLevel(FName Level);
	/** Physical short name without the PIE prefix, for per-layout data. */
	TUNASWEEPER_API FName ShortName(FName Level);
	/** Keep the original package namespace for progress flags shared by a region. */
	TUNASWEEPER_API FName ProgressPackage(FName Package);
	TUNASWEEPER_API FName TravelPackage(FName Region);
	TUNASWEEPER_API bool SameLevel(FName A, FName B);
}
