#include "TunaSweeperGameInstanceShared.h"
#include "Settings/TunaSweeperGameUserSettings.h"

struct UTunaSweeperGameInstance::FCombatTestInventoryBackup
{
	TMap<FGuid, FTunaSweeperItemInstance> Items;
	TArray<FTunaSweeperInventorySlot> Inventory, Equipment, Auxiliary, Quick, Storage, RaidStorage;
	TSet<int32> AcquiredItems;
	int32 WeaponSlot = 1;
	bool bMeleeSelected = false;
	bool bHasSelection = false;
	bool bPendingSave = false;
	bool bPendingRaidStorageSave = false;
	int64 TotalExperience = 0;
	int64 RaidStartExperience = 0;
	int64 PendingExperience = 0;
	FTunaSweeperExperienceAnimationState ExperienceAnimation;
	bool bRaidSession = false;
	bool bPendingAnimation = false;
	bool bStartUnarmed = false;
	bool bTentacleTest = false;
	bool bVRTutorialSlotReplaced = false;
};

void UTunaSweeperGameInstance::BeginCombatTestSession(bool bStartUnarmed, bool bTentacleTest)
{
	if (IsCombatTestSession()) return;
	EnsureInventoryStateInitialized();
	auto Backup = MakeShared<FCombatTestInventoryBackup>();
	Backup->bStartUnarmed = bStartUnarmed;
	Backup->bTentacleTest = bTentacleTest;
	Backup->Items = ItemInstancesByUid;
	Backup->Inventory = PlayerInventorySlots;
	Backup->Equipment = EquipmentSlots;
	Backup->Auxiliary = AuxiliaryBagSlots;
	Backup->Quick = UsableQuickSlots;
	Backup->Storage = StorageSlots;
	Backup->RaidStorage = RaidStorageSlots;
	Backup->AcquiredItems = EverAcquiredItemIds;
	Backup->WeaponSlot = RuntimeSelectedWeaponSlotNumber;
	Backup->bMeleeSelected = bRuntimeSelectedMeleeWeapon;
	Backup->bHasSelection = bHasRuntimeSelectedWeaponSelection;
	Backup->bPendingSave = bPendingBunkerItemStateSave;
	Backup->bPendingRaidStorageSave = bPendingRaidStorageSave;
	Backup->TotalExperience = TotalExperiencePoints;
	Backup->RaidStartExperience = RaidStartExperiencePoints;
	Backup->PendingExperience = PendingRaidExperiencePoints;
	Backup->ExperienceAnimation = PendingRaidExperienceAnimationState;
	Backup->bRaidSession = bRaidExperienceSessionActive;
	Backup->bPendingAnimation = bHasPendingRaidExperienceAnimationState;
	CombatTestInventoryBackup = Backup;
	ResetCombatTestLoadout();
}

void UTunaSweeperGameInstance::ResetCombatTestLoadout()
{
	if (!IsCombatTestSession()) return;
	ClearSelectedItemSelection();
	ClearHoveredItemSlot();
	ItemInstancesByUid.Reset();
	ResetPlayerSlotArrays();
	StorageSlots.Reset();
	RaidStorageSlots.Reset();
	RaidStorageSlots.SetNum(RaidStorageCapacity);
	EnsureSlotArraySize(StorageSlots, StorageSlotCapacity);
	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerSlots.Reset();
	ActiveLootContainerOwner.Reset();
	bHasActiveLootContainer = false;
	bPendingBunkerItemStateSave = false;
	bPendingRaidStorageSave = false;
	if (CombatTestInventoryBackup->bTentacleTest)
	{
		FString Json;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Data/TentacleTestLoadout.json");
		if (!FFileHelper::LoadFileToString(Json, *Path) || !ApplyStartingLoadoutJson(Json))
			UE_LOG(LogTunaSweeperGameInstance, Error, TEXT("Invalid tentacle test loadout: %s"), *Path);
	}
	else if (CombatTestInventoryBackup->bStartUnarmed)
	{
		RuntimeSelectedWeaponSlotNumber = 1;
		bRuntimeSelectedMeleeWeapon = false;
		bHasRuntimeSelectedWeaponSelection = true;
	}
	else
	{
		if (!InitializeDemoStartingLoadout())
			UE_LOG(LogTunaSweeperGameInstance, Error, TEXT("Boss lab could not initialize rifle and ammunition."));
		GrantCombatTestReserveAmmo();
	}
	BroadcastInventoryStateChanged();
}

void UTunaSweeperGameInstance::GrantCombatTestReserveAmmo()
{
	TSet<int32> SuppliedAmmoIds;
	for (int32 SlotNumber = 1; SlotNumber <= TunaSweeperInventory::WeaponEquipmentSlotCount; ++SlotNumber)
	{
		FTunaSweeperItemInstance Weapon;
		FTunaSweeperItemDefinition Definition;
		if (TryGetEquipmentWeaponSlotItem(SlotNumber, Weapon, Definition) &&
			Weapon.LoadedAmmoItemId != INDEX_NONE && !SuppliedAmmoIds.Contains(Weapon.LoadedAmmoItemId))
		{
			SuppliedAmmoIds.Add(Weapon.LoadedAmmoItemId);
			AddItemToFirstAvailableInventorySlot(Weapon.LoadedAmmoItemId, 300);
		}
	}
}

struct UTunaSweeperGameInstance::FVRTutorialExtractedLoadout
{
	TMap<FGuid, FTunaSweeperItemInstance> Items;
	TArray<FTunaSweeperInventorySlot> Inventory, Equipment, Auxiliary, Quick;
	int32 WeaponSlot = 1;
	bool bMeleeSelected = false;
	bool bHasSelection = false;
};

void UTunaSweeperGameInstance::EndCombatTestSession(bool bReturningFromVRTutorialHatch)
{
	if (!IsCombatTestSession()) return;
	const auto Backup = CombatTestInventoryBackup;
	if (Backup->bVRTutorialSlotReplaced)
	{
		// Slot selection already replaced the real inventory while the facility was open.
		CombatTestInventoryBackup.Reset();
		return;
	}
	if (bReturningFromVRTutorialHatch && Backup->bStartUnarmed &&
		!HasOccupiedInventorySlotsBeyondCapacity(Backup->Inventory, 0) &&
		!HasOccupiedInventorySlotsBeyondCapacity(Backup->Equipment, 0) &&
		!HasOccupiedInventorySlotsBeyondCapacity(Backup->Auxiliary, 0) &&
		!HasOccupiedInventorySlotsBeyondCapacity(Backup->Quick, 0))
	{
		TSet<FGuid> Carried;
		CollectItemUidsFromSlots(PlayerInventorySlots, Carried);
		CollectItemUidsFromSlots(EquipmentSlots, Carried);
		CollectItemUidsFromSlots(AuxiliaryBagSlots, Carried);
		CollectItemUidsFromSlots(UsableQuickSlots, Carried);
		if (!Carried.IsEmpty())
		{
			auto Loadout = MakeShared<FVRTutorialExtractedLoadout>();
			for (const FGuid& Uid : Carried)
			{
				const FTunaSweeperItemInstance* Item = ItemInstancesByUid.Find(Uid);
				if (!Item || Backup->Items.Contains(Uid)) break;
				Loadout->Items.Add(Uid, *Item);
			}
			if (Loadout->Items.Num() == Carried.Num())
			{
				Loadout->Inventory = MoveTemp(PlayerInventorySlots);
				Loadout->Equipment = MoveTemp(EquipmentSlots);
				Loadout->Auxiliary = MoveTemp(AuxiliaryBagSlots);
				Loadout->Quick = MoveTemp(UsableQuickSlots);
				Loadout->WeaponSlot = RuntimeSelectedWeaponSlotNumber;
				Loadout->bMeleeSelected = bRuntimeSelectedMeleeWeapon;
				Loadout->bHasSelection = bHasRuntimeSelectedWeaponSelection;
				PendingVRTutorialLoadout = MoveTemp(Loadout);
			}
		}
	}
	ItemInstancesByUid = Backup->Items;
	PlayerInventorySlots = Backup->Inventory;
	EquipmentSlots = Backup->Equipment;
	AuxiliaryBagSlots = Backup->Auxiliary;
	UsableQuickSlots = Backup->Quick;
	StorageSlots = Backup->Storage;
	RaidStorageSlots = Backup->RaidStorage;
	EverAcquiredItemIds = Backup->AcquiredItems;
	RuntimeSelectedWeaponSlotNumber = Backup->WeaponSlot;
	bRuntimeSelectedMeleeWeapon = Backup->bMeleeSelected;
	bHasRuntimeSelectedWeaponSelection = Backup->bHasSelection;
	bPendingBunkerItemStateSave = Backup->bPendingSave;
	bPendingRaidStorageSave = Backup->bPendingRaidStorageSave;
	TotalExperiencePoints = Backup->TotalExperience;
	RaidStartExperiencePoints = Backup->RaidStartExperience;
	PendingRaidExperiencePoints = Backup->PendingExperience;
	PendingRaidExperienceAnimationState = Backup->ExperienceAnimation;
	bRaidExperienceSessionActive = Backup->bRaidSession;
	bHasPendingRaidExperienceAnimationState = Backup->bPendingAnimation;
	bActiveLootContainerIsRaidStorage = false;
	ActiveLootContainerSlots.Reset();
	ActiveLootContainerOwner.Reset();
	bHasActiveLootContainer = false;
	ClearSelectedItemSelection();
	ClearHoveredItemSlot();
	// Keep the save guard up while listeners refresh the restored equipment.
	BroadcastInventoryStateChanged();
	CombatTestInventoryBackup.Reset();
}

void UTunaSweeperGameInstance::OnWorldChanged(UWorld* OldWorld, UWorld* NewWorld)
{
	Super::OnWorldChanged(OldWorld, NewWorld);
	if (NewWorld && NewWorld->IsGameWorld())
	{
		if (const auto* Settings = UTunaSweeperGameUserSettings::Get())
		{
			UTunaSweeperGameUserSettings::ApplyMasterVolume(NewWorld, Settings->GetMasterVolumePercent());
		}
	}
	if (NewWorld && PendingVRTutorialLoadout)
	{
		ResolveVRTutorialArrival(FName(*UWorld::RemovePIEPrefix(NewWorld->GetMapName())));
	}
}

void UTunaSweeperGameInstance::InvalidateVRTutorialLoadoutForSlotSelection()
{
	PendingVRTutorialLoadout.Reset();
	if (CombatTestInventoryBackup && CombatTestInventoryBackup->bStartUnarmed)
	{
		CombatTestInventoryBackup->bVRTutorialSlotReplaced = true;
	}
}

void UTunaSweeperGameInstance::ResolveVRTutorialArrival(FName LevelName)
{
	const auto Loadout = MoveTemp(PendingVRTutorialLoadout);
	if (!Loadout || LevelName != TunaSweeperScenario::BunkerMapName) return;

	for (const auto& Entry : Loadout->Items)
	{
		ItemInstancesByUid.Add(Entry.Key, Entry.Value);
		MarkItemEverAcquired(Entry.Value.ItemId);
	}
	// Preserve empty slots and sort locks configured before entering the facility.
	auto ImportSlots = [](TArray<FTunaSweeperInventorySlot>& Destination, const TArray<FTunaSweeperInventorySlot>& Source)
	{
		if (Destination.Num() < Source.Num()) Destination.SetNum(Source.Num());
		for (int32 Index = 0; Index < Source.Num(); ++Index)
		{
			Destination[Index].ItemUid = Source[Index].ItemUid;
			Destination[Index].bSortLocked |= Source[Index].bSortLocked;
		}
	};
	ImportSlots(PlayerInventorySlots, Loadout->Inventory);
	ImportSlots(EquipmentSlots, Loadout->Equipment);
	ImportSlots(AuxiliaryBagSlots, Loadout->Auxiliary);
	ImportSlots(UsableQuickSlots, Loadout->Quick);
	RuntimeSelectedWeaponSlotNumber = Loadout->WeaponSlot;
	bRuntimeSelectedMeleeWeapon = Loadout->bMeleeSelected;
	bHasRuntimeSelectedWeaponSelection = Loadout->bHasSelection;
	bPendingBunkerItemStateSave = true;
	FlushPendingBunkerItemStateSave();
	BroadcastInventoryStateChanged();
}
