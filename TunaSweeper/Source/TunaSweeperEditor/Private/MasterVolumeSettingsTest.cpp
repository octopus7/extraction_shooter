#if WITH_DEV_AUTOMATION_TESTS
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Player/TunaSweeperPlayerController.h"
#include "HAL/FileManager.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Settings/TunaSweeperGameUserSettings.h"
#include "UI/TunaSweeperIntroMenuWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterVolumeSettingsTest,
	"TunaSweeper.UI.Settings.MasterVolume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMasterVolumeSettingsTest::RunTest(const FString& Parameters)
{
	auto* Settings = UTunaSweeperGameUserSettings::Get();
	if (!TestNotNull(TEXT("Project settings"), Settings)) return false;
	const int32 Original = Settings->GetMasterVolumePercent();
	const bool bOriginalPrevention = Settings->IsMotionSicknessPreventionEnabled();
	const FString TestIni = FConfigCacheIni::NormalizeConfigIniPath(
		FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("MasterVolume"), TEXT(".ini")));
	GConfig->Add(TestIni, FConfigFile());
	TGuardValue<FString> Guard(GGameUserSettingsIni, TestIni);
	ON_SCOPE_EXIT
	{
		Settings->SetMasterVolumePercent(Original);
		Settings->SetMotionSicknessPreventionEnabled(bOriginalPrevention);
		GConfig->UnloadFile(TestIni);
		IFileManager::Get().Delete(*TestIni);
	};
	Settings->SetMasterVolumePercent(150);
	Settings->SetMotionSicknessPreventionEnabled(false);
	TestEqual(TEXT("Maximum is 100 percent"), Settings->GetMasterVolumePercent(), 100);
	UClass* MenuClass = LoadClass<UTunaSweeperIntroMenuWidget>(nullptr, TEXT("/Game/UI/WBP_IntroMenu.WBP_IntroMenu_C"));
	if (!TestNotNull(TEXT("Title menu class"), MenuClass)) return false;
	auto* Menu = CreateWidget<UTunaSweeperIntroMenuWidget>(GEditor->GetEditorWorldContext().World(), MenuClass);
	if (!TestNotNull(TEXT("Title menu"), Menu)) return false;
	const TSharedRef<SWidget> Slate = Menu->TakeWidget();
	Menu->ShowInterfaceSettingsTab();
	auto* Toggle = Menu->MotionSicknessPreventionButton.Get();
	if (!TestNotNull(TEXT("Motion sickness prevention toggle"), Toggle)) return false;
	Toggle->OnClicked.Broadcast();
	TestTrue(TEXT("Toggle enables motion sickness prevention immediately"), Settings->IsMotionSicknessPreventionEnabled());
	FConfigFile Immediate;
	Immediate.Read(TestIni);
	bool bPersistedPrevention = false;
	Immediate.GetBool(*Settings->GetClass()->GetPathName(), TEXT("bMotionSicknessPreventionEnabled"), bPersistedPrevention);
	TestTrue(TEXT("Motion sickness preference persisted without confirm"), bPersistedPrevention);
	USlider* Slider = Menu->MasterVolumeSlider.Get();
	if (!TestNotNull(TEXT("Authored master volume slider"), Slider)) return false;
	if (!TestNotNull(TEXT("Settings panel"), Menu->SettingsPanel.Get()) ||
		!TestNotNull(TEXT("Interface confirm"), Menu->ConfirmInterfaceSettingsButton.Get())) return false;
	Menu->SettingsPanel->SetVisibility(ESlateVisibility::Visible);
	Menu->SettingsPanel->ForceLayoutPrepass();
	const auto Root = Menu->SettingsPanel->TakeWidget();
	const auto Motion = Toggle->TakeWidget();
	const auto Volume = Slider->TakeWidget();
	const auto Confirm = Menu->ConfirmInterfaceSettingsButton->TakeWidget();
	const auto Screen = FGeometry::MakeRoot(FVector2D(1920, 1080), FSlateLayoutTransform());
	TMap<TSharedRef<SWidget>, FSlateRect> Bounds;
	auto Measure = [&](auto&& Self, TSharedRef<SWidget> Node, const FGeometry& Geo) -> void
	{
		if (Node == Motion || Node == Volume || Node == Confirm)
		{
			Bounds.Add(Node, Geo.GetLayoutBoundingRect());
			return;
		}
		FArrangedChildren Children(EVisibility::Visible);
		Node->ArrangeChildren(Geo, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
			Self(Self, Children[Index].Widget, Children[Index].Geometry);
	};
	Measure(Measure, Root, Screen);
	if (!TestEqual(TEXT("Both settings and confirm are laid out"), Bounds.Num(), 3)) return false;
	const auto MotionRect = Bounds.FindChecked(Motion);
	const auto VolumeRect = Bounds.FindChecked(Volume);
	const auto ConfirmRect = Bounds.FindChecked(Confirm);
	TestTrue(TEXT("Motion sickness toggle fits above volume"), MotionRect.Top >= 0 && MotionRect.Bottom <= VolumeRect.Top);
	TestTrue(TEXT("Volume slider fits above confirm"), VolumeRect.GetSize().X > 0 && VolumeRect.Bottom <= ConfirmRect.Top);
	TestTrue(TEXT("Confirm fits on the screen"), ConfirmRect.Bottom <= 1080);
	TestTrue(TEXT("Slider is bound"), Slider->OnValueChanged.IsBound());
	TestNotNull(TEXT("Label"), Menu->FindIntroWidget(TEXT("MasterVolumeLabel")));
	auto* Value = Cast<UTextBlock>(Menu->FindIntroWidget(TEXT("MasterVolumeValue")));
	if (!TestNotNull(TEXT("Value"), Value)) return false;
	Slider->OnValueChanged.Broadcast(.37f);
	TestTrue(TEXT("Preview displays percentage"), Value->GetText().EqualTo(FText::AsPercent(.37)));
	TestEqual(TEXT("Preview keeps confirmed preference"), Settings->GetMasterVolumePercent(), 100);
	Menu->ShowGraphicsSettingsTab();
	TestEqual(TEXT("Leaving the tab discards preview"), Slider->GetValue(), 1.f);
	Menu->ShowInterfaceSettingsTab();
	Slider->OnValueChanged.Broadcast(.37f);
	Menu->HandleConfirmInterfaceSettingsClicked();
	TestEqual(TEXT("Confirm stores preference"), Settings->GetMasterVolumePercent(), 37);
	FConfigFile Saved;
	Saved.Read(TestIni);
	int32 Persisted = INDEX_NONE;
	Saved.GetInt(*Settings->GetClass()->GetPathName(), TEXT("MasterVolumePercent"), Persisted);
	TestEqual(TEXT("Volume saved to game user settings"), Persisted, 37);
	Menu->PrepareForPauseSettings();
	Menu->ShowInterfaceSettingsTab();
	Toggle->OnClicked.Broadcast();
	TestFalse(TEXT("Pause settings can turn motion sickness prevention off"), Settings->IsMotionSicknessPreventionEnabled());
	Slider->OnValueChanged.Broadcast(0.f);
	Menu->HandleCancelInterfaceSettingsClicked();
	TestEqual(TEXT("Cancel restores previous volume"), Settings->GetMasterVolumePercent(), 37);
	TestTrue(TEXT("Cancel restores slider"), FMath::IsNearlyEqual(Slider->GetValue(), .37f));
	if (!TestNotNull(TEXT("QA tab"), Menu->SettingsQATabButton.Get()) ||
		!TestNotNull(TEXT("QA panel"), Menu->QASettingsPanel.Get()) ||
		!TestNotNull(TEXT("Coordinates"), Menu->CoordinateToggleButton.Get()) ||
		!TestNotNull(TEXT("Exclude height"), Menu->ExcludeHeightToggleButton.Get())) return false;
	Menu->TickMenuTransitions(1.f);
	Menu->ShowSettingsPanel();
	Menu->TickMenuTransitions(1.f);
	ATunaSweeperPlayerController::ToggleCoordinateOverlay();
	TestFalse(TEXT("Locked shortcut ignored"), ATunaSweeperPlayerController::IsCoordinateOverlayEnabled());
	const FModifierKeysState CtrlShift(true, false, true, false, false, false, false, false, false);
	Menu->NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::Q, CtrlShift, 0, false, 0, 0));
	Menu->TickMenuTransitions(1.f);
	TestTrue(TEXT("Pause opens QA"), Menu->bShowingQATab && Menu->QASettingsPanel->IsVisible());
	TestTrue(TEXT("QA shows shared test controls"), Menu->DevelopmentSettingsPanel->IsVisible());
	if (!TestNotNull(TEXT("Slow presentation"), Menu->AlwaysSlowPresentationToggleButton.Get()) ||
		!TestNotNull(TEXT("Current slot"), Menu->SaveDataManagementStatusText.Get()) ||
		!TestNotNull(TEXT("Delete current slot"), Menu->DeleteCurrentSaveDataButton.Get())) return false;
	TestFalse(TEXT("No save data cannot be deleted"), Menu->DeleteCurrentSaveDataButton->GetIsEnabled());
	const bool bSlow = ATunaSweeperPlayerController::GetDeveloperAlwaysSlowPresentationPreference();
	Menu->AlwaysSlowPresentationToggleButton->OnClicked.Broadcast();
	TestTrue(TEXT("QA edits the shared slow motion preference"), bSlow != ATunaSweeperPlayerController::GetDeveloperAlwaysSlowPresentationPreference());
	Menu->AlwaysSlowPresentationToggleButton->OnClicked.Broadcast();
	TestFalse(TEXT("Height control starts disabled"), Menu->ExcludeHeightToggleButton->GetIsEnabled());
	Menu->CoordinateToggleButton->OnClicked.Broadcast();
	TestTrue(TEXT("Enabling coordinates activates suboption"), Menu->ExcludeHeightToggleButton->GetIsEnabled());
	Menu->ExcludeHeightToggleButton->OnClicked.Broadcast();
	TestTrue(TEXT("XY only"), ATunaSweeperPlayerController::IsCoordinateHeightExcluded());
	ATunaSweeperPlayerController::ToggleCoordinateOverlay();
	TestFalse(TEXT("Shortcut shares menu preference"), ATunaSweeperPlayerController::IsCoordinateOverlayEnabled());
	Menu->ShowGraphicsSettingsTab();
	TestFalse(TEXT("Graphics hides QA"), Menu->QASettingsPanel->IsVisible());
	Menu->ShowQATab();
	TestFalse(TEXT("Menu reflects shortcut"), Menu->ExcludeHeightToggleButton->GetIsEnabled());
	Menu->CoordinateToggleButton->OnClicked.Broadcast();
	TestTrue(TEXT("Height preference retained"), ATunaSweeperPlayerController::IsCoordinateHeightExcluded());
	Menu->ShowSettingsPanel();
	Menu->TickMenuTransitions(1.f);
	auto* QABox = Menu->FindIntroWidget(TEXT("QATabButtonBox"));
	if (!TestNotNull(TEXT("QA tab container"), QABox) || !TestNotNull(TEXT("Disable QA"), Menu->DisableQAMenuButton.Get())) return false;
	TestTrue(TEXT("Reopening settings keeps QA visible"), QABox->IsVisible());
	FConfigFile QAFile;
	QAFile.Read(TestIni);
	bool bSavedQA = false;
	QAFile.GetBool(TEXT("TunaSweeper.QA"), TEXT("MenuEnabled"), bSavedQA);
	TestTrue(TEXT("QA activation persisted"), bSavedQA);
	Menu->SettingsQATabButton->OnClicked.Broadcast();
	Menu->TickMenuTransitions(1.f);
	Menu->EnemyCombatDebugToggleButton->OnClicked.Broadcast();
	TestTrue(TEXT("Combat debug enabled"), ATunaSweeperPlayerController::GetEnemyCombatDebugPreference());
	Menu->DisableQAMenuButton->OnClicked.Broadcast();
	TestFalse(TEXT("QA hidden after deactivation"), QABox->IsVisible() || Menu->bShowingQATab);
	TestFalse(TEXT("QA disabled"), ATunaSweeperPlayerController::IsQAMenuEnabled());
	TestFalse(TEXT("Combat debug disabled"), ATunaSweeperPlayerController::GetEnemyCombatDebugPreference());
	TestFalse(TEXT("Coordinates disabled"), ATunaSweeperPlayerController::IsCoordinateOverlayEnabled());
	ATunaSweeperPlayerController::ToggleCoordinateOverlay();
	ATunaSweeperPlayerController::SetQAMenuEnabled(true);
	TestFalse(TEXT("Locked shortcut cannot arm coordinates"), ATunaSweeperPlayerController::IsCoordinateOverlayEnabled());
	TestFalse(TEXT("Combat debug stays off after reactivation"), ATunaSweeperPlayerController::GetEnemyCombatDebugPreference());
	Settings->SetMasterVolumePercent(-1);
	TestEqual(TEXT("Minimum is mute"), Settings->GetMasterVolumePercent(), 0);
	return true;
}
#endif
