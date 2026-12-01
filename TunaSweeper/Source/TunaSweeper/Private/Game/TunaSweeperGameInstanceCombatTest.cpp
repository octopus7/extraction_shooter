#include "TunaSweeperGameInstanceShared.h"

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
};

void UTunaSweeperGameInstance::BeginCombatTestSession(bool bStartUnarmed)
{
	if (IsCombatTestSession()) return;
	EnsureInventoryStateInitialized();
	auto Backup = MakeShared<FCombatTestInventoryBackup>();
	Backup->bStartUnarmed = bStartUnarmed;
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
	if (CombatTestInventoryBackup->bStartUnarmed)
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

void UTunaSweeperGameInstance::EndCombatTestSession()
{
	if (!IsCombatTestSession()) return;
	const auto Backup = CombatTestInventoryBackup;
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
