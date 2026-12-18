#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperLaserSightComponent.h"
#include "Weapon/TunaSweeperWeapon.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Widgets/SViewport.h"
#include "Misc/FileHelper.h"

namespace ArenaCapture
{
	// Opt in only on an isolated arena recording process. The per-view list
	// belongs to this PIE controller and is discarded with the take.
	inline void ApplyViewOverrides(APlayerController& PC)
	{
		static const bool bHideLaser = FParse::Param(FCommandLine::Get(), TEXT("BossCaptureNoLaser"));
		if (!bHideLaser || PC.GetWorld()->WorldType != EWorldType::PIE) return;
		const auto* Player = Cast<ATunaSweeperTopDownCharacter>(PC.GetPawn());
		const auto* Gun = Player ? Player->GetEquippedWeapon() : nullptr;
		if (auto* Beam = Gun ? Gun->FindComponentByClass<UTunaSweeperLaserSightComponent>() : nullptr)
			PC.HiddenPrimitiveComponents.AddUnique(Beam);
	}

	// Use the player's real projection, including aspect ratio and the
	// current game camera. The boss bar and quick slots need clear margins.
	inline bool InFiringView(APlayerController& PC, const FVector& Player, const FVector& Target)
	{
		int32 Width, Height;
		PC.GetViewportSize(Width, Height);
		auto Clear = [&](const FVector& Point)
		{
			FVector2D Pixel;
			return PC.ProjectWorldLocationToScreen(Point,Pixel,true) &&
				Pixel.X > Width*.08 && Pixel.X < Width*.92 && Pixel.Y > Height*.12 && Pixel.Y < Height*.84;
		};
		FVector Eye;
		FRotator View;
		PC.GetPlayerViewPoint(Eye, View);
		const double Depth = (Target-Eye) | View.Vector();
		return Depth > 0. && Depth < 1950. && Clear(Player) && Clear(Target);
	}

	inline void Save(const FString& Folder, const FString& Name)
	{
		if (!FApp::CanEverRender()) return;
		TArray<FColor> Pixels;
		FIntVector Size = FIntVector::ZeroValue;
		const TSharedPtr<SViewport> ViewportWidget = GEngine->GetGameViewportWidget();
		const bool bCapturedSlate = ViewportWidget.IsValid() && FSlateApplication::IsInitialized() &&
			FSlateApplication::Get().TakeScreenshot(ViewportWidget.ToSharedRef(), Pixels, Size);
		if (!bCapturedSlate)
		{
			FViewport* Viewport = GEditor->GetPIEViewport();
			if (!ensure(Viewport && Viewport->ReadPixels(Pixels))) return;
			Size = FIntVector(Viewport->GetSizeXY().X, Viewport->GetSizeXY().Y, 0);
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
		const FString Directory = FPaths::ProjectSavedDir() / TEXT("Screenshots") / Folder;
		IFileManager::Get().MakeDirectory(*Directory, true);
		ensure(FFileHelper::SaveArrayToFile(Png, *(Directory / Name)));
	}
}

#endif
