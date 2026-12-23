#include "Settings/TunaSweeperBuildFlavor.h"
#include "Settings/TunaSweeperRaidLevels.h"
#include "TunaSweeperGameInstanceShared.h"
#include <tuple>

void UTunaSweeperGameInstance::SelectItemSlot(const FTunaSweeperItemSlotReference& SlotReference)
{
	EnsureInventoryStateInitialized();

	FTunaSweeperItemInstance ItemInstance;
	if (!TryGetSlotItemInstance(SlotReference, ItemInstance))
	{
		ClearSelectedItemSelection();
		return;
	}

	SelectedItemSlotReference = SlotReference;
	RefreshSelectedWeaponAttachmentSlots();
	OnSelectedInventoryItemChanged.Broadcast();
}

void UTunaSweeperGameInstance::ClearSelectedItemSelection()
{
	const bool bHadSelection = SelectedItemSlotReference.IsValid() ||
		SelectedWeaponAttachmentSlotTags.Num() > 0 ||
		SelectedWeaponAttachmentSlots.Num() > 0;
	SelectedItemSlotReference = FTunaSweeperItemSlotReference();
	SelectedWeaponAttachmentSlotTags.Reset();
	SelectedWeaponAttachmentSlots.Reset();

	if (bHadSelection)
	{
		OnSelectedInventoryItemChanged.Broadcast();
	}
}

void UTunaSweeperGameInstance::SetHoveredItemSlot(const FTunaSweeperItemSlotReference& SlotReference)
{
	HoveredItemSlotReference = SlotReference.IsValid()
		? SlotReference
		: FTunaSweeperItemSlotReference();
}

void UTunaSweeperGameInstance::ClearHoveredItemSlot(const FTunaSweeperItemSlotReference& SlotReference)
{
	if (!SlotReference.IsValid() ||
		(HoveredItemSlotReference.Source == SlotReference.Source &&
			HoveredItemSlotReference.SlotIndex == SlotReference.SlotIndex))
	{
		ClearHoveredItemSlot();
	}
}

void UTunaSweeperGameInstance::ClearHoveredItemSlot()
{
	HoveredItemSlotReference = FTunaSweeperItemSlotReference();
}

void UTunaSweeperGameInstance::SetActiveLootContainerInstance(
	const FTunaSweeperLootContainerInstance& InContainerInstance,
	UObject* InOwner)
{
	EnsureInventoryStateInitialized();

	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerDisplayName = InContainerInstance.DisplayName;
	ActiveLootContainerCapacity = FMath::Max(0, InContainerInstance.Capacity);
	ActiveLootContainerOwner = InOwner;
	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerSlots.Reset();
	EnsureSlotArraySize(ActiveLootContainerSlots, ActiveLootContainerCapacity);

	for (int32 SlotIndex = 0; SlotIndex < ActiveLootContainerCapacity && InContainerInstance.Items.IsValidIndex(SlotIndex); ++SlotIndex)
	{
		const FTunaSweeperItemStack& ItemStack = InContainerInstance.Items[SlotIndex];
		if (ItemStack.ItemId == INDEX_NONE || ItemStack.Quantity <= 0)
		{
			continue;
		}

		ActiveLootContainerSlots[SlotIndex].ItemUid = CreateItemInstance(ItemStack.ItemId, ItemStack.Quantity);
	}

	bHasActiveLootContainer = true;
	BroadcastInventoryStateChanged();
}

void UTunaSweeperGameInstance::SetActiveLootContainerRuntimeSlots(
	const FTunaSweeperLootContainerInstance& InContainerInstance,
	const TArray<FTunaSweeperInventorySlot>& InRuntimeSlots,
	UObject* InOwner)
{
	EnsureInventoryStateInitialized();

	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerDisplayName = InContainerInstance.DisplayName;
	ActiveLootContainerCapacity = FMath::Max(0, InContainerInstance.Capacity);
	ActiveLootContainerOwner = InOwner;
	ActiveLootContainerSlots = InRuntimeSlots;
	EnsureSlotArraySize(ActiveLootContainerSlots, ActiveLootContainerCapacity);
	RemoveInvalidSlotReferences(ActiveLootContainerSlots);

	bHasActiveLootContainer = true;
	BroadcastInventoryStateChanged();
}

FGuid UTunaSweeperGameInstance::CreateItemInstanceFromTemplate(const FTunaSweeperItemInstance& ItemInstanceTemplate)
{
	EnsureInventoryStateInitialized();

	if (ItemInstanceTemplate.ItemId == INDEX_NONE || ItemInstanceTemplate.Quantity <= 0)
	{
		return FGuid();
	}

	FTunaSweeperItemInstance ItemInstance = ItemInstanceTemplate;
	TunaSweeperInventory::NormalizeLoadedAmmoPersistenceFields(ItemInstance);
	ItemInstance.Uid = FGuid::NewGuid();
	ItemInstance.Quantity = FMath::Max(1, ItemInstance.Quantity);
	ItemInstance.LoadedAmmoCount = FMath::Max(0, ItemInstance.LoadedAmmoCount);
	ItemInstance.LootLoadedAmmoSourceCount = FMath::Max(0, ItemInstance.LootLoadedAmmoSourceCount);
	ItemInstance.LootLoadedAmmoDeductedCount = FMath::Max(0, ItemInstance.LootLoadedAmmoDeductedCount);
	ItemInstance.LootLoadedAmmoDeductionRatio = FMath::Clamp(ItemInstance.LootLoadedAmmoDeductionRatio, 0.0f, 1.0f);
	ItemInstance.LootLoadedAmmoFlatDeduction = FMath::Max(0, ItemInstance.LootLoadedAmmoFlatDeduction);
	ItemInstancesByUid.Add(ItemInstance.Uid, ItemInstance);
	return ItemInstance.Uid;
}

void UTunaSweeperGameInstance::NotifyActiveLootContainerUiClosed()
{
	if (bHasActiveLootContainer)
	{
		OnActiveLootContainerUiClosed.Broadcast();
		if (bActiveLootContainerIsRaidStorage) CloseRaidStorage(ActiveLootContainerOwner.Get());
		else
		{
			// The chest captured its contents during the broadcast. Invalidate the UI copy
			// so a hover or drag left over during the hide animation cannot take items.
			ClearHoveredItemSlot();
			ActiveLootContainerSlots.Reset();
			ActiveLootContainerOwner.Reset();
			ActiveLootContainerDisplayName = FText::GetEmpty();
			ActiveLootContainerCapacity = 0;
			bHasActiveLootContainer = false;
		}
	}
}

void UTunaSweeperGameInstance::SaveGameState()
{
	EnsureInventoryStateInitialized();
	const EUsableQuickSlotSaveMode SaveMode = bPendingBunkerItemStateSave
		? EUsableQuickSlotSaveMode::PersistRuntime
		: EUsableQuickSlotSaveMode::PreserveExisting;
	if (SaveGameStateInternal(SaveMode))
	{
		bPendingBunkerItemStateSave = false;
	}
}

void UTunaSweeperGameInstance::MarkBunkerItemStateSavePending()
{
	if (IsCurrentWorldBunkerMap())
	{
		bPendingBunkerItemStateSave = true;
	}
}

bool UTunaSweeperGameInstance::FlushPendingBunkerItemStateSave()
{
	if (!bPendingBunkerItemStateSave)
	{
		return false;
	}

	EnsureInventoryStateInitialized();
	if (!SaveGameStateInternal(EUsableQuickSlotSaveMode::PersistRuntime))
	{
		return false;
	}

	bPendingBunkerItemStateSave = false;
	return true;
}

void UTunaSweeperGameInstance::MarkItemStateMutationForSave(bool bSaveImmediatelyOutsideBunker)
{
	if (bActiveLootContainerIsRaidStorage || bPendingRaidStorageSave)
	{
		SynchronizeRaidStorage();
		bPendingRaidStorageSave = true;
		FlushRaidStorageSave();
		return;
	}
	if (IsCurrentWorldBunkerMap())
	{
		bPendingBunkerItemStateSave = true;
		return;
	}

	if (bSaveImmediatelyOutsideBunker)
	{
		SaveGameStateInternal();
	}
}

void UTunaSweeperGameInstance::ClearInventoryAndSave()
{
	ClearInventoryAndSaveInternal();
}

bool UTunaSweeperGameInstance::SaveForGameplayExit(bool bAbandonRaid)
{
	// The editor combat lab owns a temporary loadout and must not write gameplay saves.
	if (IsCombatTestSession()) return true;
	EnsureInventoryStateInitialized();
	if (bAbandonRaid)
	{
		// Do not leave the live raid emptied if the player cancels after a save failure.
		auto State = std::tie(ItemInstancesByUid, EquipmentSlots, AuxiliaryBagSlots, UsableQuickSlots,
			PlayerInventorySlots, StorageSlots, ActiveLootContainerSlots, ActiveLootContainerOwner,
			ActiveLootContainerDisplayName, ActiveLootContainerCapacity, bHasActiveLootContainer,
			bActiveLootContainerIsRaidStorage, bPendingRaidStorageSave,
			SelectedItemSlotReference, HoveredItemSlotReference, SelectedWeaponAttachmentSlotTags,
			SelectedWeaponAttachmentSlots, PendingRaidExperiencePoints, RaidStartExperiencePoints,
			bRaidExperienceSessionActive, bHasPendingRaidExperienceAnimationState,
			PendingRaidExperienceAnimationState, bHasPendingBunkerEntryVitals, bPendingBunkerItemStateSave);
		const auto Backup = std::apply([](const auto&... Values) { return std::make_tuple(Values...); }, State);
		if (ClearInventoryAndSaveInternal(false)) return true;
		State = Backup;
		return false;
	}
	const bool bSaved = SaveGameStateInternal(EUsableQuickSlotSaveMode::PersistRuntime);
	if (bSaved) bPendingBunkerItemStateSave = false;
	return bSaved;
}

bool UTunaSweeperGameInstance::ClearInventoryAndSaveInternal(bool bNotifyChanges)
{
	if (IsCombatTestSession())
	{
		ResetCombatTestLoadout();
		return true;
	}
	EnsureInventoryStateInitialized();
	if (bNotifyChanges)
	{
		ClearSelectedItemSelection();
	}
	else
	{
		SelectedItemSlotReference = FTunaSweeperItemSlotReference();
		SelectedWeaponAttachmentSlotTags.Reset();
		SelectedWeaponAttachmentSlots.Reset();
	}
	ClearHoveredItemSlot();

	TSet<FGuid> StorageItemUids;
	CollectItemUidsFromSlots(StorageSlots, StorageItemUids);
	CollectItemUidsFromSlots(RaidStorageSlots, StorageItemUids);
	TMap<FGuid, FTunaSweeperItemInstance> PreservedStorageItemInstances;
	for (const FGuid& StorageItemUid : StorageItemUids)
	{
		if (const FTunaSweeperItemInstance* StorageItemInstance = ItemInstancesByUid.Find(StorageItemUid))
		{
			PreservedStorageItemInstances.Add(StorageItemUid, *StorageItemInstance);
		}
	}
	ItemInstancesByUid = MoveTemp(PreservedStorageItemInstances);

	ResetPlayerSlotArrays();
	UsableQuickSlots.Reset();
	EnsureSlotArraySize(UsableQuickSlots, TunaSweeperInventory::UsableQuickSlotCount);
	RemoveInvalidSlotReferences(StorageSlots);
	EnsureSlotArraySize(StorageSlots, StorageSlotCapacity);
	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerSlots.Reset();
	ActiveLootContainerOwner.Reset();
	ActiveLootContainerDisplayName = FText::GetEmpty();
	ActiveLootContainerCapacity = 0;
	bHasActiveLootContainer = false;
	ClearRaidExperienceGain();
	bHasPendingBunkerEntryVitals = false;
	const bool bSaved = SaveGameStateInternal(EUsableQuickSlotSaveMode::Clear);
	if (bSaved)
	{
		bPendingBunkerItemStateSave = false;
	}
	if (bNotifyChanges) BroadcastInventoryStateChanged();
	return bSaved;
}

void UTunaSweeperGameInstance::RemoveVolatileItemsOnBaseArrival(FName ArrivedLevelName)
{
	if (ArrivedLevelName != TunaSweeperBuildFlavor::GetBunkerLevelName() || IsCombatTestSession()) return;
	EnsureInventoryStateInitialized();
	auto* Items = GetSubsystem<UTunaSweeperItemDataSubsystem>();
	if (!Items) return;

	// Only carried items expire. The storage and the outgoing world's loot are not cargo.
	TSet<FGuid> Carried;
	CollectItemUidsFromSlots(PlayerInventorySlots, Carried);
	CollectItemUidsFromSlots(EquipmentSlots, Carried);
	CollectItemUidsFromSlots(AuxiliaryBagSlots, Carried);
	CollectItemUidsFromSlots(UsableQuickSlots, Carried);
	bool bRemoved = false;
	for (const FGuid& Uid : Carried)
	{
		const auto* Item = ItemInstancesByUid.Find(Uid);
		FTunaSweeperItemDefinition Definition;
		if (Item && Items->TryGetItemDefinition(Item->ItemId, Definition) && Definition.IsVolatile())
		{
			ItemInstancesByUid.Remove(Uid);
			bRemoved = true;
		}
	}
	if (!bRemoved) return;
	RemoveInvalidSlotReferences(PlayerInventorySlots);
	RemoveInvalidSlotReferences(EquipmentSlots);
	RemoveInvalidSlotReferences(AuxiliaryBagSlots);
	RemoveInvalidSlotReferences(UsableQuickSlots);
	for (auto& Pair : ItemInstancesByUid)
	{
		for (auto& Attachment : Pair.Value.AttachmentSlots)
			if (!ItemInstancesByUid.Contains(Attachment.Value)) Attachment.Value.Invalidate();
	}
	ClearHoveredItemSlot();
	ClearSelectedItemIfInvalid();
	RefreshSelectedWeaponAttachmentSlots();
	bPendingBunkerItemStateSave = true;
	BroadcastInventoryStateChanged();
	// Persist the sanitized inventory; a failed write stays pending for the next save.
	FlushPendingBunkerItemStateSave();
}

void UTunaSweeperGameInstance::HandleLevelTravelPersistence(FName SourceLevelName, FName TargetLevelName)
{
	// Preserve slot-owned fuel but reject final ticks from the departing world.
	++VehicleFuelSession;
    PendingRegionVitalsDestination = NAME_None;
    if (TunaSweeperBuildFlavor::IsRaidGameplayLevelName(SourceLevelName) && TunaSweeperBuildFlavor::IsRaidGameplayLevelName(TargetLevelName))
    {
        if (auto* Pawn = GetWorld() ? UGameplayStatics::GetPlayerPawn(GetWorld(), 0) : nullptr)
            if (auto* Vitals = Pawn->FindComponentByClass<UTunaSweeperVitalsComponent>())
            {
                const auto& State = Vitals->GetVitalsState();
                PendingRegionVitalsRatios = FVector(State.MaxHealth > 0 ? State.Health / State.MaxHealth : 1,
                    State.MaxFood > 0 ? State.Food / State.MaxFood : 1, State.MaxHydration > 0 ? State.Hydration / State.MaxHydration : 1);
                PendingRegionVitalsDestination = TargetLevelName;
            }
        return;
    }
	if (IsRaidToBunkerTravel(SourceLevelName, TargetLevelName))
	{
		EnsureInventoryStateInitialized();
		CaptureBunkerEntryVitalsFromPawn(GetWorld() ? UGameplayStatics::GetPlayerPawn(GetWorld(), 0) : nullptr);
		FTunaSweeperExperienceAnimationState ExperienceAnimationState;
		CommitRaidExperienceGain(ExperienceAnimationState);
		if (SaveGameStateInternal(EUsableQuickSlotSaveMode::PersistRuntime))
		{
			bPendingBunkerItemStateSave = false;
		}
		return;
	}

	if (IsBunkerToRaidTravel(SourceLevelName, TargetLevelName))
	{
		SaveGameState();
		BeginRaidExperienceSession();
	}
}

void UTunaSweeperGameInstance::CaptureBunkerEntryVitalsFromPawn(APawn* Pawn)
{
	bHasPendingBunkerEntryVitals = false;
	PendingBunkerEntryHealthRatio = 1.0f;
	PendingBunkerEntryFoodRatio = 1.0f;
	PendingBunkerEntryHydrationRatio = 1.0f;

	const UTunaSweeperVitalsComponent* VitalsComponent = Pawn
		? Pawn->FindComponentByClass<UTunaSweeperVitalsComponent>()
		: nullptr;
	if (!VitalsComponent)
	{
		return;
	}

	const FTunaSweeperVitalsState& VitalsState = VitalsComponent->GetVitalsState();
	PendingBunkerEntryHealthRatio = VitalsState.MaxHealth > 0.0f
		? FMath::Clamp(VitalsState.Health / VitalsState.MaxHealth, 0.0f, 1.0f)
		: 1.0f;
	PendingBunkerEntryFoodRatio = VitalsState.MaxFood > 0.0f
		? FMath::Clamp(VitalsState.Food / VitalsState.MaxFood, 0.0f, 1.0f)
		: 1.0f;
	PendingBunkerEntryHydrationRatio = VitalsState.MaxHydration > 0.0f
		? FMath::Clamp(VitalsState.Hydration / VitalsState.MaxHydration, 0.0f, 1.0f)
		: 1.0f;
	bHasPendingBunkerEntryVitals = true;
}

bool UTunaSweeperGameInstance::ConsumePendingBunkerEntryVitals(UTunaSweeperVitalsComponent* VitalsComponent)
{
	if (!bHasPendingBunkerEntryVitals || !VitalsComponent)
	{
		return false;
	}

	FTunaSweeperVitalsState BunkerEntryVitals = VitalsComponent->GetVitalsState();
	BunkerEntryVitals.Normalize();
	BunkerEntryVitals.Health = BunkerEntryVitals.MaxHealth * FMath::Clamp(PendingBunkerEntryHealthRatio, 0.0f, 1.0f);
	BunkerEntryVitals.Food = BunkerEntryVitals.MaxFood * FMath::Max(0.5f, FMath::Clamp(PendingBunkerEntryFoodRatio, 0.0f, 1.0f));
	BunkerEntryVitals.Hydration = BunkerEntryVitals.MaxHydration * FMath::Max(
		0.5f,
		FMath::Clamp(PendingBunkerEntryHydrationRatio, 0.0f, 1.0f));
	BunkerEntryVitals.Normalize();
	VitalsComponent->SetVitalsState(BunkerEntryVitals);

	bHasPendingBunkerEntryVitals = false;
	PendingBunkerEntryHealthRatio = 1.0f;
	PendingBunkerEntryFoodRatio = 1.0f;
	PendingBunkerEntryHydrationRatio = 1.0f;
	return true;
}


void UTunaSweeperGameInstance::ConsumePendingRegionVitals(UTunaSweeperVitalsComponent* Vitals)
{
    if (!Vitals || PendingRegionVitalsDestination.IsNone() || !GetWorld()) return;
    const FName Current(*UGameplayStatics::GetCurrentLevelName(GetWorld(), true));
    if (TunaSweeperRaidLevels::SameLevel(Current, PendingRegionVitalsDestination))
    {
        auto State = Vitals->GetVitalsState();
        State.Health = State.MaxHealth * FMath::Clamp(PendingRegionVitalsRatios.X, 0.0, 1.0);
        State.Food = State.MaxFood * FMath::Clamp(PendingRegionVitalsRatios.Y, 0.0, 1.0);
        State.Hydration = State.MaxHydration * FMath::Clamp(PendingRegionVitalsRatios.Z, 0.0, 1.0);
        Vitals->SetVitalsState(State);
    }
    PendingRegionVitalsDestination = NAME_None;
}
