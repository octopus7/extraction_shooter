#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Subsystem/TunaSweeperInteractionSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaLootReachTest, "TunaSweeper.Interaction.LootReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaLootReachTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Interaction world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};

	World->InitializeActorsForPlay(FURL());
	auto* Interactions = World->GetSubsystem<UTunaSweeperInteractionSubsystem>();
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* Player = World->SpawnActor<ACharacter>(FVector(0, 0, 90), FRotator::ZeroRotator);
	auto* CloseBox = World->SpawnActor<ATunaSweeperLootContainerActor>(FVector(140, 0, 0), FRotator::ZeroRotator);
	auto* FarBox = World->SpawnActor<ATunaSweeperLootContainerActor>(FVector(0, 180, 0), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("Interaction fixture"), Interactions && Controller && Player && CloseBox && FarBox)) return false;
	Controller->Possess(Player);
	auto* Close = CloseBox->GetInteractableComponent();
	auto* Far = FarBox->GetInteractableComponent();
	Interactions->RegisterInteractable(Close);
	Interactions->RegisterInteractable(Far);
	Interactions->Tick(0.f);
	TestTrue(TEXT("Clear path selects nearer chest"), Interactions->GetFocusedInteractable() == Close);

	// Like DoorBodyCollision, this barrier blocks Pawn but ignores Visibility.
	auto* Barrier = World->SpawnActor<AActor>();
	auto* Panel = NewObject<UBoxComponent>(Barrier);
	Barrier->SetRootComponent(Panel);
	Panel->SetBoxExtent(FVector(5, 70, 100));
	Panel->SetWorldLocation(FVector(70, 0, 90));
	Panel->SetCollisionObjectType(ECC_WorldStatic);
	Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Panel->SetCollisionResponseToAllChannels(ECR_Ignore);
	Panel->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Panel->RegisterComponent();

	TestTrue(TEXT("Still inside distance"), Close->IsWithinInteractionDistance(Player));
	TestFalse(TEXT("Closed door blocks reach before focus updates"), Close->CanReachFrom(Player));
	// An empty instance has no loot data, but entering OpenRuntimeContainer would
	// still bind the chest to its close event before trying to build contents.
	auto* Game = NewObject<UTunaSweeperGameInstance>(GEngine);
	World->SetGameInstance(Game);
	TestFalse(TEXT("Stale interaction cannot open"), Close->RequestInteraction(Player));
	TestFalse(TEXT("Blocked request never touches runtime loot"), Game->OnActiveLootContainerUiClosed.IsBoundToObject(CloseBox));
	Interactions->Tick(0.f);
	TestTrue(TEXT("Blocked chest does not steal focus"), Interactions->GetFocusedInteractable() == Far);
	Panel->SetWorldLocation(FVector(70, -120, 90));
	Interactions->Tick(0.f);
	TestTrue(TEXT("Moving the door restores focus"), Interactions->GetFocusedInteractable() == Close);
	Close->RequestInteraction(Player);
	TestTrue(TEXT("Open doorway reaches runtime loot"), Game->OnActiveLootContainerUiClosed.IsBoundToObject(CloseBox));
	World->SetGameInstance(nullptr);
	Player->SetActorLocation(FVector(-100, 0, 90));
	TestFalse(TEXT("Clear path still requires range"), Close->CanReachFrom(Player));
	return true;
}

#endif
