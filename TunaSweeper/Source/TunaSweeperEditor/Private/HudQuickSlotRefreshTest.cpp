#if WITH_DEV_AUTOMATION_TESTS
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "UI/TunaSweeperHudQuickSlotBarWidget.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudQuickSlotRefreshTest,
	"TunaSweeper.UI.Hud.QuickSlotRefresh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHudQuickSlotRefreshTest::RunTest(const FString& Parameters)
{
	UClass* Class = LoadClass<UTunaSweeperHudQuickSlotBarWidget>(
		nullptr, TEXT("/Game/UI/WBP_HudQuickSlotBar.WBP_HudQuickSlotBar_C"));
	if (!TestNotNull(TEXT("Quick slot blueprint"), Class)) return false;
	TStrongObjectPtr<UTunaSweeperHudQuickSlotBarWidget> Bar(
		CreateWidget<UTunaSweeperHudQuickSlotBarWidget>(GEditor->GetEditorWorldContext().World(), Class));
	if (!TestNotNull(TEXT("Bar instance"), Bar.Get())) return false;

	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const TSharedRef<SWidget> Slate = Bar->TakeWidget();
		auto* Selection = Bar->GetWidgetFromName(TEXT("QuickSlot1SelectionFrame"));
		auto* Ammo = Cast<UTextBlock>(Bar->GetWidgetFromName(TEXT("QuickSlot1AmmoText")));
		auto* Key = Bar->GetWidgetFromName(TEXT("QuickSlot1AmmoKeyBackground"));
		if (!TestNotNull(TEXT("Selection frame"), Selection) ||
			!TestNotNull(TEXT("Ammo text"), Ammo) || !TestNotNull(TEXT("Ammo key"), Key)) return false;

		Bar->SetWeaponKeyLabels(FText::GetEmpty(), FText::GetEmpty(), FText::AsNumber(1));
		Bar->SetSelectedQuickSlot(1);
		TestEqual(TEXT("Weapon selected"), Selection->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("Assigned key visible"), Key->GetVisibility(), ESlateVisibility::HitTestInvisible);
		Bar->SetWeaponAmmoText(1, 8, 12, true);
		Bar->SetWeaponAmmoText(1, 7, 12, true);
		TestEqual(TEXT("Ammo refreshes after firing"), Ammo->GetText().ToString(), FString(TEXT("7 / 12")));
		Bar->SetSelectedMeleeQuickSlot();
		TestEqual(TEXT("Weapon deselected"), Selection->GetVisibility(), ESlateVisibility::Hidden);
		TestEqual(TEXT("Ammo key hidden"), Key->GetVisibility(), ESlateVisibility::Collapsed);
		Bar->SetWeaponAmmoText(1, 0, 0, false);
		TestTrue(TEXT("Empty slot clears ammo"), Ammo->GetText().IsEmpty());
		Bar->ReleaseSlateResources(true);
	}
	return true;
}
#endif
