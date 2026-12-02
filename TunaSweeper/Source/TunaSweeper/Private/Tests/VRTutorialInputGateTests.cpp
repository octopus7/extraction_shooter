#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Tutorial/VRTutorialDirector.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRTutorialInputGateTest, "TunaSweeper.Training.InputGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVRTutorialInputGateTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Transient world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* PC = World->SpawnActor<ATunaSweeperPlayerController>();
	if (!TestNotNull(TEXT("Local controller"), PC)) return false;
	PC->VRTrainingDirector = World->SpawnActor<AVRTutorialDirector>();
	if (!TestTrue(TEXT("Tutorial director"), PC->VRTrainingDirector.IsValid())) return false;

	auto& Prompt = PC->VRTrainingPrompt;
	Prompt.Kind = EVRTutorialInputKind::Aim;
	Prompt.Keys = { EKeys::J };
	Prompt.bRequired = false;
	TestTrue(TEXT("An unchosen encounter permits walking past"), PC->IsVRTrainingKeyAllowed(EKeys::W));
	Prompt.bRequired = true;
	TestFalse(TEXT("Wrong press during opted-in practice is blocked"), PC->IsVRTrainingKeyAllowed(EKeys::W));
	TestTrue(TEXT("Rebound practice key works"), PC->IsVRTrainingKeyAllowed(EKeys::J));
	TestFalse(TEXT("The default aim button does not bypass the rebind"), PC->IsVRTrainingKeyAllowed(EKeys::RightMouseButton));
	TestTrue(TEXT("Escape stays available"), PC->IsVRTrainingKeyAllowed(EKeys::Escape));
	TestTrue(TEXT("Cursor motion stays available"), PC->IsVRTrainingKeyAllowed(EKeys::MouseX));
	PC->VRTrainingKeysAwaitingRelease.Add(EKeys::W);
	TestFalse(TEXT("A held direction still receives its release"), PC->FilterVRTrainingKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Released, 0.f)));
	TestFalse(TEXT("Release clears suppression"), PC->VRTrainingKeysAwaitingRelease.Contains(EKeys::W));

	Prompt.Kind = EVRTutorialInputKind::HipFire;
	TestFalse(TEXT("Holding the trigger cannot substitute for a fresh hip shot"), Prompt.AllowsCombatShot(false, false));
	TestFalse(TEXT("An aimed trigger cannot complete hip fire"), Prompt.AllowsCombatShot(true, true));
	TestTrue(TEXT("A new unaimed trigger is accepted"), Prompt.AllowsCombatShot(true, false));
	Prompt.Kind = EVRTutorialInputKind::Aim;
	TestFalse(TEXT("Shooting before aiming cannot bypass the aim step"), Prompt.AllowsCombatShot(true, false));
	Prompt.Kind = EVRTutorialInputKind::Fire;
	TestFalse(TEXT("A held trigger cannot satisfy aimed fire"), Prompt.AllowsCombatShot(false, true));
	TestFalse(TEXT("Releasing aim before firing cannot satisfy aimed fire"), Prompt.AllowsCombatShot(true, false));
	TestTrue(TEXT("A new trigger while aiming is accepted"), Prompt.AllowsCombatShot(true, true));

	using ESlot = ETunaSweeperItemSlotSource;
	Prompt.Kind = EVRTutorialInputKind::DragToQuickSlot;
	Prompt.Source = { ESlot::AuxiliaryBag, 2 };
	Prompt.Target = { ESlot::UsableQuickSlot, 4 };
	TestTrue(TEXT("Accept the highlighted source and assigned target"), Prompt.AllowsDrop({ESlot::AuxiliaryBag, 2}, {ESlot::UsableQuickSlot, 4}));
	TestFalse(TEXT("The same index in another bag is a different source"), Prompt.AllowsDrop({ESlot::Inventory, 2}, Prompt.Target));
	TestFalse(TEXT("A different valid quick slot cannot satisfy the drag"), Prompt.AllowsDrop(Prompt.Source, {ESlot::UsableQuickSlot, 0}));
	TestFalse(TEXT("Dropping onto the same index in equipment cannot consume the lesson"), Prompt.AllowsDrop(Prompt.Source, {ESlot::Equipment, 4}));
	Prompt.Kind = EVRTutorialInputKind::None;
	TestFalse(TEXT("An old drag cannot move the item after cancelling practice"), Prompt.AllowsDrop(Prompt.Source, Prompt.Target));
	return true;
}
#endif
