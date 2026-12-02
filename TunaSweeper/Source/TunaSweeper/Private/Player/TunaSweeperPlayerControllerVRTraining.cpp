#include "Player/TunaSweeperPlayerController.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputKeyEventArgs.h"
#include "Subsystem/TunaSweeperInteractionSubsystem.h"
#include "Subsystem/TunaSweeperLevelTransitionSubsystem.h"
#include "Tutorial/VRTutorialDirector.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperItemThumbnailSlotWidget.h"

namespace
{
	constexpr int32 TrainingPistol = 1001;
	constexpr int32 TrainingAmmo = 2001;
	constexpr int32 CannedTuna = 3001;
	constexpr int32 FoodCrateContents = 8055;
	// The first two quick-slot actions select weapons. Usable slot zero is action three.
	constexpr int32 WeaponQuickSlotCount = 2;

	bool IsFood(const FTunaSweeperInventorySlot& Slot, UTunaSweeperGameInstance& Game)
	{
		FTunaSweeperItemInstance Item;
		return Slot.ItemUid.IsValid() && Game.TryGetItemInstance(Slot.ItemUid, Item) && Item.ItemId == CannedTuna;
	}
}

void ATunaSweeperPlayerController::InitializeVRTrainingInput()
{
	if (!IsLocalController()) return;
	VRTrainingDirector = AVRTutorialDirector::Find(this);
	if (VRTrainingDirector.IsValid())
		if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
			Game->OnConsumableUsed.AddUObject(this, &ThisClass::OnVRTrainingConsumableUsed);
}

void ATunaSweeperPlayerController::OnVRTrainingConsumableUsed(int32 ItemId, ETunaSweeperItemSlotSource Source)
{
	if (ItemId == CannedTuna && Source == ETunaSweeperItemSlotSource::UsableQuickSlot)
		bVRTrainingUsedFoodQuickSlot = true;
}

void ATunaSweeperPlayerController::TrackVRTrainingLootPanel(const FTunaSweeperLootContainerInstance& Container)
{
	VRTrainingFoodAtCrateOpen = INDEX_NONE;
	if (Container.ContentsId != FoodCrateContents || !VRTrainingDirector.IsValid() || bVRTrainingShowedFoodPanel) return;
	if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
		VRTrainingFoodAtCrateOpen = Game->CountInventoryItemById(CannedTuna);
}

void ATunaSweeperPlayerController::UpdateVRTrainingFoodPanel()
{
	if (VRTrainingFoodAtCrateOpen == INDEX_NONE) return;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!VRTrainingDirector.IsValid() || !Game || !GameHudWidget || GameHudWidget->GetHudMode() != ETunaSweeperHudMode::Inventory ||
		!Game->HasActiveLootContainer() || GameHudWidget->IsInventoryOnlyPanelOpen())
	{
		VRTrainingFoodAtCrateOpen = INDEX_NONE;
		return;
	}
	if (Game->CountInventoryItemById(CannedTuna) > VRTrainingFoodAtCrateOpen)
	{
		// Finish the loot transaction after the drop/transfer handler has returned.
		VRTrainingFoodAtCrateOpen = INDEX_NONE;
		bVRTrainingShowedFoodPanel = true;
		GameHudWidget->ShowInventoryOnlyPanel();
	}
}

TArray<FKey> ATunaSweeperPlayerController::GetMappedActionKeys(const UInputAction* Action) const
{
	const ULocalPlayer* Local = GetLocalPlayer();
	const auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return Input && Action ? Input->QueryKeysMappedToAction(Action) : TArray<FKey>();
}

TArray<FKey> ATunaSweeperPlayerController::GetQuickSlotKeys(int32 SlotNumber) const
{
	return QuickSlotActions.IsValidIndex(SlotNumber - 1) ? GetMappedActionKeys(QuickSlotActions[SlotNumber - 1].Get()) : TArray<FKey>();
}

TArray<FKey> ATunaSweeperPlayerController::GetAmmoSelectKeys() const
{
	const auto* Trainee = GetPawn<ATunaSweeperTopDownCharacter>();
	return Trainee ? GetMappedActionKeys(Trainee->AmmoSelectAction.Get()) : TArray<FKey>();
}

bool ATunaSweeperPlayerController::GetVRTrainingFoodQuickSlot(FTunaSweeperItemSlotReference& OutSlot, TArray<FKey>& OutKeys) const
{
	OutSlot = {};
	OutKeys.Reset();
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!VRTrainingDirector.IsValid() || !Game) return false;
	const auto& Slots = Game->GetUsableQuickSlots();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const int32 ActionIndex = Index + WeaponQuickSlotCount;
		if (!QuickSlotActions.IsValidIndex(ActionIndex) || !IsFood(Slots[Index], *Game)) continue;
		OutKeys = GetQuickSlotKeys(ActionIndex + 1);
		if (OutKeys.IsEmpty()) continue;
		OutSlot.Source = ETunaSweeperItemSlotSource::UsableQuickSlot;
		OutSlot.SlotIndex = Index;
		return true;
	}
	return false;
}

FVRTutorialInputPrompt ATunaSweeperPlayerController::ResolveVRTrainingPrompt(ATunaSweeperTopDownCharacter& Trainee, UTunaSweeperGameInstance& Game)
{
	using EKind = EVRTutorialInputKind;
	FVRTutorialInputPrompt Prompt;
	const int32 Cue = VRTrainingDirector->GetCurrentRadioNumber();
	if (!Cue || !GameHudWidget || Trainee.IsDead() || Trainee.IsMountedInVehicle() || IsPauseMenuOpen() ||
		IsHopperShotActive() || IsDialogueSequenceActive() || IsHousingModeOpen() || GetWorld()->IsPaused() ||
		GetWorld()->bIsTearingDown) return Prompt;
	const auto* Transition = Game.GetSubsystem<UTunaSweeperLevelTransitionSubsystem>();
	if (Transition && Transition->IsTransitionActive()) return Prompt;

	auto SetAction = [this, &Prompt](EKind Kind, const UInputAction* Action)
	{
		Prompt.Keys = GetMappedActionKeys(Action);
		if (!Prompt.Keys.IsEmpty()) Prompt.Kind = Kind;
	};

	const bool bBagOnly = GameHudWidget->IsInventoryOnlyPanelOpen();
	const bool bUiOpen = IsInventoryUiOpen();
	if ((Cue == 7 || Cue == 8) && VRTrainingDirector->IsFoodPracticeArea() && !bVRTrainingUsedFoodQuickSlot &&
		!Trainee.IsUsingItem() && !Trainee.IsRolling() && (bBagOnly || !bUiOpen))
	{
		if (GetVRTrainingFoodQuickSlot(Prompt.Target, Prompt.Keys))
		{
			if (bBagOnly)
			{
				bVRTrainingWaitForBagClose = true;
				VRTrainingSupportingKeys = GetMappedActionKeys(Trainee.InventoryAction.Get());
				// The focused HUD also accepts Tab directly in NativeOnPreviewKeyDown.
				VRTrainingSupportingKeys.AddUnique(EKeys::Tab);
				return {};
			}
			if (Game.CanUseItemInSlot(Prompt.Target, &Trainee)) Prompt.Kind = EKind::UseQuickSlot;
			return Prompt;
		}
		if (!bBagOnly) return Prompt;
		auto HasTuna = [&Game](const FTunaSweeperInventorySlot& Slot) { return IsFood(Slot, Game); };
		Prompt.Source = { ETunaSweeperItemSlotSource::Inventory, Game.GetInventorySlots().IndexOfByPredicate(HasTuna) };
		if (!Prompt.Source.IsValid())
			Prompt.Source = { ETunaSweeperItemSlotSource::AuxiliaryBag, Game.GetAuxiliaryBagSlots().IndexOfByPredicate(HasTuna) };
		if (!Prompt.Source.IsValid()) return Prompt;
		const auto& Slots = Game.GetUsableQuickSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			const int32 ActionIndex = Index + WeaponQuickSlotCount;
			if (Slots[Index].ItemUid.IsValid() || !QuickSlotActions.IsValidIndex(ActionIndex) ||
				GetQuickSlotKeys(ActionIndex + 1).IsEmpty()) continue;
			Prompt.Target.Source = ETunaSweeperItemSlotSource::UsableQuickSlot;
			Prompt.Target.SlotIndex = Index;
			if (!Game.CanMoveItemBetweenSlots(Prompt.Source, Prompt.Target)) continue;
			Prompt.Kind = EKind::DragToQuickSlot;
			Prompt.Keys.Add(EKeys::LeftMouseButton);
			VRTrainingSupportingKeys = GetMappedActionKeys(Trainee.InventoryAction.Get());
			VRTrainingSupportingKeys.AddUnique(EKeys::Tab);
			return Prompt;
		}
		return {};
	}
	if (bUiOpen || Super::IsMoveInputIgnored() || IsLookInputIgnored() || Trainee.IsRolling() || Trainee.IsCancelableActionActive()) return Prompt;
	if (Cue == 10 || Cue == 11)
	{
		auto* Target = VRTrainingDirector->GetTrainingDoorInteraction();
		auto* Interaction = GetWorld()->GetSubsystem<UTunaSweeperInteractionSubsystem>();
		if (IsValid(Target) && Interaction && Target->IsWithinInteractionDistance(&Trainee) && Interaction->CanOfferInteraction(Target))
		{
			Prompt.Interactable = Target;
			SetAction(EKind::Interact, Trainee.InteractAction.Get());
		}
		return Prompt;
	}
	if (Cue == 9)
	{
		bVRTrainingSprinted |= Trainee.IsSprinting();
		if (!bVRTrainingSprinted && Trainee.GetStamina() > 0.f && !Game.IsCarryWeightMovementBlocked())
		{
			SetAction(EKind::Sprint, Trainee.SprintAction.Get());
			VRTrainingSupportingKeys = GetMappedActionKeys(Trainee.MoveAction.Get());
			if (VRTrainingSupportingKeys.IsEmpty()) return {};
			Prompt.bRequired = bVRTrainingChoseSprint;
		}
		return Prompt;
	}
	if (Cue != 4 && Cue != 5 && Cue != 12) return Prompt;
	const int32 SlotNumber = Trainee.GetSelectedWeaponSlotNumber();
	FTunaSweeperItemInstance Weapon;
	FTunaSweeperItemDefinition Definition;
	const bool bHoldingPistol = !Trainee.IsMeleeWeaponSelected() && Game.TryGetEquipmentWeaponSlotItem(SlotNumber, Weapon, Definition) && Weapon.ItemId == TrainingPistol;
	if (!bHoldingPistol)
	{
		if (Cue != 4 || Game.CountInventoryItemById(TrainingAmmo) <= 0) return Prompt;
		for (int32 Number = 1; Number <= WeaponQuickSlotCount; ++Number)
		{
			if (!QuickSlotActions.IsValidIndex(Number - 1) || !Game.TryGetEquipmentWeaponSlotItem(Number, Weapon, Definition) ||
				Weapon.ItemId != TrainingPistol || Weapon.LoadedAmmoCount > 0) continue;
			Prompt.Keys = GetQuickSlotKeys(Number);
			if (Prompt.Keys.IsEmpty()) continue;
			Prompt.Kind = EKind::SelectWeapon;
			Prompt.Target = { ETunaSweeperItemSlotSource::Equipment, Number - 1 };
			break;
		}
		return Prompt;
	}
	if (Cue == 4)
	{
		if (Weapon.LoadedAmmoCount > 0 || Game.CountInventoryItemById(TrainingAmmo) <= 0 || Game.GetWeaponMagazineCapacity(SlotNumber) <= 0) return Prompt;
		if (VRTrainingAmmoConfirmedWeapon == Weapon.Uid && Game.GetWeaponInventoryAmmoCount(SlotNumber) > 0 && !Trainee.IsAmmoSelectionOpen())
			SetAction(EKind::Reload, Trainee.ReloadAction.Get());
		else
		{
			// The lesson requires a separate reload press, so arm only when both steps are bound.
			if (GetMappedActionKeys(Trainee.ReloadAction.Get()).IsEmpty()) return Prompt;
			Prompt.Keys = GetAmmoSelectKeys();
			if (Prompt.Keys.IsEmpty()) return Prompt;
			Prompt.Kind = EKind::AmmoSelect;
			if (Trainee.IsAmmoSelectionOpen()) VRTrainingSupportingKeys = GetMappedActionKeys(Trainee.AmmoFocusAction.Get());
		}
		if (Prompt.Kind != EKind::None) Prompt.Target = { ETunaSweeperItemSlotSource::Equipment, SlotNumber - 1 };
	}
	else if (!bVRTrainingAimedShot && Weapon.LoadedAmmoCount > 0 && !Trainee.IsAmmoSelectionOpen() && VRTrainingDirector->IsEncounterActive(Cue))
	{
		auto MappedAim = GetMappedActionKeys(Trainee.AimAction.Get());
		auto FireKeys = GetMappedActionKeys(Trainee.FireAction.Get());
		auto Unusable = [this](const FKey& Key)
		{
			return !Key.IsValid() || Key == EKeys::AnyKey || Key == EKeys::MouseX || Key == EKeys::MouseY ||
				Key == EKeys::Mouse2D || IsPauseMenuKey(Key, GetWorld());
		};
		MappedAim.RemoveAll([&Unusable](const FKey& Key)
		{
			return Unusable(Key) || Key == EKeys::MouseWheelAxis || Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown;
		});
		FireKeys.RemoveAll(Unusable);
		// Each step needs a distinct input so the player can hold aim and pull the trigger separately.
		auto AimKeys = MappedAim.FilterByPredicate([&FireKeys](const FKey& Key) { return !FireKeys.Contains(Key); });
		FireKeys.RemoveAll([&MappedAim](const FKey& Key) { return MappedAim.Contains(Key); });
		if (AimKeys.IsEmpty() || FireKeys.IsEmpty()) return Prompt;
		const bool bChoseFight = VRTrainingFightCue == Cue;
		Prompt.AimKey = AimKeys[0];
		Prompt.FireKey = FireKeys[0];
		Prompt.Kind = !bVRTrainingHipFired ? EKind::HipFire : (bChoseFight && Trainee.IsAiming() ? EKind::Fire : EKind::Aim);
		Prompt.Keys = Prompt.Kind == EKind::Aim ? AimKeys : FireKeys;
		if (!bChoseFight)
			VRTrainingSupportingKeys = Prompt.Kind == EKind::Aim ? FireKeys : AimKeys;
		else if (Prompt.Kind == EKind::Fire)
			VRTrainingSupportingKeys = AimKeys;
		Prompt.bRequired = bChoseFight;
	}
	return Prompt;
}

void ATunaSweeperPlayerController::RefreshVRTrainingInput()
{
	if (!VRTrainingDirector.IsValid())
	{
		if (VRTrainingPrompt.Kind != EVRTutorialInputKind::None) VRTrainingPrompt = {};
		bVRTrainingWaitForBagClose = false;
		return;
	}
	const auto PreviousKind = VRTrainingPrompt.Kind;
	const bool bWasRequired = VRTrainingPrompt.bRequired;
	const bool bWasPracticingCombat = bWasRequired && VRTrainingPrompt.IsCombatPractice();
	bVRTrainingWaitForBagClose = false;
	VRTrainingSupportingKeys.Reset();
	auto* Trainee = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	VRTrainingPrompt = Trainee && Game ? ResolveVRTrainingPrompt(*Trainee, *Game) : FVRTutorialInputPrompt();
	const bool bCombatLocked = VRTrainingPrompt.IsCombatPractice() && VRTrainingPrompt.bRequired;
	if (!VRTrainingPrompt.IsCombatPractice()) VRTrainingFightCue = 0;
	if (bWasPracticingCombat != bCombatLocked) VRTrainingDirector->SetCombatPracticePaused(bCombatLocked);
	VRTrainingDirector->SetCombatPracticeRadio(VRTrainingPrompt.Kind, bCombatLocked);
	if (bCombatLocked && !bWasPracticingCombat)
	{
		Trainee->EndFire(FInputActionValue(false));
		Trainee->EndSprint(FInputActionValue(false));
		if (VRTrainingPrompt.Kind == EVRTutorialInputKind::HipFire) Trainee->EndAim(FInputActionValue(false));
		Trainee->CurrentMoveInput = FVector2D::ZeroVector;
		Trainee->ConsumeMovementInputVector();
		if (auto* Movement = Trainee->GetCharacterMovement()) Movement->StopMovementImmediately();
	}
	if (!VRTrainingPrompt.bRequired || VRTrainingPrompt.Kind == EVRTutorialInputKind::None ||
		(PreviousKind == VRTrainingPrompt.Kind && bWasRequired)) return;

	// An input that was already held when the lesson appeared still needs its normal release handler.
	for (const FKey& Key : PhysicalKeysDown)
	{
		if (IsVRTrainingKeyAllowed(Key)) continue;
		Super::InputKey(FInputKeyEventArgs::CreateSimulated(Key, Key.IsAnalog() ? IE_Axis : IE_Released, 0.f));
		VRTrainingKeysAwaitingRelease.Add(Key);
	}
}

bool ATunaSweeperPlayerController::IsMoveInputIgnored() const
{
	return Super::IsMoveInputIgnored() || (VRTrainingPrompt.bRequired && VRTrainingPrompt.IsCombatPractice());
}

void ATunaSweeperPlayerController::EndVRTrainingCombatInput()
{
	VRTrainingFightCue = 0;
	if (VRTrainingPrompt.IsCombatPractice()) VRTrainingPrompt = {};
	if (auto* Director = VRTrainingDirector.Get())
	{
		Director->SetCombatPracticePaused(false);
		Director->SetCombatPracticeRadio(EVRTutorialInputKind::None, false);
	}
}

bool ATunaSweeperPlayerController::CanUseVRTrainingHoveredFood() const
{
	if (!VRTrainingDirector.IsValid() || bVRTrainingUsedFoodQuickSlot || !VRTrainingDirector->IsFoodPracticeArea()) return true;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!Game) return false;
	const auto Slot = Game->GetHoveredItemSlotReference();
	FTunaSweeperItemInstance Food;
	const bool bTuna = Game->TryGetSlotItemInstance(Slot, Food) && Food.ItemId == CannedTuna;
	// A fading panel can still have a hovered tile. Registration must be followed by the slot action.
	if (Slot.Source == ETunaSweeperItemSlotSource::UsableQuickSlot && bTuna) return false;
	if (!bVRTrainingWaitForBagClose && VRTrainingPrompt.Kind != EVRTutorialInputKind::DragToQuickSlot) return true;
	const bool bInBag = Slot.Source == ETunaSweeperItemSlotSource::Inventory || Slot.Source == ETunaSweeperItemSlotSource::AuxiliaryBag;
	return bInBag && bTuna;
}

bool ATunaSweeperPlayerController::IsVRTrainingKeyAllowed(const FKey& Key) const
{
	if (!bVRTrainingWaitForBagClose && (VRTrainingPrompt.Kind == EVRTutorialInputKind::None || !VRTrainingPrompt.bRequired)) return true;
	if (IsPauseMenuKey(Key, GetWorld()) || Key == EKeys::MouseX || Key == EKeys::MouseY || Key == EKeys::Mouse2D) return true;
	if (Key == GetInventoryUseKey() && (bVRTrainingWaitForBagClose || VRTrainingPrompt.Kind == EVRTutorialInputKind::DragToQuickSlot)) return CanUseVRTrainingHoveredFood();
	return VRTrainingPrompt.Keys.Contains(Key) || VRTrainingSupportingKeys.Contains(Key);
}

bool ATunaSweeperPlayerController::FilterVRTrainingKey(const FInputKeyEventArgs& Event, bool bWasHeld)
{
	if (!VRTrainingDirector.IsValid()) return false;
	const FKey& Key = Event.Key;
	const bool bAnalog = Key.IsAnalog();
	if (Event.Event == IE_Released || (bAnalog && FMath::Abs(Event.AmountDepressed) <= 0.12f))
	{
		VRTrainingKeysAwaitingRelease.Remove(Key);
		return false;
	}
	if (Key == EKeys::MouseX || Key == EKeys::MouseY || Key == EKeys::Mouse2D) return false;
	if (Event.Event == IE_Pressed) VRTrainingKeysAwaitingRelease.Remove(Key);
	if (VRTrainingKeysAwaitingRelease.Contains(Key)) return true;
	if (Event.Event == IE_Pressed || Event.Event == IE_DoubleClick) RefreshVRTrainingInput();
	if (!VRTrainingPrompt.bRequired)
	{
		if (Event.Event != IE_Pressed && Event.Event != IE_DoubleClick && !(bAnalog && !bWasHeld)) return false;
		if (VRTrainingPrompt.IsCombatPractice() &&
			(VRTrainingPrompt.Keys.Contains(Key) || VRTrainingSupportingKeys.Contains(Key)))
			VRTrainingFightCue = VRTrainingDirector->GetCurrentRadioNumber();
		else if (VRTrainingPrompt.Kind == EVRTutorialInputKind::Sprint && VRTrainingPrompt.Keys.Contains(Key))
			bVRTrainingChoseSprint = true;
		else return false;
		RefreshVRTrainingInput();
	}
	if (IsVRTrainingKeyAllowed(Key)) return false;
	if (!bAnalog || Key.IsGamepadKey()) VRTrainingKeysAwaitingRelease.Add(Key);
	return true;
}

bool ATunaSweeperPlayerController::HandleVRTrainingHudKey(const FKey& Key, bool bRepeat)
{
	if (!VRTrainingDirector.IsValid()) return false;
	RefreshVRTrainingInput();
	if (!IsVRTrainingKeyAllowed(Key)) return true;
	if (VRTrainingPrompt.Kind != EVRTutorialInputKind::DragToQuickSlot && !bVRTrainingWaitForBagClose) return false;
	// UMG may own keyboard focus after clicking a tile. Use the same handlers as the viewport.
	if (IsPauseMenuKey(Key, GetWorld()) || VRTrainingSupportingKeys.Contains(Key))
	{
		if (!bRepeat) ToggleInventoryOnlyPanel();
		return true;
	}
	if (Key == GetInventoryUseKey())
	{
		if (!bRepeat) HandleUseHoveredItem();
		return true;
	}
	return false;
}

bool ATunaSweeperPlayerController::ShouldBlockVRTrainingHudClick(const FKey& Key, const FVector2D& ScreenPosition)
{
	if (!VRTrainingDirector.IsValid()) return false;
	RefreshVRTrainingInput();
	if (!IsVRTrainingKeyAllowed(Key)) return true;
	if (VRTrainingPrompt.Kind != EVRTutorialInputKind::DragToQuickSlot) return false;
	const auto* Tile = GameHudWidget->FindTrainingSlotWidget(VRTrainingPrompt.Source);
	return !Tile || !Tile->GetCachedGeometry().IsUnderLocation(ScreenPosition);
}

bool ATunaSweeperPlayerController::TryVRTrainingDoorInteraction()
{
	if (!VRTrainingDirector.IsValid()) return false;
	RefreshVRTrainingInput();
	if (VRTrainingPrompt.Kind != EVRTutorialInputKind::Interact) return false;
	if (auto* Interaction = GetWorld()->GetSubsystem<UTunaSweeperInteractionSubsystem>())
		Interaction->RequestInteraction(VRTrainingPrompt.Interactable.Get(), GetPawn());
	RefreshVRTrainingInput();
	return true;
}

bool ATunaSweeperPlayerController::ConfirmVRTrainingAmmoSelection()
{
	if (VRTrainingPrompt.Kind != EVRTutorialInputKind::AmmoSelect) return false;
	const auto* Trainee = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	FTunaSweeperItemInstance Weapon;
	FTunaSweeperItemDefinition Definition;
	if (!Trainee || !Game || !Game->TryGetEquipmentWeaponSlotItem(Trainee->GetSelectedWeaponSlotNumber(), Weapon, Definition)) return false;
	VRTrainingAmmoConfirmedWeapon = Weapon.Uid;
	return true;
}

void ATunaSweeperPlayerController::CompleteVRTrainingShot(EVRTutorialInputKind Shot)
{
	if (Shot == EVRTutorialInputKind::HipFire) bVRTrainingHipFired = true;
	else if (Shot == EVRTutorialInputKind::Fire) bVRTrainingAimedShot = true;
	else return;
	RefreshVRTrainingInput();
}
