#if WITH_DEV_AUTOMATION_TESTS

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Environment/DaylightCycle.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputKeyEventArgs.h"
#include "Interaction/GrandfatherClock.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Player/TunaSweeperPlayerController.h"
#include "UI/Astra/FloorClockGPT63Astra.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SOverlay.h"
#include "WeatherRig.h"

namespace TunaClockTests
{
	struct FContextAccess : UGameInstance
	{
		static void Attach(UGameInstance* Game, FWorldContext* Context)
		{
			auto Member = &FContextAccess::WorldContext;
			Game->*Member = Context;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFloorClockInteractionTest,
	"TunaSweeper.Daylight.ClockInteraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFloorClockInteractionTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ClockBunkerMap"),
		CreatePackage(TEXT("/Temp/ClockBunkerMap")));
	if (!TestNotNull(TEXT("Transient bunker world exists"), World)) return false;
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	TStrongObjectPtr<UTunaSweeperGameInstance> Game(NewObject<UTunaSweeperGameInstance>(GEngine));
	TunaClockTests::FContextAccess::Attach(Game.Get(), &Context);
	Context.OwningGameInstance = Game.Get();
	World->SetGameInstance(Game.Get());
	// Exercise real UI and gameplay code without loading or overwriting player saves.
	Game->bInventoryStateInitialized = true;
	Game->bSuppressSaveWritesForTests = true;
	Game->UGameInstance::Init();
	Context.GameViewport = NewObject<UGameViewportClient>(GEngine);
	// The viewport keeps only a weak reference; retain the Slate host through cleanup.
	TSharedRef<SOverlay> ViewportOverlay = SNew(SOverlay);
	Context.GameViewport->SetViewportOverlayWidget(nullptr, ViewportOverlay);
	ON_SCOPE_EXIT
	{
		Game->UGameInstance::Shutdown();
		World->SetGameInstance(nullptr);
		Context.OwningGameInstance = nullptr;
		Context.GameViewport = nullptr;
		TunaClockTests::FContextAccess::Attach(Game.Get(), nullptr);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Controller = World->SpawnActor<ATunaSweeperPlayerController>(Spawn);
	UClass* PlayerClass = LoadClass<ATunaSweeperTopDownCharacter>(nullptr,
		TEXT("/Game/Characters/Player/BP_TunaSweeperPlayerCharacter.BP_TunaSweeperPlayerCharacter_C"));
	if (!TestNotNull(TEXT("Actual player Blueprint loads"), PlayerClass)) return false;
	auto* Pawn = World->SpawnActor<ATunaSweeperTopDownCharacter>(PlayerClass, FVector(100, 0, 0), FRotator::ZeroRotator, Spawn);
	auto* ClockClass = LoadClass<AGrandfatherClock>(nullptr, TEXT("/Game/Interaction/BP_GrandfatherClock.BP_GrandfatherClock_C"));
	if (!TestNotNull(TEXT("Clock BP"), ClockClass)) return false;
	auto* Clock = World->SpawnActor<AGrandfatherClock>(ClockClass, Spawn);
	if (!TestNotNull(TEXT("Controller exists"), Controller) ||
		!TestNotNull(TEXT("Pawn exists"), Pawn) || !TestNotNull(TEXT("Clock exists"), Clock)) return false;
	auto* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	LocalPlayer->ViewportClient = Context.GameViewport;
	Game->AddLocalPlayer(LocalPlayer, FPlatformUserId::CreateFromInternalId(0));
	Controller->SetPlayer(LocalPlayer);
	Controller->Possess(Pawn);
	Pawn->DispatchBeginPlay();

	Pawn->SetActorLocation(FVector(-110, 0, 0));
	Game->DayMinutes = 23 * 60 + 45;
	TestFalse(TEXT("Missing source rejected"), Controller->OpenFloorClock(nullptr));
	// After the press opens the modal, the release goes to Slate alone.
	Controller->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::F, IE_Pressed, FPlatformTime::Cycles64()));
	Controller->ProcessPlayerInput(1.f / 60, false);
	TestTrue(TEXT("Interaction press reaches gameplay"), Controller->IsInputKeyDown(EKeys::F));
	if (!TestTrue(TEXT("BP interaction opens the panel"), Clock->RequestInteraction(Pawn))) return false;
	auto* Panel = Controller->ClockPanel.Get();
	if (!TestNotNull(TEXT("WBP instance"), Panel) || !TestNotNull(TEXT("Designer slider"), Panel->TimeSlider.Get())) return false;
	TestTrue(TEXT("Clock owns movement input"), Controller->IsMoveInputIgnored());
	TestTrue(TEXT("Time formatted by localized key"), !Panel->NowTime->GetText().IsEmpty());
	Panel->TimeSlider->OnValueChanged.Broadcast(1.f);
	TestFalse(TEXT("Same minute unavailable"), Panel->Confirm->GetIsEnabled());
	Panel->Later->OnClicked.Broadcast();
	TestEqual(TEXT("Quarter hour wraps to midnight"), Panel->Target, 0);
	TestTrue(TEXT("Next day visible"), Panel->Tomorrow->IsVisible());
	Panel->Earlier->OnClicked.Broadcast();
	TestEqual(TEXT("Backward selection wraps"), Panel->Target, 1425);
	Panel->Sunset->OnClicked.Broadcast();
	TestEqual(TEXT("Sunset shortcut"), Panel->Target, 1080);
	TestEqual(TEXT("Preview did not change the clock"), Game->GetDayMinutes(), 1425.);
	Panel->Confirm->OnClicked.Broadcast();
	TestEqual(TEXT("Failed save rolled the time back"), Game->GetDayMinutes(), 1425.);
	TestTrue(TEXT("Failed save leaves retry available"), Panel->IsInViewport());
	Panel->Cancel->OnClicked.Broadcast();
	Controller->ProcessPlayerInput(1.f / 60, false);
	TestFalse(TEXT("Interaction key is released without gameplay key-up"), Controller->IsInputKeyDown(EKeys::F));
	TestFalse(TEXT("Cancelled panel removed"), Panel->IsInViewport());
	TestFalse(TEXT("Cancel closes"), Controller->IsPauseMenuOpen());
	TestFalse(TEXT("Input lock released"), Controller->IsMoveInputIgnored());
	if (!TestTrue(TEXT("Can reopen for Escape"), Clock->RequestInteraction(Pawn))) return false;
	const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
	TestTrue(TEXT("First Escape press handled"), Controller->ClockPanel->NativeOnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
	Controller->ProcessPlayerInput(1.f / 60, false);
	TestFalse(TEXT("Single Escape closes the panel"), Controller->IsFloorClockOpen());
	TestEqual(TEXT("Cancellation preserves time"), Game->GetDayMinutes(), 1425.);
	TestTrue(TEXT("Can reopen"), Clock->RequestInteraction(Pawn));
	Pawn->SetActorLocation(FVector(-420, 0, 0));
	TestFalse(TEXT("Cannot apply outside range"), Controller->ConfirmFloorClock(720));
	TestFalse(TEXT("Distance closes clock"), Controller->IsPauseMenuOpen());
	TestFalse(TEXT("Outside range cannot interact"), Clock->RequestInteraction(Pawn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDaylightSampleTest, "TunaSweeper.Daylight.LightingAndTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDaylightSampleTest::RunTest(const FString& Parameters)
{
	auto* Class = LoadClass<ADaylightCycle>(nullptr, TEXT("/Game/Core/BP_DaylightCycle.BP_DaylightCycle_C"));
	if (!TestNotNull(TEXT("Lighting BP"), Class)) return false;
	const auto* Cycle = Class->GetDefaultObject<ADaylightCycle>();
	const auto& Keys = Cycle->Keyframes;
	const auto Noon = ADaylightCycle::Sample(Keys, 12);
	const auto Sunset = ADaylightCycle::Sample(Keys, 18);
	const auto Night = ADaylightCycle::Sample(Keys, 22);
	TestEqual(TEXT("Midday keeps authored light"), Noon.Direct, 1.f);
	TestTrue(TEXT("Midday has neutral grade"), Noon.MidtoneGain.Equals(FLinearColor::White));
	TestTrue(TEXT("Evening warms both sun and highlights"), Sunset.SunTint.R > Sunset.SunTint.B && Sunset.HighlightGain.R > Sunset.HighlightGain.B);
	TestTrue(TEXT("Cool night preserves lighting"), Night.Direct > 0 && Night.Direct < Noon.Direct && Night.ShadowGain.B > Night.ShadowGain.R);
	TestTrue(TEXT("Midnight is continuous"), ADaylightCycle::Sample(Keys, 23.999f).SkyTint.Equals(ADaylightCycle::Sample(Keys, 0).SkyTint, .001f));
	TestEqual(TEXT("Paused time"), ADaylightCycle::Advance(713, 0, 300), 713.);
	TestEqual(TEXT("Five minutes cross midnight"), ADaylightCycle::Advance(1400, 300, 300), 20.);
	TestEqual(TEXT("Only forward wait"), UFloorClockGPT63Astra::WaitMinutes(1425, 15), 30);
	TestFalse(TEXT("Indoor lighting preserved"), ADaylightCycle::IsOutdoorLevel(TEXT("BunkerMap")));
	TestFalse(TEXT("Cave lighting preserved"), ADaylightCycle::IsOutdoorLevel(TEXT("RaidAntCave")));
	for (FName Level : TArray<FName>{TEXT("RaidForest"), TEXT("RaidForest_Wildwood"), TEXT("RaidVillage"), TEXT("RaidVillage_Prairie"), TEXT("RaidPlains"), TEXT("DemoRaidMap"), TEXT("DemoBoxRaidMap")})
		TestTrue(Level.ToString(), ADaylightCycle::IsOutdoorLevel(Level));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDaylightFixtureTest, "TunaSweeper.Daylight.AutomaticFixtures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDaylightFixtureTest::RunTest(const FString& Parameters)
{
	FWeatherSample Sky;
	auto Street = [&Sky](float Hour) { return ADaylightCycle::LampPower(Hour, Sky, false); };
	TestEqual(TEXT("Clear noon lights off"), Street(12), 0.f);
	TestEqual(TEXT("Midnight lights on"), Street(0), 1.f);
	TestEqual(TEXT("Dusk midpoint"), Street(18.25f), .5f);
	TestTrue(TEXT("Dawn fades down"), Street(5.75f) > Street(6.25f) && Street(7) == 0);
	TestTrue(TEXT("Rooms light before streets"), ADaylightCycle::LampPower(17.5f, Sky, true) > Street(17.5f));
	Sky.Cloud = 1;
	TestTrue(TEXT("Cloud brings dusk forward"), Street(17.5f) > 0);
	TestTrue(TEXT("Cloud delays switch-off"), Street(7) > 0);
	Sky.Rain = .3f;
	TestTrue(TEXT("Rain blends gradually"), Street(12) > 0 && Street(12) < 1);
	Sky.Rain = 1;
	TestEqual(TEXT("Downpour at noon"), Street(12), 1.f);
	Sky.Rain = 0;
	Sky.Snow = 1;
	TestEqual(TEXT("Heavy snow at noon"), Street(12), 1.f);
	Sky = {};
	TestEqual(TEXT("Clearing restores daylight"), Street(12), 0.f);
	return true;
}
#endif
