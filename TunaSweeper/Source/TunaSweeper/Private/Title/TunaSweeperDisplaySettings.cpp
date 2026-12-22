#include "Title/TunaSweeperDisplaySettings.h"

#include "DynamicRHI.h"
#include "Framework/Application/SlateApplication.h"
#include "Settings/TunaSweeperGameUserSettings.h"

namespace TunaSweeperDisplaySettings
{
	TArray<FIntPoint> BuildFullscreenOptions(EWindowMode::Type Mode, FIntPoint Desktop, const TArray<FIntPoint>& Supported)
	{
		if (Mode == EWindowMode::Windowed || Desktop.X <= 0 || Desktop.Y <= 0)
		{
			return {};
		}

		TArray<FIntPoint> Options;
		auto Add = [&](FIntPoint Size)
		{
			// Uniform scaling allows one pixel of rounding (e.g. 1366x768).
			if (Size.X >= 1280 && Size.Y >= 720 && Size.X <= Desktop.X && Size.Y <= Desktop.Y &&
				FMath::Abs(int64(Size.X) * Desktop.Y - int64(Size.Y) * Desktop.X) <= Desktop.Y)
			{
				Options.AddUnique(Size);
			}
		};
		if (Mode == EWindowMode::Fullscreen)
		{
			for (FIntPoint Size : Supported)
			{
				Add(Size);
			}
		}
		else
		{
			for (int32 Height : {720, 900, 1080, 1440, 2160})
			{
				Add(FIntPoint(FMath::RoundToInt(double(Desktop.X) * Height / Desktop.Y), Height));
			}
		}
		Options.AddUnique(Desktop);
		Options.Sort([](FIntPoint A, FIntPoint B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });
		return Options;
	}

	TArray<FIntPoint> GetFullscreenOptions(EWindowMode::Type Mode)
	{
		const UTunaSweeperGameUserSettings* Settings = UTunaSweeperGameUserSettings::Get();
		if (!Settings || Mode == EWindowMode::Windowed)
		{
			return {};
		}

		TArray<FIntPoint> Supported;
		if (Mode == EWindowMode::Fullscreen && GDynamicRHI && FSlateApplication::IsInitialized())
		{
			const FDisplayMetrics& Metrics = FSlateApplication::Get().GetCachedDisplayMetricsByRef();
			const int32 Index = Metrics.GetClosestMonitorFromIDAndIndex(Settings->GetDisplayID(), Settings->GetDisplayIndex());
			if (Metrics.MonitorInfo.IsValidIndex(Index))
			{
				FScreenResolutionArray Modes;
				RHIGetAvailableResolutionsForDisplay(Modes, true, Metrics.MonitorInfo[Index].NativeHandle);
				for (const FScreenResolutionRHI& Size : Modes)
				{
					Supported.Emplace(Size.Width, Size.Height);
				}
			}
		}
		return BuildFullscreenOptions(Mode, Settings->GetDesktopResolution(), Supported);
	}

	float SecondaryPercentage(EWindowMode::Type Mode, FIntPoint Target, FIntPoint Output)
	{
		return Mode == EWindowMode::Windowed || Output.Y <= 0 ? 0.f : 100.f * Target.Y / Output.Y;
	}
}
