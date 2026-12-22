#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

namespace TunaSweeperDisplaySettings
{
	TArray<FIntPoint> GetFullscreenOptions(EWindowMode::Type Mode);
	TArray<FIntPoint> BuildFullscreenOptions(EWindowMode::Type Mode, FIntPoint Desktop, const TArray<FIntPoint>& Supported);
	float SecondaryPercentage(EWindowMode::Type Mode, FIntPoint Target, FIntPoint Output);
}
