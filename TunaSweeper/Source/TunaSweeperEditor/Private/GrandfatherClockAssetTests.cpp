#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Engine/StaticMesh.h"
#include "Interaction/GrandfatherClock.h"
#include "Misc/AutomationTest.h"
#include "UI/Astra/FloorClockGPT63Astra.h"
#include "WidgetBlueprint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGrandfatherClockAssets, "TunaSweeper.Daylight.ClockAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGrandfatherClockAssets::RunTest(const FString& Parameters)
{
	auto* Class = LoadClass<AGrandfatherClock>(nullptr, TEXT("/Game/Interaction/BP_GrandfatherClock.BP_GrandfatherClock_C"));
	if (!TestNotNull(TEXT("Clock actor BP"), Class)) return false;
	const auto* Clock = Class->GetDefaultObject<AGrandfatherClock>();
	TestNotNull(TEXT("Floor cabinet"), Clock->CabinetMesh.Get());
	TestNotNull(TEXT("Hour hand"), Clock->HourMesh.Get());
	TestNotNull(TEXT("Minute hand"), Clock->MinuteMesh.Get());
	TestNotNull(TEXT("Pendulum"), Clock->PendulumMesh.Get());
	auto* Panel = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/Clock/WBP_FloorClock_GPT63Astra.WBP_FloorClock_GPT63Astra"));
	if (!TestNotNull(TEXT("Widget Blueprint asset"), Panel) ||
		!TestNotNull(TEXT("Designer tree"), Panel->WidgetTree.Get()) ||
		!TestNotNull(TEXT("Root"), Panel->WidgetTree->RootWidget.Get())) return false;
	TestTrue(TEXT("Clock references the saved WBP"), Clock->PanelClass.Get() == Panel->GeneratedClass);
	for (TFieldIterator<FObjectPropertyBase> It(UFloorClockGPT63Astra::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		if (!It->HasMetaData(TEXT("BindWidget"))) continue;
		UWidget* Widget = Panel->WidgetTree->FindWidget(It->GetFName());
		TestTrue(It->GetName(), Widget && Widget->IsA(It->PropertyClass));
		if (auto* Label = Cast<UTextBlock>(Widget))
			TestNotNull(TEXT("Persisted localized font"), Label->GetFont().FontObject.Get());
	}
	return true;
}
#endif
