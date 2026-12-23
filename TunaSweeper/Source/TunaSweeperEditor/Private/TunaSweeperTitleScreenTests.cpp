#if WITH_DEV_AUTOMATION_TESTS
#include "Components/ScrollBox.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeExit.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Misc/FileHelper.h"
#include "Components/HorizontalBox.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "UI/TunaSweeperIntroMenuWidget.h"
#include "UI/TunaSweeperTitleWindParticleWidget.h"
#include "UI/TunaSweeperGraphicsSettingsWidget.h"
#include "UI/TunaSweeperOptionRowWidget.h"
#include "UI/TunaSweeperCheckIndicatorWidget.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
#include "Engine/GameInstance.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"
#include "Framework/Application/SlateApplication.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleScreenAssetTest,
	"TunaSweeper.UI.Title.ScreenAssetsAndTransitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTitleScreenAssetTest::RunTest(const FString& Parameters)
{
	const FString TestIni = FConfigCacheIni::NormalizeConfigIniPath(
		FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("TitleQA"), TEXT(".ini")));
	GConfig->Add(TestIni, FConfigFile());
	TGuardValue<FString> Guard(GGameUserSettingsIni, TestIni);
	ON_SCOPE_EXIT
	{
		GConfig->UnloadFile(TestIni);
		IFileManager::Get().Delete(*TestIni);
	};
	UClass* Class = LoadClass<UTunaSweeperIntroMenuWidget>(nullptr, TEXT("/Game/UI/WBP_IntroMenu.WBP_IntroMenu_C"));
	if (!TestNotNull(TEXT("Intro class loads"), Class)) return false;
	UTunaSweeperIntroMenuWidget* Menu = CreateWidget<UTunaSweeperIntroMenuWidget>(GEditor->GetEditorWorldContext().World(), Class);
	if (!TestNotNull(TEXT("Intro instance"), Menu)) return false;
	Menu->AddToRoot();
	TSharedRef<SWidget> Slate = Menu->TakeWidget();
	Menu->BindScreenWidgets();
	UButton* Trailer = Cast<UButton>(Menu->FindIntroWidget(TEXT("TrailerModeButton")));
	TestTrue(TEXT("Title trailer button is enabled and handles clicks"), Trailer && Trailer->GetIsEnabled() && Trailer->OnClicked.IsBound());
	for (const TCHAR* Name : { TEXT("LaboratoryButton"), TEXT("LaboratoryButtonBox"),
		TEXT("OnlineCoopButton"), TEXT("OnlineCoopButtonBox") })
		TestNull(FString::Printf(TEXT("Unused title entry is absent: %s"), Name), Menu->FindIntroWidget(Name));
	TestNull(TEXT("Demo version ribbon is absent from the title menu"), Menu->DemoBuildImage.Get());
	TestNull(TEXT("Demo version ribbon has no attached widget"), Menu->FindIntroWidget(TEXT("DemoBuildImage")));
	TestNull(TEXT("Wishlist button is absent from the title menu"), Menu->FindIntroWidget(TEXT("SteamDemoWishlistButton")));
	TestNull(TEXT("Wishlist row is absent from the title menu"), Menu->FindIntroWidget(TEXT("SteamDemoWishlistButtonBox")));
	for (const TCHAR* Name : { TEXT("TitleFishCursor"), TEXT("TitleGoldLine"), TEXT("TitleGlint") })
	{
		const auto* Image = Cast<UImage>(Menu->FindIntroWidget(Name));
		TestTrue(Name, Image && Image->GetBrush().GetResourceObject() && Image->GetVisibility() == ESlateVisibility::HitTestInvisible);
	}
	TestTrue(TEXT("Slot and start label share a row"), Menu->CurrentSaveSlotBox && Menu->StartButtonText &&
		Cast<UHorizontalBox>(Menu->StartButtonText->GetParent()) &&
		Menu->CurrentSaveSlotBox->GetParent() == Menu->StartButtonText->GetParent());
	for (const TCHAR* Name : { TEXT("StartButtonText"), TEXT("CurrentSaveSlotText"), TEXT("SettingsButtonText"),
		TEXT("SaveSlotPanelTitleText"), TEXT("SaveSlot1Text"), TEXT("DeleteSaveSlotButtonText"),
		TEXT("SettingsTitleText"), TEXT("SettingsGraphicsTabButtonText") })
	{
		const auto* Label = Cast<UTextBlock>(Menu->FindIntroWidget(Name));
		TestTrue(FString::Printf(TEXT("%s uses the localized UI font"), Name),
			Label && GetNameSafe(Label->GetFont().FontObject) == TEXT("F_TunaSweeperUI"));
	}
	for (auto* Action : { Menu->StartButton.Get(), Menu->SlotSelectButton.Get(), Menu->SettingsButton.Get(), Menu->QuitButton.Get(), Trailer })
	{
		TestTrue(TEXT("Title actions have no background"), Action && Action->GetStyle().Normal.DrawAs == ESlateBrushDrawType::NoDrawType
			&& Action->GetStyle().Hovered.DrawAs == ESlateBrushDrawType::NoDrawType);
	}
	for (const TPair<const TCHAR*, float>& Spacing : {
		TPair<const TCHAR*, float>(TEXT("StartButtonBox"), 14.0f),
		TPair<const TCHAR*, float>(TEXT("SettingsButtonBox"), 0.0f)})
	{
		const USizeBox* ButtonBox = Cast<USizeBox>(Menu->FindIntroWidget(Spacing.Key));
		const UVerticalBoxSlot* ButtonSlot = ButtonBox ? Cast<UVerticalBoxSlot>(ButtonBox->Slot) : nullptr;
		TestTrue(
			FString::Printf(TEXT("%s has a vertical-box slot"), Spacing.Key),
			ButtonSlot != nullptr);
		if (ButtonSlot)
		{
			TestEqual(
				FString::Printf(TEXT("%s bottom spacing"), Spacing.Key),
				ButtonSlot->GetPadding().Bottom,
				Spacing.Value);
		}
	}
	for (const TCHAR* Name : { TEXT("MainMenuPanelView"), TEXT("SaveSlotPanelView"), TEXT("SettingsPanelView"), TEXT("DemoNoticePanelView"), TEXT("TitleGraphicsSettingsWidget") })
		TestNotNull(FString::Printf(TEXT("Child WBP %s"), Name), Cast<UUserWidget>(Menu->FindIntroWidget(Name)));
	const bool bCreditsButtonAbsent = TestNull(
		TEXT("Credits button is absent"),
		Menu->FindIntroWidget(TEXT("CreditsButton")));
	const bool bCreditsScreenAbsent = TestNull(
		TEXT("Credits screen is absent"),
		Menu->FindIntroWidget(TEXT("CreditsPanelView")));
	if (!bCreditsButtonAbsent || !bCreditsScreenAbsent)
	{
		Menu->NativeDestruct();
		Menu->RemoveFromRoot();
		return false;
	}
	TestNotNull(TEXT("Bound development button"), Menu->SettingsDevelopmentTabButton.Get());
	TestNotNull(TEXT("Bound graphics widget"), Menu->TitleGraphicsSettingsWidget.Get());
	if (!Menu->SettingsDevelopmentTabButton || !Menu->TitleGraphicsSettingsWidget) { Menu->RemoveFromRoot(); return false; }
	TestTrue(TEXT("Development click is bound"), Menu->SettingsDevelopmentTabButton->OnClicked.IsBound());
	TestNotNull(TEXT("Settings sidebar fade exists"), Menu->FindIntroWidget(TEXT("SettingsSidebarShade")));
	TestNotNull(TEXT("Graphics section heading exists"), Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(TEXT("GraphicsSectionTitleText")));
	for (const TCHAR* Name : { TEXT("ApplyGraphicsSettingsButton"), TEXT("CancelGraphicsSettingsButton") }) {
		UButton* Action=Cast<UButton>(Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(Name));
		TestTrue(FString::Printf(TEXT("Rounded and bound action %s"),Name),Action && Action->GetStyle().Normal.DrawAs==ESlateBrushDrawType::RoundedBox && Action->OnClicked.IsBound());
	}
	UWidget* BackTitle = Menu->FindIntroWidget(TEXT("SettingsTitleText"));
	TestTrue(TEXT("Settings title is inside back button hit area"), BackTitle && BackTitle->GetParent() && BackTitle->GetParent()->GetParent() == Menu->BackFromSettingsButton);
	TestNotNull(TEXT("Curved back arrow image exists"), Menu->FindIntroWidget(TEXT("SettingsBackArrowImage")));
	TestTrue(TEXT("Back header uses the shared borderless rounded control"), Menu->BackFromSettingsButton
		&& Menu->BackFromSettingsButton->GetStyle().Normal.DrawAs == ESlateBrushDrawType::RoundedBox
		&& Menu->BackFromSettingsButton->GetStyle().Normal.OutlineSettings.Width == 0.0f);
	if (Menu->BackFromSettingsButton) {
		TestEqual(TEXT("Back header hovered alpha"), Menu->BackFromSettingsButton->GetStyle().HoveredForeground.GetSpecifiedColor().A, 1.0f);
	}
	TestEqual(TEXT("Settings tab uses a fading image background"), Menu->SettingsDevelopmentTabButton->GetStyle().Normal.DrawAs, ESlateBrushDrawType::Image);
	for (const TCHAR* Name : { TEXT("VSyncToggleButton"), TEXT("MotionBlurToggleButton"), TEXT("DynamicResolutionToggleButton"), TEXT("HardwareRayTracingToggleButton") })
	{
		UButton* Toggle = Cast<UButton>(Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(Name));
		TestTrue(FString::Printf(TEXT("Checkbox remains bound %s"), Name), Toggle && Toggle->OnClicked.IsBound());
		TestNotNull(TEXT("Checkbox uses a painted indicator"), Cast<UTunaSweeperCheckIndicatorWidget>(
			Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(FName(*(FString(Name) + TEXT("_CheckIndicator"))))));
	}
	UTunaSweeperOptionRowWidget* Preset = Cast<UTunaSweeperOptionRowWidget>(Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(TEXT("PresetOptionRow")));
	TestTrue(TEXT("Compact preset selector is bound"), Preset && Preset->OnStepRequested.IsBound());
	Menu->ShowMainMenu();
	auto* Wind = Menu->TitleWindParticleOverlay.Get();
	if (TestNotNull(TEXT("Title wind overlay"), Wind))
	{
		TestNotNull(TEXT("Cursor leaf mask loads"), Wind->LeafTexture.Get());
		TestTrue(TEXT("Leaves do not intercept menu input"), Wind->GetVisibility() == ESlateVisibility::HitTestInvisible);
		Wind->UpdateLeaves(FVector2f(.45f, .6f), .1f);
		TestTrue(TEXT("Leaves start at the pointer"), !Wind->Leaves.IsEmpty() && Wind->Leaves[0].Origin.Equals(FVector2f(.45f, .6f)));
		for (int32 Step = 0; Step < 180; ++Step)
			Wind->UpdateLeaves(FVector2f(.55f, .5f), 1.f / 60.f);
		TestTrue(TEXT("Idle emission settles to 20 percent"), Wind->Leaves.Num() >= 2 && Wind->Leaves.Num() <= 5);
		TestEqual(TEXT("Normal motion"), Wind->EmissionRate(.6f), 1.f);
		TestEqual(TEXT("Fast motion caps at 150 percent"), Wind->EmissionRate(5.f), 1.5f);
		TestTrue(TEXT("Rate interpolates"), Wind->EmissionRate(.3f) > .2f && Wind->EmissionRate(.3f) < 1.f);
		const int32 Before = Wind->Leaves.Num();
		Wind->Burst(FVector2f(.3f, .4f));
		TestEqual(TEXT("Click emits one normal second immediately"), Wind->Leaves.Num(), Before + 6);
		for (const auto& Leaf : Wind->Leaves)
		{
			const float Speed = Leaf.BurstVelocity.Size();
			const bool bBurst = Leaf.Origin.Equals(FVector2f(.3f, .4f));
			TestTrue(TEXT("Only click leaves receive a launch impulse"),
				bBurst ? Speed >= .2199f && Speed <= .3601f : Speed == 0.f);
		}
		TestEqual(TEXT("Burst starts at cursor"), Wind->BurstTravelTime(0.f), 0.f);
		TestEqual(TEXT("Extra travel stops after half a second"), Wind->BurstTravelTime(.5f), Wind->BurstTravelTime(1.f));
		for (int32 Step = 0; Step < 180; ++Step)
			Wind->UpdateLeaves(FVector2f(.3f + .2f * FMath::Sin(Step * .2f), .5f), 1.f / 60.f);
		TestTrue(TEXT("Fast movement emits more leaves"), Wind->Leaves.Num() >= 16 && Wind->Leaves.Num() <= 32);
		bool bWide = false, bSteep = false, bClockwise = false, bCounterClockwise = false;
		for (const auto& Leaf : Wind->Leaves)
		{
			TestTrue(TEXT("Leaves drift up and right"), Leaf.Drift.X > 0 && Leaf.Drift.Y < 0);
			bWide |= Leaf.Drift.X > -2.f * Leaf.Drift.Y;
			bSteep |= -Leaf.Drift.Y > 2.f * Leaf.Drift.X;
			bClockwise |= Leaf.RollRate > 0;
			bCounterClockwise |= Leaf.RollRate < 0;
		}
		TestTrue(TEXT("Leaves fan out and tumble in both directions"), bWide && bSteep && bClockwise && bCounterClockwise);
		Wind->UpdateLeaves({}, 4.f, false);
		TestTrue(TEXT("Detached leaves expire"), Wind->Leaves.IsEmpty());
	}
	UWidget* Logo = Menu->FindIntroWidget(TEXT("LogoImage"));
	auto Preview = [Menu](bool bRepeat = false)
	{
		return Menu->NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::T, FModifierKeysState(), 0, bRepeat, 0, 0)).IsEventHandled();
	};
	TestTrue(TEXT("Title artwork initially visible"), Logo && Logo->IsVisible());
	TestTrue(TEXT("Title artwork hidden independently"), Preview() && Logo && !Logo->IsVisible() && Menu->MainMenuPanel->IsVisible());
	TestTrue(TEXT("Repeat leaves artwork hidden"), Preview(true) && Logo && !Logo->IsVisible());
	TestTrue(TEXT("Title artwork restored"), Preview() && Logo && Logo->IsVisible());
	Menu->ShowSettingsPanel();
	TestFalse(TEXT("Settings transition ignores title input"), Preview());
	Menu->TickMenuTransitions(0.15f);
	UWidget* First = Menu->FindIntroWidget(TEXT("GraphicsTabButtonBox"));
	UWidget* Last = Menu->FindIntroWidget(TEXT("DevelopmentTabButtonBox"));
	TestTrue(TEXT("Entry tabs fade with stagger"), First && Last && First->GetRenderOpacity() > Last->GetRenderOpacity());
	Menu->TickMenuTransitions(1.0f);
	TestEqual(TEXT("Entry completes"), Menu->SettingsTransitionTime, -1.0f);
	TestEqual(TEXT("Title hidden after settings entry"), Menu->MainMenuPanel->GetVisibility(), ESlateVisibility::Collapsed);
	TestFalse(TEXT("Settings ignores title input"), Preview());
	Menu->SettingsDevelopmentTabButton->OnClicked.Broadcast();
	Menu->TickMenuTransitions(0.19f);
	TestTrue(TEXT("Development selected after fade-out"), Menu->bShowingDevelopmentSettingsTab);
	Menu->TickMenuTransitions(0.20f);
	TestEqual(TEXT("Development content visible"), Menu->DevelopmentSettingsPanel->GetVisibility(), ESlateVisibility::Visible);
	Menu->RequestSettingsTab(1);
	Menu->TickMenuTransitions(0.4f);
	TestTrue(TEXT("Interface tab works"), Menu->bShowingInterfaceSettingsTab);
	Menu->RequestSettingsTab(0);
	Menu->TickMenuTransitions(0.4f);
	TestFalse(TEXT("Graphics tab restored"), Menu->bShowingInterfaceSettingsTab || Menu->bShowingDevelopmentSettingsTab);
	TestEqual(TEXT("Tab switching preserves the gradient background"), Menu->SettingsGraphicsTabButton->GetStyle().Normal.DrawAs, ESlateBrushDrawType::Image);
	TestEqual(TEXT("Selected tab keeps full background strength"), Menu->SettingsGraphicsTabButton->GetStyle().Hovered.TintColor.GetSpecifiedColor().A, 1.0f);
	TestEqual(TEXT("Inactive tab has no normal background"), Menu->SettingsInterfaceTabButton->GetStyle().Normal.TintColor.GetSpecifiedColor().A, 0.0f);
	TestEqual(TEXT("Inactive tab hover uses half background strength"), Menu->SettingsInterfaceTabButton->GetStyle().Hovered.TintColor.GetSpecifiedColor().A, 0.5f);

	// Render the actual composed UMG tree, including nested WBP controls, for visual inspection.
	// The editor-world fixture has no game instance; supply real string-table labels for the captures.
	UGameInstance* PreviewInstance = NewObject<UGameInstance>();
	UTunaSweeperTextSubsystem* PreviewStrings = NewObject<UTunaSweeperTextSubsystem>(PreviewInstance);
	auto* Notice = Menu->FindIntroWidget(TEXT("InternalTestNotice"));
	if (!TestNotNull(TEXT("Internal test notice"), Notice)) return false;
	TestEqual(TEXT("Notice allows its link to receive pointer input"), Notice->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
	auto* NoticeLink = Cast<UButton>(Menu->FindIntroWidget(TEXT("InternalNoticeLink")));
	TestTrue(TEXT("Notice opens the QA site"), NoticeLink && NoticeLink->OnClicked.IsBound());
	const FString NoticeFixture = FPaths::ProjectDir() / TEXT("../Tools/QAPages/notice.json");
	FString Content;
	TestTrue(TEXT("Pages notice fixture"), FFileHelper::LoadFileToString(Content, *NoticeFixture));
	TestTrue(TEXT("Apply Pages notice"), Menu->ApplyInternalNotice(Content));
	TestFalse(TEXT("Incomplete notice keeps previous display"), Menu->ApplyInternalNotice(TEXT("{}")));
	for (const auto& Pair : TMap<FName, FName>{
		{TEXT("NoticeHeading"), TEXT("ui.title.internal_notice.heading")},
		{TEXT("NoticeSchedule"), TEXT("ui.title.internal_notice.schedule")},
		{TEXT("NoticeTestPrompt"), TEXT("ui.title.internal_notice.test_prompt")},
		{TEXT("NoticeBetaBranch"), TEXT("ui.title.internal_notice.beta")},
		{TEXT("NoticeEnable"), TEXT("ui.title.internal_notice.enable")}})
	{
		FText Korean;
		TestTrue(Pair.Key.ToString(), PreviewStrings->TryGetTextByKey(Pair.Value, ETunaSweeperItemTextLanguage::Korean, Korean) && !Korean.IsEmpty());
		TestNotNull(Pair.Key.ToString(), Menu->FindIntroWidget(Pair.Key));
		if (Pair.Key == TEXT("NoticeHeading") || Pair.Key == TEXT("NoticeSchedule"))
			if (auto* Displayed = Cast<UTextBlock>(Menu->FindIntroWidget(Pair.Key)))
				TestFalse(Pair.Key.ToString(), Displayed->GetText().IsEmpty());
		Menu->SetNamedText(Pair.Key, Korean);
	}
	Menu->SetNamedText(TEXT("SettingsTitleText"), PreviewStrings->ResolveText(
		TEXT("ui.common.back"), ETunaSweeperItemTextLanguage::Korean, FText::GetEmpty()));
	FAssetCompilingManager::Get().FinishAllCompilation();
	FlushRenderingCommands();
	FWidgetRenderer Renderer(false);
	// Render in linear space and let PNG export apply display gamma exactly once.
	// The widget renderer's byte target otherwise advertises sRGB for linear pixels.
	auto SaveCapture = [](UTextureRenderTarget2D* RenderTarget, const TCHAR* Name)
	{
		FImage Pixels;
		if (RenderTarget && FImageUtils::GetRenderTargetImage(RenderTarget, Pixels))
		{
			Pixels.GammaSpace = EGammaSpace::Linear;
			FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name), Pixels);
		}
	};
	UTextureRenderTarget2D* Target = Renderer.DrawWidget(Slate, FVector2D(1920, 1080));
	FlushRenderingCommands();
	Renderer.DrawWidget(Target, Slate, FVector2D(1920, 1080), 0.0f);
	if (Target)
	{
		SaveCapture(Target, TEXT("TitleSettings.png"));
	}
	if (UScrollBox* Scroll = Cast<UScrollBox>(Menu->TitleGraphicsSettingsWidget->WidgetTree->FindWidget(TEXT("GraphicsSettingsScroll"))))
	{
		Scroll->SetScrollOffset(10000.0f);
		Renderer.DrawWidget(Target, Slate, FVector2D(1920, 1080), 0.0f);
		FlushRenderingCommands();
		SaveCapture(Target, TEXT("TitleSettingsEffects.png"));
	}
	if (!TestNotNull(TEXT("QA tab"), Menu->SettingsQATabButton.Get())) return false;
	auto* QABox = Menu->FindIntroWidget(TEXT("QATabButtonBox"));
	if (!TestNotNull(TEXT("QA tab container"), QABox)) return false;
	TestFalse(TEXT("QA is hidden by default"), QABox->IsVisible());
	Menu->SettingsQATabButton->OnClicked.Broadcast();
	Menu->TickMenuTransitions(1.f);
	TestFalse(TEXT("Hidden button cannot open QA"), Menu->bShowingQATab);
	Menu->NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::Q, FModifierKeysState(), 0, false, 0, 0));
	TestFalse(TEXT("Plain Q does not reveal QA"), QABox->IsVisible());
	const FModifierKeysState CtrlShift(true, false, true, false, false, false, false, false, false);
	Menu->NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::Q, CtrlShift, 0, false, 0, 0));
	Menu->TickMenuTransitions(1.f);
	TestTrue(TEXT("Shortcut reveals QA"), QABox->IsVisible());
	TestTrue(TEXT("Title QA tab opens"), Menu->bShowingQATab && Menu->QASettingsPanel && Menu->QASettingsPanel->IsVisible());
	TestTrue(TEXT("QA includes shared controls"), Menu->DevelopmentSettingsPanel && Menu->DevelopmentSettingsPanel->IsVisible());
	if (!TestNotNull(TEXT("Shared save status"), Menu->SaveDataManagementStatusText.Get())) return false;
	Menu->SaveDataManagementStatusText->SetText(FText::Format(PreviewStrings->ResolveText(
		TEXT("ui.settings.development.no_save_data"), ETunaSweeperItemTextLanguage::Korean, FText::GetEmpty()), FText::AsNumber(1)));
	for (const auto& Pair : TMap<FName, FName>{
		{TEXT("AlwaysSlowPresentationToggleButtonText"), TEXT("ui.settings.development.always_slow_presentation")},
		{TEXT("SaveDataManagementTitleText"), TEXT("ui.settings.development.save_data_title")},
		{TEXT("DeleteCurrentSaveDataButtonText"), TEXT("ui.settings.development.delete_current_save")},
		{TEXT("SettingsQATabButtonText"), TEXT("ui.settings.qa")},
		{TEXT("DisableQAMenuButtonText"), TEXT("ui.settings.qa.disable")},
		{TEXT("CoordinateToggleButtonText"), TEXT("ui.settings.coordinates")},
		{TEXT("ExcludeHeightToggleButtonText"), TEXT("ui.settings.exclude_height")},
		{TEXT("EnemyCombatDebugLabelText"), TEXT("ui.settings.qa.enemy_combat_debug_help")},
		{TEXT("EnemyCombatDebugToggleButtonText"), TEXT("ui.settings.development.enemy_combat_debug")}})
	{
		const FText Label = PreviewStrings->ResolveText(Pair.Value, ETunaSweeperItemTextLanguage::Korean, FText::GetEmpty());
		TestFalse(Pair.Key.ToString(), Label.IsEmpty());
		Menu->SetNamedText(Pair.Key, Label);
	}
	if (!TestNotNull(TEXT("QA debug language"), Menu->DebugDisplayLanguageOptionRow.Get())) return false;
	Menu->DebugDisplayLanguageOptionRow->Configure(PreviewStrings->ResolveText(
		TEXT("ui.settings.development.debug_display_language"), ETunaSweeperItemTextLanguage::Korean, FText::GetEmpty()));
	Menu->DebugDisplayLanguageOptionRow->SetValue(PreviewStrings->ResolveText(
		TEXT("ui.language.korean"), ETunaSweeperItemTextLanguage::Korean, FText::GetEmpty()));
	if (Target)
	{
		Renderer.DrawWidget(Target, Slate, FVector2D(1920, 1080), 0.0f);
		FlushRenderingCommands();
		SaveCapture(Target, TEXT("TitleSettingsQA.png"));
	}
	Menu->BackFromSettingsButton->OnClicked.Broadcast();
	TestTrue(TEXT("Back starts reverse fade"), Menu->bSettingsExiting);
	Menu->TickMenuTransitions(1.0f);
	TestEqual(TEXT("Settings closes after exit fade"), Menu->SettingsPanel->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("Main menu visible after exit"), Menu->MainMenuPanel->GetVisibility(), ESlateVisibility::Visible);
	Menu->InvalidateLayoutAndVolatility();
	FSlateApplication::Get().InvalidateAllWidgets(true);
	Slate->Invalidate(EInvalidateWidgetReason::Layout | EInvalidateWidgetReason::Paint);
	Menu->ForceLayoutPrepass();
	Renderer.DrawWidget(Target, Slate, FVector2D(1920, 1080), 0.0f);
	FlushRenderingCommands();
	if (Target)
	{
		SaveCapture(Target, TEXT("TitleMain.png"));
		Menu->AnimateTitleSelection(Menu->SettingsButton, 1.f);
		const float FullY = Menu->TitleCursorY;
		TestTrue(TEXT("Cursor moves to the settings row"), FullY > 200.f);
		Menu->SlotSelectButtonBox->SetVisibility(ESlateVisibility::Collapsed);
		Menu->CurrentSaveSlotBox->SetVisibility(ESlateVisibility::Collapsed);
		Menu->ForceLayoutPrepass();
		Renderer.DrawWidget(Target, Slate, FVector2D(1920, 1080), 0.f);
		FlushRenderingCommands();
		Menu->AnimateTitleSelection(Menu->SettingsButton, 1.f);
		TestTrue(TEXT("Cursor follows settings when demo hides the slot row"),
			FMath::IsNearlyEqual(FullY - Menu->TitleCursorY, 90.f, 1.f));
		Menu->RefreshMainMenu();
	}
	Menu->ShowSettingsPanel();
	Menu->TickMenuTransitions(1.0f);
	TestTrue(TEXT("Re-entry restores content input"), Menu->FindIntroWidget(TEXT("SettingsPageStack"))->GetIsEnabled());
	Menu->NativeDestruct();
	Menu->RemoveFromRoot();
	return true;
}
#endif
