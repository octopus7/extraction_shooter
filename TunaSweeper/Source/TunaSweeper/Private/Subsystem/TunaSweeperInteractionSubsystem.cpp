#include "Subsystem/TunaSweeperInteractionSubsystem.h"
#include "Scenario/TrailerGameMode.h"
#include "Settings/TunaSweeperWorkbenchFeatures.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Character/TunaSweeperFacilityNpcActor.h"
#include "Character/TunaSweeperMoleCompanionActor.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Interaction/TunaSweeperBlockedIntakeScreenActor.h"
#include "Interaction/TunaSweeperPowerFacilityActor.h"
#include "Interaction/TunaSweeperEthanolFacilityActor.h"
#include "Interaction/TunaSweeperRockfallBarrierActor.h"
#include "Interaction/TunaSweeperQuestFacilityActor.h"
#include "Interaction/TunaSweeperDeliveryDestinationActor.h"
#include "Interaction/TunaSweeperParcelContainerActor.h"
#include "Interaction/TunaSweeperRegionLinkActor.h"
#include "Interaction/TunaSweeperCrowbarWallRackActor.h"
#include "Interaction/DifficultyCandlestickActor.h"
#include "../../TunaSweeperDebugRifleSupplyActor.h"
#include "Interaction/TunaSweeperDoorActor.h"
#include "Interaction/TunaSweeperHousingManagementActor.h"
#include "Interaction/TunaSweeperItemSpawnInteractableActor.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Interaction/TunaSweeperLevelTravelInteractableActor.h"
#include "BossTest/BossBounty.h"
#include "Interaction/TunaSweeperLadderTransferActor.h"
#include "Interaction/TunaSweeperRailInteractionComponent.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Interaction/TunaSweeperLootContainerSpawnInteractableActor.h"
#include "Interaction/TunaSweeperMemoAnchor.h"
#include "Interaction/TunaSweeperPersistentDoorActor.h"
#include "Interaction/TunaSweeperChainLinkGate.h"
#include "Interaction/TunaSweeperGateLockControl.h"
#include "Retreat/RetreatClearable.h"
#include "Tutorial/VRTutorialDoorPanel.h"
#include "Interaction/TunaSweeperPickupItemActor.h"
#include "Interaction/TunaSweeperResearchStationActor.h"
#include "Interaction/TunaSweeperWardrobeActor.h"
#include "Interaction/GrandfatherClock.h"
#include "Interaction/TunaSweeperQuestRewardLockerActor.h"
#include "Interaction/TunaSweeperNpcFeedingComponent.h"
#include "Interaction/TunaSweeperNpcBarterComponent.h"
#include "WaveDefense/WaveDefenseTerminal.h"
#include "IconEditor/IconEditorTerminal.h"
#include "Encyclopedia/EncyclopediaTerminal.h"
#include "Scenario/TunaSweeperEndingActor.h"
#include "Vehicle/TunaSweeperVehicleMountComponent.h"
#include "Vehicle/TunaSweeperATVActor.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Interaction/TunaSweeperSelfDestructInteractableActor.h"
#include "Interaction/TunaSweeperShopActor.h"
#include "Interaction/TunaSweeperQuestVendingActor.h"
#include "Interaction/TunaSweeperDebugArmoryActor.h"
#include "Interaction/TunaSweeperStorageActor.h"
#include "Interaction/TunaSweeperWarpPointActor.h"
#include "Interaction/TunaSweeperWorkbenchActor.h"
#include "Interaction/TunaSweeperWorldProgressActor.h"
#include "Interaction/TunaSweeperFoodWarehouseActor.h"
#include "Kismet/GameplayStatics.h"
#include "Player/TunaSweeperPlayerController.h"
#include "GameFramework/Actor.h"
#include "Stats/Stats.h"
#include "Subsystem/TunaSweeperHousingSubsystem.h"
#include "Subsystem/TunaSweeperQuestSubsystem.h"
#include "Subsystem/TunaSweeperMemoSubsystem.h"
#include "Subsystem/TunaSweeperScenarioSubsystem.h"
#include "Subsystem/TunaSweeperSpeechBubbleSubsystem.h"

namespace TunaSweeperInteractionQuestEvents
{
	bool IsBunkerMap(const UWorld* World)
	{
		return World && World->GetMapName().EndsWith(TEXT("BunkerMap"));
	}

	bool IsHousingInteractionSuppressed(const UWorld* World)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		const UTunaSweeperHousingSubsystem* HousingSubsystem = GameInstance
			? GameInstance->GetSubsystem<UTunaSweeperHousingSubsystem>()
			: nullptr;
		return HousingSubsystem && HousingSubsystem->IsHousingModeOpen();
	}

	int32 ResolveQuestIdForActor(const AActor* Actor)
	{
		if (const auto* Vending = Cast<ATunaSweeperQuestVendingActor>(Actor)) return Vending->ResolveQuestId();
		if (const ATunaSweeperMoleCompanionActor* MoleActor = Cast<ATunaSweeperMoleCompanionActor>(Actor))
		{
			return MoleActor->ResolveQuestId();
		}

		if (const ATunaSweeperFacilityNpcActor* FacilityNpcActor = Cast<ATunaSweeperFacilityNpcActor>(Actor))
		{
			return FacilityNpcActor->ResolveQuestId();
		}

		return 0;
	}

	FName ResolveQuestProviderIdForActor(const AActor* Actor)
	{
		if (const auto* Vending = Cast<ATunaSweeperQuestVendingActor>(Actor)) return Vending->GetQuestProviderId();
		if (const auto* Mole = Cast<ATunaSweeperMoleCompanionActor>(Actor)) return Mole->GetQuestProviderId();
		if (const auto* Npc = Cast<ATunaSweeperFacilityNpcActor>(Actor)) return Npc->GetQuestProviderId();
		return NAME_None;
	}

	FName GetInteractionTypeName(ETunaSweeperInteractionType InteractionType)
	{
		switch (InteractionType)
		{
		case ETunaSweeperInteractionType::ItemPickup:
			return FName(TEXT("item_pickup"));
		case ETunaSweeperInteractionType::ItemSpawn:
			return FName(TEXT("item_spawn"));
		case ETunaSweeperInteractionType::LootContainerOpen:
			return FName(TEXT("loot_container_open"));
		case ETunaSweeperInteractionType::LootContainerSpawn:
			return FName(TEXT("loot_container_spawn"));
		case ETunaSweeperInteractionType::LevelTravel:
			return FName(TEXT("level_travel"));
		case ETunaSweeperInteractionType::Quest:
			return FName(TEXT("quest"));
		case ETunaSweeperInteractionType::SelfDestruct:
			return FName(TEXT("self_destruct"));
		case ETunaSweeperInteractionType::WorldProgress:
			return FName(TEXT("world_progress"));
		case ETunaSweeperInteractionType::QuestFacilityUse:
			return FName(TEXT("quest_facility_use"));
		case ETunaSweeperInteractionType::PersistentDoor:
			return FName(TEXT("persistent_door"));
		case ETunaSweeperInteractionType::WarpPoint:
			return FName(TEXT("warp_point"));
		case ETunaSweeperInteractionType::Memo:
			return FName(TEXT("memo"));
		case ETunaSweeperInteractionType::DoorOpen:
			return FName(TEXT("door_open"));
		case ETunaSweeperInteractionType::HousingManagement:
			return FName(TEXT("housing_management"));
		case ETunaSweeperInteractionType::StorageOpen:
			return FName(TEXT("storage_open"));
		case ETunaSweeperInteractionType::ShopOpen:
			return FName(TEXT("shop_open"));
		case ETunaSweeperInteractionType::WorkbenchOpen:
			return FName(TEXT("workbench_open"));
		case ETunaSweeperInteractionType::WorkbenchCraft:
			return FName(TEXT("workbench_craft"));
		case ETunaSweeperInteractionType::WorkbenchDismantle:
			return FName(TEXT("workbench_dismantle"));
		case ETunaSweeperInteractionType::WorkbenchBlueprintRegister:
			return FName(TEXT("workbench_blueprint_register"));
		case ETunaSweeperInteractionType::MoleDialogue:
			return FName(TEXT("mole_dialogue"));
		case ETunaSweeperInteractionType::DifficultyAdjustment:
			return FName(TEXT("difficulty_adjustment"));
		case ETunaSweeperInteractionType::Research:
			return FName(TEXT("research"));
		case ETunaSweeperInteractionType::FloorClock:
			return FName(TEXT("floor_clock"));
		case ETunaSweeperInteractionType::WardrobeOpen:
			return FName(TEXT("wardrobe_open"));
		case ETunaSweeperInteractionType::VehicleMount:
			return FName(TEXT("vehicle_mount"));
		case ETunaSweeperInteractionType::LadderTransfer:
			return FName(TEXT("ladder_transfer"));
		default:
			return NAME_None;
		}
	}

	void SortInteractablesForDisplay(TArray<UTunaSweeperInteractableComponent*>& Interactables)
	{
		Interactables.Sort([](const UTunaSweeperInteractableComponent& Left, const UTunaSweeperInteractableComponent& Right)
		{
			if (Left.GetInteractionOrder() != Right.GetInteractionOrder())
			{
				return Left.GetInteractionOrder() < Right.GetInteractionOrder();
			}

			return Left.GetFName().LexicalLess(Right.GetFName());
		});
	}
}

void UTunaSweeperInteractionSubsystem::Tick(float DeltaTime)
{
	if (TunaSweeperInteractionQuestEvents::IsHousingInteractionSuppressed(GetWorld()))
	{
		FocusedInteractable.Reset();
		FocusedInteractionOwner.Reset();
		FocusedInteractionIndex = 0;
		return;
	}

	RefreshFocusedInteractable();
}

TStatId UTunaSweeperInteractionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTunaSweeperInteractionSubsystem, STATGROUP_Tickables);
}

bool UTunaSweeperInteractionSubsystem::IsTickable() const
{
	return GetWorld() && GetWorld()->IsGameWorld();
}

void UTunaSweeperInteractionSubsystem::RegisterInteractable(UTunaSweeperInteractableComponent* Interactable)
{
	if (IsValid(Interactable))
	{
		RegisteredInteractables.Add(Interactable);
	}
}

void UTunaSweeperInteractionSubsystem::UnregisterInteractable(UTunaSweeperInteractableComponent* Interactable)
{
	RegisteredInteractables.Remove(Interactable);

	if (FocusedInteractable.Get() == Interactable)
	{
		FocusedInteractable.Reset();
	}

	if (Interactable && FocusedInteractionOwner.Get() == Interactable->GetOwner())
	{
		FocusedInteractionOwner.Reset();
		FocusedInteractionIndex = 0;
	}
}

UTunaSweeperInteractableComponent* UTunaSweeperInteractionSubsystem::GetFocusedInteractable() const
{
	return FocusedInteractable.Get();
}

bool UTunaSweeperInteractionSubsystem::MoveFocusedInteractionSelection(int32 SelectionDelta, APawn* InstigatorPawn)
{
	if (!InstigatorPawn || SelectionDelta == 0)
	{
		return false;
	}

	RefreshFocusedInteractable();

	AActor* Owner = FocusedInteractionOwner.Get();
	if (!Owner)
	{
		return false;
	}

	TArray<UTunaSweeperInteractableComponent*> OwnerInteractables;
	GatherCandidateInteractablesForOwner(Owner, InstigatorPawn, true, OwnerInteractables);
	if (OwnerInteractables.Num() <= 1)
	{
		return false;
	}

	const int32 CurrentIndex = OwnerInteractables.IsValidIndex(FocusedInteractionIndex)
		? FocusedInteractionIndex
		: FindInteractableIndex(OwnerInteractables, FocusedInteractable.Get());
	const int32 BaseIndex = CurrentIndex == INDEX_NONE ? 0 : CurrentIndex;
	const int32 WrappedIndex = (BaseIndex + SelectionDelta % OwnerInteractables.Num() + OwnerInteractables.Num()) % OwnerInteractables.Num();

	FocusedInteractionIndex = WrappedIndex;
	FocusedInteractable = OwnerInteractables[FocusedInteractionIndex];
	return true;
}

bool UTunaSweeperInteractionSubsystem::TryInteract(APawn* InstigatorPawn)
{
	RefreshFocusedInteractable();
	return RequestInteraction(FocusedInteractable.Get(), InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::RequestInteraction(UTunaSweeperInteractableComponent* Interactable, APawn* InstigatorPawn)
{
	if (const auto* Controller = InstigatorPawn ? Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController()) : nullptr;
		Controller && (Controller->IsIconEditorOpen() || Controller->IsEncyclopediaOpen() || Controller->IsFloorClockOpen())) return false;
	if (const auto* Character = Cast<ATunaSweeperTopDownCharacter>(InstigatorPawn); Character && (Character->IsMountedInVehicle() || Character->IsDead())) return false;
	if (!IsValid(Interactable) ||
		!IsValid(InstigatorPawn) ||
		!CanOfferInteraction(Interactable) ||
		!Interactable->CanReachFrom(InstigatorPawn))
	{
		return false;
	}

	const ETunaSweeperInteractionType RequestedInteractionType = Interactable->GetInteractionType();
	const FName RequestedObjectiveEventId = Interactable->GetObjectiveEventId();
	bool bHandled = false;
	switch (RequestedInteractionType)
	{
	case ETunaSweeperInteractionType::TideCaveBounty:
		if (auto* Bounty = Cast<ABossBounty>(Interactable->GetOwner()))
			return Bounty->ClaimFigurine(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::RetreatClear:
		if (auto* Object = Cast<ARetreatClearable>(Interactable->GetOwner()))
		{
			return Object->Clear();
		}
		return false;
	case ETunaSweeperInteractionType::RailStation:
		if (auto* Rail = Cast<UTunaSweeperRailInteractionComponent>(Interactable)) return Rail->Interact(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::ItemPickup:
		bHandled = HandlePickupItemInteraction(Interactable);
		break;
	case ETunaSweeperInteractionType::ItemSpawn:
		bHandled = HandleItemSpawnInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::LootContainerOpen:
		bHandled = HandleLootContainerOpenInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::LootContainerSpawn:
		bHandled = HandleLootContainerSpawnInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::LevelTravel:
		bHandled = HandleLevelTravelInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::Quest:
		bHandled = HandleQuestInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::SelfDestruct:
		bHandled = HandleSelfDestructInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::WorldProgress:
		bHandled = HandleWorldProgressInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::QuestFacilityUse:
		if (auto* Facility = Cast<ATunaSweeperQuestFacilityActor>(Interactable->GetOwner()))
			bHandled = Facility->TryUseFacility(InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::PersistentDoor:
		bHandled = HandlePersistentDoorInteraction(Interactable);
		break;
	case ETunaSweeperInteractionType::ChainLinkGate:
		if (auto* Gate = Cast<ATunaSweeperChainLinkGate>(Interactable->GetOwner()))
			return Gate->InspectLock(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::GateLockControl:
		if (auto* Control = Cast<ATunaSweeperGateLockControl>(Interactable->GetOwner()))
			return Control->OpenGate(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::TrainingDoorPanel:
		if (auto* Panel = Cast<AVRTutorialDoorPanel>(Interactable->GetOwner())) return Panel->Use(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::WarpPoint:
		bHandled = HandleWarpPointInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::LadderTransfer:
		if (auto* Ladder = Cast<ATunaSweeperLadderTransferActor>(Interactable->GetOwner()))
		{
			bHandled = Ladder->TryTransferPlayer(InstigatorPawn);
		}
		break;
	case ETunaSweeperInteractionType::Memo:
		bHandled = HandleMemoInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::DoorOpen:
		bHandled = HandleDoorOpenInteraction(Interactable);
		break;
	case ETunaSweeperInteractionType::HousingManagement:
		bHandled = HandleHousingManagementInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::StorageOpen:
		bHandled = HandleStorageOpenInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::ShopOpen:
		bHandled = HandleShopOpenInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::NpcBarter:
		if (auto* Barter = Cast<UTunaSweeperNpcBarterComponent>(Interactable))
			return Barter->TryBarter(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::NpcFeeding:
		if (auto* Feeding = Cast<UTunaSweeperNpcFeedingComponent>(Interactable))
			return Feeding->TryFeed(InstigatorPawn);
		return false;
	case ETunaSweeperInteractionType::WaveDefense:
		if (auto* Terminal = Cast<AWaveDefenseTerminal>(Interactable->GetOwner())) bHandled = Terminal->OpenFor(InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::Ending:
		if (auto* Ending = Cast<ATunaSweeperEndingActor>(Interactable->GetOwner())) bHandled = Ending->StartEnding(InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::IconEditor:
		if (auto* Terminal = Cast<AIconEditorTerminal>(Interactable->GetOwner())) bHandled = Terminal->OpenFor(InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::Encyclopedia:
		if (auto* Terminal = Cast<AEncyclopediaTerminal>(Interactable->GetOwner())) bHandled = Terminal->OpenFor(InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::QuestRewardLockerOpen:
	{
		ATunaSweeperQuestRewardLockerActor* Locker = Cast<ATunaSweeperQuestRewardLockerActor>(Interactable->GetOwner());
		ATunaSweeperPlayerController* Controller = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
		bHandled = Locker && Controller && Controller->OpenQuestRewardLockerPanel(Locker);
		break;
	}
	case ETunaSweeperInteractionType::DebugArmoryOpen:
#if !UE_BUILD_SHIPPING
		if (auto* Armory = Cast<ATunaSweeperDebugArmoryActor>(Interactable->GetOwner()))
		{
			auto* Controller = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
			bHandled = Controller && Controller->OpenDebugArmoryPanel(Armory);
		}
#endif
		break;
	case ETunaSweeperInteractionType::WorkbenchOpen:
		bHandled = HandleWorkbenchOpenInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::WorkbenchCraft:
		bHandled = HandleWorkbenchCraftInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::WorkbenchDismantle:
		bHandled = HandleWorkbenchDismantleInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::WorkbenchBlueprintRegister:
		bHandled = HandleWorkbenchBlueprintRegisterInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::DifficultyAdjustment:
		bHandled = HandleDifficultyAdjustmentInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::Research:
		bHandled = HandleResearchInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::FloorClock:
		if (auto* PC = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController()))
			bHandled = PC->OpenFloorClock(Cast<AGrandfatherClock>(Interactable->GetOwner()));
		break;
	case ETunaSweeperInteractionType::WardrobeOpen:
		bHandled = HandleWardrobeOpenInteraction(Interactable, InstigatorPawn);
		break;
	case ETunaSweeperInteractionType::VehicleMount:
		if (auto* Mount = Cast<UTunaSweeperVehicleMountComponent>(Interactable))
		{
			auto* Character = Cast<ATunaSweeperTopDownCharacter>(InstigatorPawn);
			bHandled = Mount->TryMount(Character);
		}
		break;
	default:
		return false;
	}

	if (bHandled)
	{
		if (UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
		{
			if (UTunaSweeperQuestSubsystem* QuestSubsystem = GameInstance->GetSubsystem<UTunaSweeperQuestSubsystem>())
			{
				QuestSubsystem->NotifyInteractionCompleted(
					RequestedObjectiveEventId,
					TunaSweeperInteractionQuestEvents::GetInteractionTypeName(RequestedInteractionType));
			}
		}
	}

	return bHandled;
}

void UTunaSweeperInteractionSubsystem::AddAvailableQuestGiverLocations(const UTunaSweeperQuestSubsystem& Quests, TArray<FVector>& Locations) const
{
	TSet<FName> AvailableProviders;
	Quests.GetAvailableQuestGivers(AvailableProviders);
	for (const auto& Entry : RegisteredInteractables)
	{
		const auto* Interaction = Entry.Get();
		if (!Interaction || Interaction->GetInteractionType() != ETunaSweeperInteractionType::Quest || !Interaction->IsVisible()) continue;
		const AActor* Owner = Interaction->GetOwner();
		if (!IsValid(Owner) || Owner->IsHidden() || Owner->IsActorBeingDestroyed()) continue;
		const FName Provider = TunaSweeperInteractionQuestEvents::ResolveQuestProviderIdForActor(Owner);
		if (Provider.IsNone() || !AvailableProviders.Contains(Provider)) continue;
		// The NPC panel can offer another quest even when it initially selects a reward.
		if (TunaSweeperInteractionQuestEvents::ResolveQuestIdForActor(Owner) <= 0) continue;
		Locations.AddUnique(Owner->GetActorLocation());
	}
}

bool UTunaSweeperInteractionSubsystem::CanOfferInteraction(const UTunaSweeperInteractableComponent* Interactable) const
{
	const auto* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Player && Player->IsMountedInVehicle()) return false;
	if (!IsValid(Interactable) || Interactable->GetInteractionType() == ETunaSweeperInteractionType::None)
	{
		return false;
	}

	if (!IsValid(Interactable->GetOwner()) || Interactable->GetOwner()->IsHidden())
	{
		return false;
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::TideCaveBounty)
	{
		const auto* Bounty = Cast<ABossBounty>(Interactable->GetOwner());
		return Bounty && Bounty->IsReady();
	}
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::RetreatClear)
	{
		const auto* Object = Cast<ARetreatClearable>(Interactable->GetOwner());
		return Object && Object->CanClear();
	}
	if (const auto* Feeding = Cast<UTunaSweeperNpcFeedingComponent>(Interactable); Feeding && !Feeding->IsUnlocked()) return false;
	if (const auto* Barter = Cast<UTunaSweeperNpcBarterComponent>(Interactable); Barter && !Barter->IsUnlocked()) return false;
	if (const auto* Rail = Cast<UTunaSweeperRailInteractionComponent>(Interactable); Rail && !Rail->CanOffer()) return false;
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::GateLockControl)
	{
		const auto* Control = Cast<ATunaSweeperGateLockControl>(Interactable->GetOwner());
		return Control && Control->CanOpenGate();
	}
	const auto* Armory = Cast<ATunaSweeperDebugArmoryActor>(Interactable->GetOwner());
	if (Armory && !ATunaSweeperDebugArmoryActor::IsArmoryEnabled()) return false;
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::DebugArmoryOpen)
	{
		return Armory && ATunaSweeperDebugArmoryActor::IsArmoryEnabled() &&
			!TunaSweeperInteractionQuestEvents::IsHousingInteractionSuppressed(GetWorld());
	}

	if (TunaSweeperInteractionQuestEvents::IsHousingInteractionSuppressed(GetWorld()))
	{
		return false;
	}
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::QuestFacilityUse)
	{
		const auto* Facility = Cast<ATunaSweeperQuestFacilityActor>(Interactable->GetOwner());
		return Facility && Facility->IsFacilityUnlocked();
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::VehicleMount)
	{
		const auto* Mount = Cast<UTunaSweeperVehicleMountComponent>(Interactable);
		return Mount && !Mount->GetRider() && (!Player || Mount->CanMount(Player));
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::LadderTransfer)
	{
		const auto* Ladder = Cast<ATunaSweeperLadderTransferActor>(Interactable->GetOwner());
		return Ladder && Ladder->CanTransferPlayer(UGameplayStatics::GetPlayerPawn(this, 0));
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::Memo)
	{
		const ATunaSweeperMemoAnchor* MemoActor = Cast<ATunaSweeperMemoAnchor>(Interactable->GetOwner());
		return MemoActor && MemoActor->CanCollectMemo();
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::StorageOpen)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld());
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::ShopOpen)
	{
		if (const auto* Vending = Cast<ATunaSweeperQuestVendingActor>(Interactable->GetOwner());
			Vending && !Vending->IsShopAvailable()) return false;
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld());
	}

	if (!TunaSweeperWorkbenchFeatures::bEnableWorkbenchExtraModes &&
		(Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchDismantle ||
		 Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchBlueprintRegister))
	{
		return false;
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchOpen ||
		Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchCraft ||
		Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchDismantle ||
		Interactable->GetInteractionType() == ETunaSweeperInteractionType::WorkbenchBlueprintRegister)
	{
		const UWorld* World = GetWorld();
		const auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
		return Game && TunaSweeperInteractionQuestEvents::IsBunkerMap(World) && Game->CanAccessWorkbench();
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::MoleDialogue)
	{
		// Existing Blueprints still contain this component. Quest is the single entry point.
		return false;
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::DifficultyAdjustment)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			Cast<ADifficultyCandlestickActor>(Interactable->GetOwner());
	}

	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::QuestRewardLockerOpen)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			Cast<ATunaSweeperQuestRewardLockerActor>(Interactable->GetOwner());
	}
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::FloorClock)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			Cast<AGrandfatherClock>(Interactable->GetOwner());
	}
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::WardrobeOpen)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			Cast<ATunaSweeperWardrobeActor>(Interactable->GetOwner());
	}
	if (Interactable->GetInteractionType() == ETunaSweeperInteractionType::Research)
	{
		return TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			Cast<ATunaSweeperResearchStationActor>(Interactable->GetOwner());
	}

	if (Interactable->GetInteractionType() != ETunaSweeperInteractionType::Quest)
	{
		return true;
	}
	if (const auto* Vending = Cast<ATunaSweeperQuestVendingActor>(Interactable->GetOwner());
		Vending && Vending->IsAwaitingDeparture()) return true;

	if (TunaSweeperInteractionQuestEvents::ResolveQuestIdForActor(Interactable->GetOwner()) > 0)
	{
		return true;
	}

	// Keep an unfinished introduction reachable even before a quest becomes available.
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const auto* Quests = GameInstance ? GameInstance->GetSubsystem<UTunaSweeperQuestSubsystem>() : nullptr;
	int32 SubmissionQuest = 0;
	if (Quests && Quests->TryGetItemSubmissionQuestForProvider(
		TunaSweeperInteractionQuestEvents::ResolveQuestProviderIdForActor(Interactable->GetOwner()), SubmissionQuest)) return true;
	const auto* Scenarios = GameInstance ? GameInstance->GetSubsystem<UTunaSweeperScenarioSubsystem>() : nullptr;
	FTunaSweeperScenarioPresentation Presentation;
	return Cast<ATunaSweeperMoleCompanionActor>(Interactable->GetOwner()) &&
		TunaSweeperInteractionQuestEvents::IsBunkerMap(World) && Scenarios &&
		Scenarios->TryResolveScenario(TEXT("interaction.mole"), FName(*World->GetMapName()), false, Presentation);
}

bool UTunaSweeperInteractionSubsystem::ShouldDisplayMarkerForInteractable(
	const UTunaSweeperInteractableComponent* Interactable) const
{
	if (GetWorld() && GetWorld()->GetAuthGameMode<ATrailerGameMode>()) return false;
	if (!IsValid(Interactable) || !CanOfferInteraction(Interactable))
	{
		return false;
	}

	return ResolveMarkerInteractableForOwner(Interactable->GetOwner()) == Interactable;
}

bool UTunaSweeperInteractionSubsystem::IsFocusedInteractionGroupMarker(
	const UTunaSweeperInteractableComponent* Interactable) const
{
	if (!IsValid(Interactable) || !FocusedInteractable.IsValid() || !FocusedInteractionOwner.IsValid())
	{
		return false;
	}

	return FocusedInteractionOwner.Get() == Interactable->GetOwner() &&
		ResolveMarkerInteractableForOwner(FocusedInteractionOwner.Get()) == Interactable;
}

void UTunaSweeperInteractionSubsystem::GetMarkerInteractionOptions(
	const UTunaSweeperInteractableComponent* MarkerInteractable,
	TArray<FText>& OutDisplayNames,
	int32& OutFocusedIndex) const
{
	OutDisplayNames.Reset();
	OutFocusedIndex = INDEX_NONE;

	if (!IsValid(MarkerInteractable) ||
		!FocusedInteractionOwner.IsValid() ||
		MarkerInteractable->GetOwner() != FocusedInteractionOwner.Get() ||
		ResolveMarkerInteractableForOwner(FocusedInteractionOwner.Get()) != MarkerInteractable)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const APawn* PlayerPawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	TArray<UTunaSweeperInteractableComponent*> OwnerInteractables;
	GatherCandidateInteractablesForOwner(FocusedInteractionOwner.Get(), PlayerPawn, true, OwnerInteractables);
	if (OwnerInteractables.Num() <= 1)
	{
		return;
	}

	OutFocusedIndex = FindInteractableIndex(OwnerInteractables, FocusedInteractable.Get());
	if (OutFocusedIndex == INDEX_NONE)
	{
		OutFocusedIndex = FMath::Clamp(FocusedInteractionIndex, 0, OwnerInteractables.Num() - 1);
	}

	for (const UTunaSweeperInteractableComponent* OwnerInteractable : OwnerInteractables)
	{
		OutDisplayNames.Add(OwnerInteractable ? OwnerInteractable->GetInteractionDisplayName() : FText::GetEmpty());
	}
}

void UTunaSweeperInteractionSubsystem::GatherCandidateInteractablesForOwner(
	const AActor* Owner,
	const APawn* PlayerPawn,
	bool bRequireInteractionDistance,
	TArray<UTunaSweeperInteractableComponent*>& OutInteractables) const
{
	OutInteractables.Reset();

	if (!Owner)
	{
		return;
	}

	for (auto InteractableIt = RegisteredInteractables.CreateConstIterator(); InteractableIt; ++InteractableIt)
	{
		UTunaSweeperInteractableComponent* Interactable = InteractableIt->Get();
		if (!IsValid(Interactable) || Interactable->GetOwner() != Owner || !CanOfferInteraction(Interactable))
		{
			continue;
		}

		if (bRequireInteractionDistance && (!PlayerPawn || !Interactable->CanReachFrom(PlayerPawn)))
		{
			continue;
		}

		OutInteractables.Add(Interactable);
	}

	TunaSweeperInteractionQuestEvents::SortInteractablesForDisplay(OutInteractables);
}

UTunaSweeperInteractableComponent* UTunaSweeperInteractionSubsystem::ResolveMarkerInteractableForOwner(
	const AActor* Owner) const
{
	TArray<UTunaSweeperInteractableComponent*> OwnerInteractables;
	GatherCandidateInteractablesForOwner(Owner, nullptr, false, OwnerInteractables);
	return OwnerInteractables.Num() > 0 ? OwnerInteractables[0] : nullptr;
}

int32 UTunaSweeperInteractionSubsystem::FindInteractableIndex(
	const TArray<UTunaSweeperInteractableComponent*>& Interactables,
	const UTunaSweeperInteractableComponent* Interactable) const
{
	for (int32 Index = 0; Index < Interactables.Num(); ++Index)
	{
		if (Interactables[Index] == Interactable)
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

bool UTunaSweeperInteractionSubsystem::HandlePickupItemInteraction(UTunaSweeperInteractableComponent* Interactable)
{
	ATunaSweeperPickupItemActor* PickupItemActor = Interactable
		? Cast<ATunaSweeperPickupItemActor>(Interactable->GetOwner())
		: nullptr;
	if (!PickupItemActor)
	{
		return false;
	}

	const FString ItemName = PickupItemActor->GetItemDisplayName().ToString();
	UTunaSweeperGameInstance* TunaGameInstance = GetWorld() ? GetWorld()->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
	if (!TunaGameInstance || !TunaGameInstance->AddItemToPreferredAvailableSlot(PickupItemActor->GetItemId(), PickupItemActor->GetQuantity()))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				FString::Printf(TEXT("[Interaction] Inventory full: %s"), *ItemName));
		}
		return false;
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			2.0f,
			FColor::Green,
			FString::Printf(TEXT("[Interaction] Acquired: %s"), *ItemName));
	}

	if (PickupItemActor->ShouldDestroyOnPickup())
	{
		PickupItemActor->Destroy();
	}

	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleItemSpawnInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperCrowbarWallRackActor* CrowbarWallRackActor = Interactable
		? Cast<ATunaSweeperCrowbarWallRackActor>(Interactable->GetOwner())
		: nullptr;
	if (CrowbarWallRackActor)
	{
		return CrowbarWallRackActor->SupplyCrowbar(InstigatorPawn);
	}

	ATunaSweeperDebugRifleSupplyActor* DebugSupplyActor = Interactable
		? Cast<ATunaSweeperDebugRifleSupplyActor>(Interactable->GetOwner())
		: nullptr;
	if (DebugSupplyActor)
	{
		return DebugSupplyActor->SupplyRifleAndAmmo(InstigatorPawn);
	}

	ATunaSweeperItemSpawnInteractableActor* ItemSpawnActor = Interactable
		? Cast<ATunaSweeperItemSpawnInteractableActor>(Interactable->GetOwner())
		: nullptr;
	return ItemSpawnActor && ItemSpawnActor->SpawnRandomPickupItem(InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleLootContainerOpenInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperLootContainerActor* LootContainerActor = Interactable
		? Cast<ATunaSweeperLootContainerActor>(Interactable->GetOwner())
		: nullptr;
	if (!LootContainerActor || !InstigatorPawn)
	{
		return false;
	}

	FTunaSweeperLootContainerInstance ContainerInstance;
	UTunaSweeperGameInstance* TunaGameInstance = GetWorld() ? GetWorld()->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
	if (!LootContainerActor->OpenRuntimeContainer(TunaGameInstance, ContainerInstance))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	LootContainerActor->PlayOpenAnimation();
	TunaPlayerController->OpenLootContainerPanel(ContainerInstance);
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleLootContainerSpawnInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperLootContainerSpawnInteractableActor* SpawnActor = Interactable
		? Cast<ATunaSweeperLootContainerSpawnInteractableActor>(Interactable->GetOwner())
		: nullptr;
	return SpawnActor && SpawnActor->SpawnRandomLootContainer(InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleLevelTravelInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperLevelTravelInteractableActor* LevelTravelActor = Interactable
		? Cast<ATunaSweeperLevelTravelInteractableActor>(Interactable->GetOwner())
		: nullptr;
	return LevelTravelActor && LevelTravelActor->TravelToTargetLevel(InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleQuestInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	AActor* QuestOwner = Interactable ? Interactable->GetOwner() : nullptr;
	if (!QuestOwner || !InstigatorPawn)
	{
		return false;
	}
	// A departing field machine only says goodbye; never route later provider quests here.
	if (auto* Vending = Cast<ATunaSweeperQuestVendingActor>(QuestOwner); Vending && Vending->IsAwaitingDeparture())
		return Vending->ShowDepartureDialogue();

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	const FName ProviderId = TunaSweeperInteractionQuestEvents::ResolveQuestProviderIdForActor(QuestOwner);
	if (auto* Game = GetWorld()->GetGameInstance<UTunaSweeperGameInstance>())
	{
		if (auto* Quests = Game->GetSubsystem<UTunaSweeperQuestSubsystem>())
		{
			int32 SubmittedQuest = 0;
			// Opening an NPC panel must not consume delivery items or claim rewards.
			if (Quests->TryGetItemSubmissionQuestForProvider(ProviderId, SubmittedQuest))
			{
				TunaPlayerController->OpenQuestPanel(SubmittedQuest, ProviderId);
				return true;
			}
		}
	}
	if (Cast<ATunaSweeperMoleCompanionActor>(QuestOwner))
	{
		if (TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()) &&
			TunaPlayerController->StartScenarioForTrigger(TEXT("interaction.mole"), false)) return true;
	}

	const int32 ResolvedQuestId = TunaSweeperInteractionQuestEvents::ResolveQuestIdForActor(QuestOwner);
	if ((ResolvedQuestId <= 0))
	{
		return false;
	}

	TunaPlayerController->OpenQuestPanel(ResolvedQuestId, ProviderId);
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleSelfDestructInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperSelfDestructInteractableActor* SelfDestructActor = Interactable
		? Cast<ATunaSweeperSelfDestructInteractableActor>(Interactable->GetOwner())
		: nullptr;
	return SelfDestructActor && SelfDestructActor->StartSelfDestruct(InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleWorldProgressInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	AActor* ProgressOwner = Interactable ? Interactable->GetOwner() : nullptr;
	if (!ProgressOwner || !InstigatorPawn)
	{
		return false;
	}

	if (ATunaSweeperWorldProgressActor* ProgressActor = Cast<ATunaSweeperWorldProgressActor>(ProgressOwner))
	{
		return ProgressActor->RepairUsingAvailableRequiredItems(true);
	}
	if (auto* Warehouse = Cast<ATunaSweeperFoodWarehouseActor>(ProgressOwner)) return Warehouse->TakeFood();
	if (auto* ATV = Cast<ATunaSweeperATVActor>(ProgressOwner)) return ATV->Refuel(InstigatorPawn);
	if (auto* Parcel = Cast<ATunaSweeperParcelContainerActor>(ProgressOwner)) return Parcel->PickUp(InstigatorPawn);
	if (auto* Delivery = Cast<ATunaSweeperDeliveryDestinationActor>(ProgressOwner)) return Delivery->Deliver(InstigatorPawn);
	if (auto* Passage = Cast<ATunaSweeperRegionLinkActor>(ProgressOwner)) return Passage->RepairPassageFromInteraction(InstigatorPawn);
	if (auto* EthanolFacility = Cast<ATunaSweeperEthanolFacilityActor>(ProgressOwner); EthanolFacility && EthanolFacility->IsRepaired())
		return EthanolFacility->Produce(InstigatorPawn, true);
	if (auto* PowerFacility = Cast<ATunaSweeperPowerFacilityActor>(ProgressOwner)) return PowerFacility->Repair(true);
	if (auto* Rockfall = Cast<ATunaSweeperRockfallBarrierActor>(ProgressOwner)) return Rockfall->ArmExplosive(true);

	if (ATunaSweeperBlockedIntakeScreenActor* IntakeScreenActor = Cast<ATunaSweeperBlockedIntakeScreenActor>(ProgressOwner))
	{
		return IntakeScreenActor->Interact(true);
	}

	return false;
}

bool UTunaSweeperInteractionSubsystem::HandlePersistentDoorInteraction(UTunaSweeperInteractableComponent* Interactable)
{
	ATunaSweeperPersistentDoorActor* DoorActor = Interactable
		? Cast<ATunaSweeperPersistentDoorActor>(Interactable->GetOwner())
		: nullptr;
	return DoorActor && DoorActor->OpenDoor(true);
}

bool UTunaSweeperInteractionSubsystem::HandleDoorOpenInteraction(UTunaSweeperInteractableComponent* Interactable)
{
	ATunaSweeperDoorActor* DoorActor = Interactable
		? Cast<ATunaSweeperDoorActor>(Interactable->GetOwner())
		: nullptr;
	return DoorActor && DoorActor->ToggleDoor();
}

bool UTunaSweeperInteractionSubsystem::HandleWarpPointInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperWarpPointActor* WarpPointActor = Interactable
		? Cast<ATunaSweeperWarpPointActor>(Interactable->GetOwner())
		: nullptr;
	return WarpPointActor && WarpPointActor->WarpInstigator(InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleMemoInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperMemoAnchor* MemoActor = Interactable
		? Cast<ATunaSweeperMemoAnchor>(Interactable->GetOwner())
		: nullptr;
	if (!MemoActor || !InstigatorPawn)
	{
		return false;
	}

	const int32 MemoId = MemoActor->GetMemoId();
	if (!MemoActor->CollectMemo()) return false;

	if (ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController()))
	{
		TunaPlayerController->OpenMemoPanel(MemoId);
	}

	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleHousingManagementInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperHousingManagementActor* ManagementActor = Interactable
		? Cast<ATunaSweeperHousingManagementActor>(Interactable->GetOwner())
		: nullptr;
	if (!ManagementActor || !InstigatorPawn)
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	return TunaPlayerController && TunaPlayerController->OpenHousingMode();
}

bool UTunaSweeperInteractionSubsystem::HandleStorageOpenInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperStorageActor* StorageActor = Interactable
		? Cast<ATunaSweeperStorageActor>(Interactable->GetOwner())
		: nullptr;
	if (!StorageActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	TunaPlayerController->OpenStoragePanel();
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleShopOpenInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperShopActor* ShopActor = Interactable
		? Cast<ATunaSweeperShopActor>(Interactable->GetOwner())
		: nullptr;
	if (!ShopActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	if (const auto* Vending = Cast<ATunaSweeperQuestVendingActor>(ShopActor);
		Vending && !Vending->IsShopAvailable()) return false;

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	TunaPlayerController->OpenShopPanel(ShopActor->GetShopId());
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleWorkbenchOpenInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	return HandleWorkbenchCraftInteraction(Interactable, InstigatorPawn);
}

bool UTunaSweeperInteractionSubsystem::HandleWorkbenchCraftInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperWorkbenchActor* WorkbenchActor = Interactable
		? Cast<ATunaSweeperWorkbenchActor>(Interactable->GetOwner())
		: nullptr;
	if (!WorkbenchActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	TunaPlayerController->OpenWorkbenchCraftPanel(WorkbenchActor->GetWorkbenchId());
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleWorkbenchDismantleInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperWorkbenchActor* WorkbenchActor = Interactable
		? Cast<ATunaSweeperWorkbenchActor>(Interactable->GetOwner())
		: nullptr;
	if (!WorkbenchActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	TunaPlayerController->OpenWorkbenchDismantlePanel(WorkbenchActor->GetWorkbenchId());
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleWorkbenchBlueprintRegisterInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperWorkbenchActor* WorkbenchActor = Interactable
		? Cast<ATunaSweeperWorkbenchActor>(Interactable->GetOwner())
		: nullptr;
	if (!WorkbenchActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	if (!TunaPlayerController)
	{
		return false;
	}

	TunaPlayerController->OpenWorkbenchBlueprintRegisterPanel(WorkbenchActor->GetWorkbenchId());
	return true;
}

bool UTunaSweeperInteractionSubsystem::HandleDifficultyAdjustmentInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ADifficultyCandlestickActor* Candlestick = Interactable
		? Cast<ADifficultyCandlestickActor>(Interactable->GetOwner())
		: nullptr;
	if (!Candlestick || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	return TunaPlayerController && TunaPlayerController->OpenDifficultyAdjustmentPanel();
}

bool UTunaSweeperInteractionSubsystem::HandleWardrobeOpenInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	ATunaSweeperWardrobeActor* Wardrobe = Interactable
		? Cast<ATunaSweeperWardrobeActor>(Interactable->GetOwner()) : nullptr;
	ATunaSweeperPlayerController* Controller = InstigatorPawn
		? Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController()) : nullptr;
	return Wardrobe && Controller && Controller->OpenWardrobePanel(Wardrobe);
}

bool UTunaSweeperInteractionSubsystem::HandleResearchInteraction(
	UTunaSweeperInteractableComponent* Interactable,
	APawn* InstigatorPawn)
{
	const ATunaSweeperResearchStationActor* ResearchStationActor = Interactable
		? Cast<ATunaSweeperResearchStationActor>(Interactable->GetOwner())
		: nullptr;
	if (!ResearchStationActor || !InstigatorPawn || !TunaSweeperInteractionQuestEvents::IsBunkerMap(GetWorld()))
	{
		return false;
	}

	ATunaSweeperPlayerController* TunaPlayerController = Cast<ATunaSweeperPlayerController>(InstigatorPawn->GetController());
	return TunaPlayerController && TunaPlayerController->OpenResearchPanel();
}

void UTunaSweeperInteractionSubsystem::RefreshFocusedInteractable()
{
	UWorld* World = GetWorld();
	const APawn* PlayerPawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!PlayerPawn)
	{
		FocusedInteractable.Reset();
		FocusedInteractionOwner.Reset();
		FocusedInteractionIndex = 0;
		return;
	}

	AActor* ClosestOwner = nullptr;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();

	for (auto InteractableIt = RegisteredInteractables.CreateIterator(); InteractableIt; ++InteractableIt)
	{
		UTunaSweeperInteractableComponent* Interactable = InteractableIt->Get();
		if (!IsValid(Interactable))
		{
			InteractableIt.RemoveCurrent();
			continue;
		}

		if (!CanOfferInteraction(Interactable) || !Interactable->CanReachFrom(PlayerPawn))
		{
			continue;
		}

		const float DistanceSquared = Interactable->GetSquaredDistance2DTo(PlayerPawn);
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestOwner = Interactable->GetOwner();
		}
	}

	if (!ClosestOwner)
	{
		FocusedInteractable.Reset();
		FocusedInteractionOwner.Reset();
		FocusedInteractionIndex = 0;
		return;
	}

	TArray<UTunaSweeperInteractableComponent*> OwnerInteractables;
	GatherCandidateInteractablesForOwner(ClosestOwner, PlayerPawn, true, OwnerInteractables);
	if (OwnerInteractables.Num() == 0)
	{
		FocusedInteractable.Reset();
		FocusedInteractionOwner.Reset();
		FocusedInteractionIndex = 0;
		return;
	}

	if (FocusedInteractionOwner.Get() != ClosestOwner)
	{
		FocusedInteractionOwner = ClosestOwner;
		FocusedInteractionIndex = 0;
	}
	else
	{
		const int32 ExistingFocusedIndex = FindInteractableIndex(OwnerInteractables, FocusedInteractable.Get());
		if (ExistingFocusedIndex != INDEX_NONE)
		{
			FocusedInteractionIndex = ExistingFocusedIndex;
		}
		else
		{
			FocusedInteractionIndex = FMath::Clamp(FocusedInteractionIndex, 0, OwnerInteractables.Num() - 1);
		}
	}

	FocusedInteractionIndex = FMath::Clamp(FocusedInteractionIndex, 0, OwnerInteractables.Num() - 1);
	FocusedInteractable = OwnerInteractables[FocusedInteractionIndex];
}
