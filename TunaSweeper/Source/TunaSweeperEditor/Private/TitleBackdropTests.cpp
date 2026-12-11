#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Animation/SkeletalMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "HAL/IConsoleManager.h"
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
			TActorIterator<ASkeletalMeshActor> Face(World);
			auto* Player = World->GetFirstPlayerController();
			if (!Test.TestTrue(TEXT("Title face and controller present"), Face && Player)) return true;
			auto CheckCharacter = [&](bool bHidden)
			{
				auto* Body = Face->GetAttachParentActor();
				Test.TestNotNull(TEXT("Face attached to title body"), Body);
				Test.TestEqual(TEXT("Body hidden only during capture"), Player->HiddenActors.Contains(Body), bHidden);
				Test.TestEqual(TEXT("Face hidden only during capture"), Player->HiddenActors.Contains(*Face), bHidden);
			};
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
				CheckCharacter(false);
				Test.TestEqual(TEXT("Title DOF median filter"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.PostfilterMethod"))->GetInt(), 1);
				Test.TestEqual(TEXT("Title DOF accumulation"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.AccumulatorQuality"))->GetInt(), 1);
				Test.TestEqual(TEXT("Title DOF rings"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.RingCount"))->GetInt(), 5);
				Test.TestFalse(TEXT("World draw restored"), Client->bDisableWorldRendering);
				Test.TestFalse(TEXT("Snapshot released"), Image->IsVisible() || Image->GetBrush().GetResourceObject());
			};
			Next = Now + 1.2;
			switch (Step++)
			{
			case 0:
				CheckLive();
				Test.TestTrue(TEXT("Title leaf cursor is installed"), Client->GetIsUsingSoftwareCursorWidgets() &&
					Client->HasSoftwareCursor(EMouseCursor::Default) &&
					Client->GetSoftwareCursorWidget(EMouseCursor::Hand) == Client->GetSoftwareCursorWidget(EMouseCursor::Default));
				break;
			case 1:
				Capture(Client, TEXT("TitleEdges.png"));
				Click(TEXT("SettingsButton"));
				CheckCharacter(true);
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
				CheckCharacter(true);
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
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckTitleBackdrop(*this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
	{
		TestFalse(TEXT("Title PIE ended"), GEditor->PlayWorld != nullptr);
		for (const TCHAR* Name : { TEXT("r.DOF.Gather.PostfilterMethod"), TEXT("r.DOF.Gather.AccumulatorQuality"), TEXT("r.DOF.Gather.RingCount") })
		{
			const auto* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			TestFalse(Name, (Variable->GetFlags() & ECVF_SetByMask) == ECVF_SetByTemp);
		}
	}, 0.5f));
	return true;
}
#endif
