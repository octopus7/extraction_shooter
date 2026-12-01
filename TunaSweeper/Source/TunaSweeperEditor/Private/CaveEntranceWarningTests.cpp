#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AssetCompilingManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Interaction/CaveEntrance.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/TunaSweeperPlayerController.h"
#include "RenderingThread.h"
#include "Settings/TunaSweeperLanguage.h"
#include "Slate/WidgetRenderer.h"
#include "UI/Astra/CaveEntranceWarningGPT62Astra.h"
#include "WidgetBlueprint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaveEntranceWarningTest, "TunaSweeper.UI.CaveEntranceWarning",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCaveEntranceWarningTest::RunTest(const FString&)
{
    auto* Blueprint = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/Astra/WBP_CaveEntranceWarning_GPT62Astra"));
    if (!TestNotNull(TEXT("Saved Blueprint"), Blueprint) || !TestNotNull(TEXT("Compiled widget"), Blueprint->GeneratedClass.Get()) ||
        !TestNotNull(TEXT("Designer tree"), Blueprint->WidgetTree.Get()) || !TestNotNull(TEXT("Designer root"), Blueprint->WidgetTree->RootWidget.Get())) return false;
    const FString OriginalCulture = FInternationalization::Get().GetCurrentCulture()->GetName();
    ON_SCOPE_EXIT { FInternationalization::Get().SetCurrentCulture(OriginalCulture); };

    // Use a transient world and the real text subsystem without loading the player's save.
    AddExpectedError(TEXT("Duplicate text string key ui.common.confirm found while loading UI data"), EAutomationExpectedErrorFlags::Contains, 0);
    struct FContextAccess : UGameInstance
    {
        static void Attach(UGameInstance* Game, FWorldContext* Context)
        {
            auto Member = &FContextAccess::WorldContext;
            Game->*Member = Context;
        }
    };
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    auto* Game = NewObject<UTunaSweeperGameInstance>(GEngine);
    FContextAccess::Attach(Game, &Context);
    Context.OwningGameInstance = Game;
    World->SetGameInstance(Game);
    Game->UGameInstance::Init();
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        Game->UGameInstance::Shutdown();
        World->SetGameInstance(nullptr);
        Context.OwningGameInstance = nullptr;
        FContextAccess::Attach(Game, nullptr);
        GEngine->DestroyWorldContext(World);
        World->RemoveFromRoot();
    };
    auto* Controller = World->SpawnActor<ATunaSweeperPlayerController>();
    auto* Player = NewObject<ULocalPlayer>(GEngine);
    Game->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
    Controller->SetPlayer(Player);
    World->AddController(Controller);
    auto* Entrance = World->SpawnActor<ACaveEntrance>();
    TestEqual(TEXT("Fixed cave destination"), Entrance->GetDestination(), ETunaSweeperLevelTravelDestination::AntCave);
    TestFalse(TEXT("Travel rejects missing player"), Entrance->TravelToTargetLevel(nullptr));

    for (const auto Language : TunaSweeperLanguage::SupportedLanguages)
    {
        Game->SetCurrentTextLanguage(Language, false);
        auto* Dialog = CreateWidget<UCaveEntranceWarningGPT62Astra>(Controller, Blueprint->GeneratedClass.Get());
        if (!TestNotNull(TEXT("Instantiated saved Blueprint"), Dialog) || !TestTrue(TEXT("Bound designer controls"), Dialog->HasAuthoredControls())) return false;
        Dialog->IsEntranceAvailable.BindLambda([] { return true; });
        const auto Slate = Dialog->TakeWidget();
        TestEqual(TEXT("Cancel has initial focus"), Dialog->GetDesiredFocusWidget(), static_cast<UWidget*>(Dialog->CancelButton));
        const auto CheckLabel = [&](const UTextBlock* Label, const TCHAR* Key)
        {
            const FText Expected = Game->ResolveLocalizedText(Key, FText::GetEmpty());
            TestFalse(FString::Printf(TEXT("%s resolves"), Key), Expected.IsEmpty());
            TestTrue(FString::Printf(TEXT("%s on authored label"), Key), Label->GetText().EqualTo(Expected));
        };
        CheckLabel(Dialog->TitleText, TEXT("ui.cave_entrance.warning_title"));
        CheckLabel(Dialog->BodyText, TEXT("ui.cave_entrance.warning_body"));
        CheckLabel(Dialog->CancelText, TEXT("ui.common.cancel"));
        CheckLabel(Dialog->ConfirmText, TEXT("ui.cave_entrance.confirm"));
        const FLinearColor TitleColor = Dialog->TitleText->GetColorAndOpacity().GetSpecifiedColor();
        TestTrue(TEXT("Red danger heading"), TitleColor.R > 2.f * FMath::Max(TitleColor.G, TitleColor.B));
        if (Language == ETunaSweeperItemTextLanguage::Korean && FApp::CanEverRender())
        {
            FAssetCompilingManager::Get().FinishAllCompilation();
            FWidgetRenderer Renderer(false);
            TStrongObjectPtr<UTextureRenderTarget2D> Target(Renderer.DrawWidget(Slate, FVector2D(1280,720)));
            FAssetCompilingManager::Get().FinishAllCompilation();
            Renderer.DrawWidget(Target.Get(), Slate, FVector2D(1280,720), 0.f);
            FlushRenderingCommands();
            const FGeometry& Card = Dialog->GetWidgetFromName(TEXT("DialogWidth"))->GetCachedGeometry();
            TestTrue(TEXT("Warning card centered within viewport"), Card.GetAbsolutePosition().Equals(
                (FVector2D(1280,720) - Card.GetAbsoluteSize()) * 0.5, 2.0));
            TestTrue(TEXT("Warning card leaves visible margins"), Card.GetAbsoluteSize().X < 900);
            FImage Image;
            const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/CaveEntrance");
            IFileManager::Get().MakeDirectory(*Directory, true);
            if (TestTrue(TEXT("Read rendered Korean warning"), FImageUtils::GetRenderTargetImage(Target.Get(), Image)))
            {
                Image.GammaSpace = EGammaSpace::Linear;
                FImage Display;
                Image.CopyTo(Display, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
                TestTrue(TEXT("Saved Korean warning preview"), FImageUtils::SaveImageByExtension(*(Directory / TEXT("Warning-KO.png")), Display));
            }
        }
        Dialog->Cancel();
    }

    auto CheckChoice = [&](const TCHAR* Description, bool bExpectedEnter, TFunctionRef<void(UCaveEntranceWarningGPT62Astra*)> Act)
    {
        auto* Dialog = CreateWidget<UCaveEntranceWarningGPT62Astra>(Controller, Blueprint->GeneratedClass.Get());
        int32 Calls = 0;
        bool bEnter = false;
        Dialog->IsEntranceAvailable.BindLambda([] { return true; });
        Dialog->OnChoice.BindLambda([&](bool Choice) { ++Calls; bEnter = Choice; });
        const auto Slate = Dialog->TakeWidget();
        TestEqual(TEXT("Opening the warning does not travel"), Calls, 0);
        Act(Dialog);
        TestEqual(Description, bEnter, bExpectedEnter);
        TestEqual(TEXT("Dialog resolves once"), Calls, 1);
        Dialog->ConfirmButton->OnClicked.Broadcast();
        TestEqual(TEXT("Repeated click cannot travel twice"), Calls, 1);
    };
    CheckChoice(TEXT("Enter requests travel"), true, [](auto* Dialog) { Dialog->ConfirmButton->OnClicked.Broadcast(); });
    CheckChoice(TEXT("Cancel dismisses"), false, [](auto* Dialog) { Dialog->CancelButton->OnClicked.Broadcast(); });
    CheckChoice(TEXT("Escape dismisses"), false, [&](auto* Dialog)
    {
        FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
        TestTrue(TEXT("Escape consumed"), Dialog->NativeOnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
    });
    CheckChoice(TEXT("Character no longer in range cannot confirm"), false, [](auto* Dialog)
    {
        Dialog->IsEntranceAvailable.BindLambda([] { return false; });
        Dialog->ConfirmButton->OnClicked.Broadcast();
    });
    CheckChoice(TEXT("Lost target auto-dismisses"), false, [](auto* Dialog)
    {
        Dialog->IsEntranceAvailable.BindLambda([] { return false; });
        Dialog->NativeTick(FGeometry(), 0.f);
    });
    CheckChoice(TEXT("External dismissal cancels"), false, [](auto* Dialog) { Dialog->NativeDestruct(); });
    return true;
}
#endif
