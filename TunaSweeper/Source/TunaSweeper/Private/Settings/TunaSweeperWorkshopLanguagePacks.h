#pragma once

#include "CoreMinimal.h"

namespace TunaSweeperWorkshopLanguagePacks
{
	void AppendInstalled(TMap<FString, FString>& Paths);
#if WITH_DEV_AUTOMATION_TESTS
	extern const TMap<uint64, FString>* InstalledForTesting;
#endif
}
