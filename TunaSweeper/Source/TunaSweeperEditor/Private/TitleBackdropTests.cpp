#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "HAL/IConsoleManager.h"
#include "Settings/TunaSweeperGameUserSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/TunaSweeperIntroMenuWidget.h"
#include "Widgets/SViewport.h"

namespace
{
	class FCheckTitleBackdrop : public IAutomationLatentCommand
	{
		FAutomationTestBase& Test;
		double Started = 0;
		double Next = 0;
		int32 Step = 0;
		TWeakObjectPtr<UObject> FirstTexture;

		void Capture(UGameViewportClient* Client, const TCHAR* Name)
		{
			TArray<FColor> Pixels;
			FIntVector Size = FIntVector::ZeroValue;
			auto View = Client->GetGameViewportWidget();
			if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)) return;
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name));
		}
	public:
		explicit FCheckTitleBackdrop(FAutomationTestBase& InTest) : Test(InTest) {}
		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (!Started) Started = Now;
			if (Now - Started > 65) { Test.AddError(TEXT("Title snapshot PIE timed out")); return true; }
			if (Now < Next || !GEditor->PlayWorld) return false;
			auto* World = GEditor->PlayWorld.Get();
			auto* Client = World->GetGameViewport();
			TArray<UUserWidget*> Menus;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, UTunaSweeperIntroMenuWidget::StaticClass(), true);
			if (!Client || Menus.IsEmpty()) return false;
			auto* Tree = Menus[0]->WidgetTree.Get();
			auto Find = [Tree](FName Name)
			{
				UWidget* Result = nullptr;
				Tree->ForEachWidgetAndDescendants([&](UWidget* W){ if (W->GetFName() == Name) Result = W; });
				return Result;
			};
			auto Click = [&](FName Name)
			{
				auto* Button = Cast<UButton>(Find(Name));
				if (Test.TestNotNull(Name.ToString(), Button)) Button->OnClicked.Broadcast();
			};
			auto* Image = Cast<UImage>(Find(TEXT("TitleSnapshot")));
			if (!Test.TestNotNull(TEXT("Snapshot layer"), Image)) return true;
			auto CheckFrozen = [&]()
			{
				Test.TestTrue(TEXT("World draw stopped"), Client->bDisableWorldRendering);
				Test.TestTrue(TEXT("Snapshot visible"), Image->IsVisible());
				auto* Texture = Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
				Test.TestTrue(TEXT("Small scene capture"), Texture && Texture->GetSizeX() == 128);
			};
			auto CheckLive = [&]()
			{
				const auto* Percentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
				const auto* DLSS = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable"));
				Test.TestTrue(TEXT("Title uses native resolution"), Percentage && Percentage->GetFloat() == 100.f);
				Test.TestFalse(TEXT("Title disables DLSS"), DLSS && DLSS->GetInt() != 0);
				Test.TestFalse(TEXT("Title does not dynamically reduce resolution"), GEngine->GetDynamicResolutionUserSetting());
				Test.TestFalse(TEXT("World draw restored"), Client->bDisableWorldRendering);
				Test.TestFalse(TEXT("Snapshot released"), Image->IsVisible() || Image->GetBrush().GetResourceObject());
			};
			Next = Now + 1.2;
			switch (Step++)
			{
			case 0:
			{
				CheckLive();
				const auto* Settings = UTunaSweeperGameUserSettings::Get();
				if (!Test.TestNotNull(TEXT("Game settings"), Settings)) return true;
				const auto SavedMode = Settings->GetPreferredDLSSMode();
				UTunaSweeperGameUserSettings::ApplyWorldUpscaling(World, ETunaSweeperTitleDLSSMode::Performance);
				CheckLive();
				Test.TestTrue(TEXT("Title override preserves the preference"), Settings->GetPreferredDLSSMode() == SavedMode);
				break;
			}
			case 1:
				Capture(Client, TEXT("TitleNativePIE.png"));
				Click(TEXT("SettingsButton"));
				break;
			case 2:
				CheckFrozen();
				Capture(Client, TEXT("TitleSettingsPIE.png"));
				FirstTexture = Image->GetBrush().GetResourceObject();
				Click(TEXT("SettingsInterfaceTabButton"));
				break;
			case 3:
				CheckFrozen();
				Test.TestTrue(TEXT("Tabs reuse capture"), FirstTexture.Get() == Image->GetBrush().GetResourceObject());
				Click(TEXT("BackFromSettingsButton"));
				break;
			case 4:
				CheckLive();
				if (TunaSweeperBuildFlavor::IsDemo()) return true;
				Click(TEXT("SlotSelectButton"));
				Click(TEXT("SaveSlot1Button"));
				break;
			case 5:
				CheckFrozen();
				Capture(Client, TEXT("TitleSlotsPIE.png"));
				Click(TEXT("BackToMainMenuButton"));
				break;
			default:
				CheckLive();
				// A back action before the next scene draw must cancel the pending capture.
				Click(TEXT("SlotSelectButton"));
				Click(TEXT("BackToMainMenuButton"));
				CheckLive();
				return true;
			}
			return false;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleBackdropTest, "TunaSweeper.UI.Title.SnapshotPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitleBackdropTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/IntroMap.umap"), false, true)) return false;
	const auto Handle = MakeShared<FDelegateHandle>();
	*Handle = FWorldDelegates::OnWorldCleanup.AddLambda([this, Handle](UWorld* World, bool, bool)
	{
		if (World->WorldType != EWorldType::PIE || !World->GetMapName().EndsWith(TEXT("IntroMap"))) return;
		FWorldDelegates::OnWorldCleanup.Remove(*Handle);
		Handle->Reset();
		const auto* Settings = UTunaSweeperGameUserSettings::Get();
		if (!TestNotNull(TEXT("Settings at title exit"), Settings)) return;
		const auto Mode = Settings->GetPreferredDLSSMode();
		const bool bExpectedDLSS = Mode != ETunaSweeperTitleDLSSMode::Off && Settings->SupportsDLSSMode(Mode);
		const auto* DLSS = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable"));
		TestEqual(TEXT("Title exit restores gameplay DLSS"), DLSS && DLSS->GetInt() != 0, bExpectedDLSS);
		const auto* Percentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		if (bExpectedDLSS)
			TestTrue(TEXT("Gameplay restores DLSS input scale"), Percentage && Percentage->GetFloat() < 100.f);
		else
			TestTrue(TEXT("Gameplay restores preset input scale"), Percentage && Percentage->GetFloat() ==
				(Settings->GetSelectedGraphicsPreset() == ETunaSweeperGraphicsPreset::VeryLow ? 50.f : 100.f));
		TestEqual(TEXT("Title exit restores dynamic resolution"), GEngine->GetDynamicResolutionUserSetting(), Settings->IsDynamicResolutionEnabled());
	});
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckTitleBackdrop(*this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	// EndPlay is queued. Require a real cleanup callback before declaring success.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Handle]()
	{
		if (Handle->IsValid())
		{
			FWorldDelegates::OnWorldCleanup.Remove(*Handle);
			AddError(TEXT("PIE ended without observing title world cleanup"));
		}
	}, .5f));
	return true;
}
#endif
