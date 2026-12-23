#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"
#include "Player/TunaSweeperPlayerController.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperHudExternalPanelWidget.h"
#include "UObject/StrongObjectPtr.h"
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
	CloseBox->DispatchBeginPlay();
	FHitResult Hit;
	const FVector Beyond(300, 0, 90);
	Player->SetActorLocation(Beyond, true, &Hit);
	TestTrue(TEXT("Placed chest blocks the capsule at its body"), Hit.IsValidBlockingHit() &&
		Hit.GetComponent() == CloseBox->GetBodyMeshComponent() && !Hit.GetComponent()->CanCharacterStepUp(Player));
	TestTrue(TEXT("Chest remains reachable at contact"), Close->CanReachFrom(Player));
	TestTrue(TEXT("Lid cannot push a looting player"), CloseBox->GetLidMeshComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap);
	CloseBox->SetContainerDataIds(7010, 0);
	TestTrue(TEXT("Harvestable is passable"), CloseBox->GetBodyMeshComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap);
	CloseBox->SetContainerDataIds(7001, 0);
	TestTrue(TEXT("Reassigned crate blocks again"), CloseBox->GetBodyMeshComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
	CloseBox->SetDroppedLootDataIds(7001, 0);
	Player->SetActorLocation(Beyond, true, &Hit);
	TestTrue(TEXT("Identical dropped loot cannot trap a player"), !Hit.bBlockingHit && Player->GetActorLocation().Equals(Beyond, 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaLootWalkTest, "TunaSweeper.Interaction.LootWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaLootWalkTest::RunTest(const FString& Parameters)
{
	struct FContextAccess : UGameInstance
	{
		static void Attach(UGameInstance* Game, FWorldContext* Context)
		{
			auto Member = &FContextAccess::WorldContext;
			Game->*Member = Context;
		}
	};
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Loot world"), World)) return false;
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	TStrongObjectPtr<UTunaSweeperGameInstance> Game(NewObject<UTunaSweeperGameInstance>(GEngine));
	FContextAccess::Attach(Game.Get(), &Context);
	Context.OwningGameInstance = Game.Get();
	World->SetGameInstance(Game.Get());
	Game->bInventoryStateInitialized = true;
	Game->bSuppressSaveWritesForTests = true;
	Game->UGameInstance::Init();
	ON_SCOPE_EXIT
	{
		Game->UGameInstance::Shutdown();
		World->SetGameInstance(nullptr);
		Context.OwningGameInstance = nullptr;
		FContextAccess::Attach(Game.Get(), nullptr);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};
	Game->ResetPlayerSlotArrays();
	auto* Controller = World->SpawnActor<ATunaSweeperPlayerController>();
	auto* Player = World->SpawnActor<ATunaSweeperTopDownCharacter>(FVector(0, 0, 90), FRotator::ZeroRotator);
	auto* Box = World->SpawnActor<ATunaSweeperLootContainerActor>(FVector(140, 0, 0), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("Loot fixture"), Controller && Player && Box)) return false;
	Controller->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	Controller->Possess(Player);
	auto* Hud = NewObject<UTunaSweeperGameHudWidget>(World);
	Controller->GameHudWidget = Hud;
	Hud->SetOwningPlayer(Controller);
	Hud->ExternalPanelWidget = NewObject<UTunaSweeperHudExternalPanelWidget>(Hud);

	FTunaSweeperLootContainerInstance Loot;
	Loot.Capacity = 2;
	Loot.Items.SetNum(2);
	for (auto& Stack : Loot.Items)
	{
		Stack.ItemId = 3004;
		Stack.Quantity = 1;
	}
	Game->SetActiveLootContainerInstance(Loot, Box);
	Hud->ShowLootContainerPanel(Loot);
	Controller->UpdateLootContainerReach();
	TestTrue(TEXT("Nearby loot stays open"), Hud->IsWorldLootPanelOpen());
	TestTrue(TEXT("Combat remains locked"), Player->IsGameplayActionInputLocked());
	const FInputActionValue Walk(FVector2D(0, -1));
	Player->HandleMove(Walk);
	TestFalse(TEXT("Can walk away from loot"), Player->ConsumeMovementInputVector().IsNearlyZero());
	FTunaSweeperItemSlotReference Hover;
	Hover.Source = ETunaSweeperItemSlotSource::LootContainer;
	Hover.SlotIndex = 0;
	Game->SetHoveredItemSlot(Hover);
	Player->HandleInteract(FInputActionValue(true));
	TestEqual(TEXT("Interact takes the hovered item"), Game->CountInventoryItemById(3004), 1);
	Hover.SlotIndex = 1;
	Game->SetHoveredItemSlot(Hover);
	Player->SetActorLocation(FVector(-300, 0, 90));
	Controller->UpdateLootContainerReach();
	TestEqual(TEXT("Leaving closes loot"), Hud->GetHudMode(), ETunaSweeperHudMode::None);
	TestFalse(TEXT("No stale hover"), Game->HasHoveredItemSlot());
	TestFalse(TEXT("No stale container"), Game->HasActiveLootContainer());
	FTunaSweeperItemSlotReference Target;
	Target.Source = ETunaSweeperItemSlotSource::Inventory;
	Target.SlotIndex = 1;
	TestFalse(TEXT("A pending drag cannot loot from afar"), Game->MoveItemBetweenSlots(Hover, Target));
	Hud->ShowInventoryOnlyPanel();
	Player->HandleMove(Walk);
	TestTrue(TEXT("Ordinary inventory still blocks movement"), Player->ConsumeMovementInputVector().IsNearlyZero());
	Controller->UpdateLootContainerReach();
	TestEqual(TEXT("Ordinary inventory stays open"), Hud->GetHudMode(), ETunaSweeperHudMode::Inventory);
	return true;
}

#endif
