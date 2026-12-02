#pragma once

#include "InputCoreTypes.h"
#include "Inventory/TunaSweeperInventoryTypes.h"

class UTunaSweeperInteractableComponent;

enum class EVRTutorialInputKind : uint8
{
	None, Interact, SelectWeapon, AmmoSelect, Reload, HipFire, Aim, Fire, UseQuickSlot, Sprint, DragToQuickSlot
};

struct FVRTutorialInputPrompt
{
	EVRTutorialInputKind Kind = EVRTutorialInputKind::None;
	TArray<FKey> Keys;
	FKey AimKey;
	FKey FireKey;
	FTunaSweeperItemSlotReference Source;
	FTunaSweeperItemSlotReference Target;
	TWeakObjectPtr<UTunaSweeperInteractableComponent> Interactable;
	// Before the player chooses combat or sprinting, the hint leaves the route open.
	bool bRequired = true;

	bool IsCombatPractice() const
	{
		return Kind == EVRTutorialInputKind::HipFire || Kind == EVRTutorialInputKind::Aim || Kind == EVRTutorialInputKind::Fire;
	}

	bool AllowsCombatShot(bool bTriggerPressed, bool bAiming) const
	{
		return bRequired && bTriggerPressed &&
			((Kind == EVRTutorialInputKind::HipFire && !bAiming) || (Kind == EVRTutorialInputKind::Fire && bAiming));
	}

	bool AllowsDragSource(const FTunaSweeperItemSlotReference& Slot) const
	{
		return Kind == EVRTutorialInputKind::DragToQuickSlot && Source.IsValid() &&
			Slot.Source == Source.Source && Slot.SlotIndex == Source.SlotIndex;
	}

	bool AllowsDrop(const FTunaSweeperItemSlotReference& From, const FTunaSweeperItemSlotReference& To) const
	{
		return AllowsDragSource(From) && Target.IsValid() &&
			To.Source == Target.Source && To.SlotIndex == Target.SlotIndex;
	}
};
