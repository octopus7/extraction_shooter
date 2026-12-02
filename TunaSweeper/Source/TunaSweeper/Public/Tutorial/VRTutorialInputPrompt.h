#pragma once

#include "InputCoreTypes.h"
#include "Inventory/TunaSweeperInventoryTypes.h"

class UTunaSweeperInteractableComponent;

enum class EVRTutorialInputKind : uint8
{
	None, Interact, SelectWeapon, AmmoSelect, Reload, Aim, Fire, UseQuickSlot, Sprint, DragToQuickSlot
};

struct FVRTutorialInputPrompt
{
	EVRTutorialInputKind Kind = EVRTutorialInputKind::None;
	TArray<FKey> Keys;
	FTunaSweeperItemSlotReference Source;
	FTunaSweeperItemSlotReference Target;
	TWeakObjectPtr<UTunaSweeperInteractableComponent> Interactable;
	// Before the player chooses combat or sprinting, the hint leaves the route open.
	bool bRequired = true;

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
