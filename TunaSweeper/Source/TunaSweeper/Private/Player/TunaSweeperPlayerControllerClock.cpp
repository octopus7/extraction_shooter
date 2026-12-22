#include "Player/TunaSweeperPlayerController.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Components/WidgetComponent.h"
#include "Interaction/GrandfatherClock.h"
#include "Kismet/GameplayStatics.h"
#include "UI/Astra/FloorClockGPT63Astra.h"
#include "UI/TunaSweeperIntroMenuWidget.h"

namespace
{
	void ShowClockPrompt(AGrandfatherClock* Clock, bool bVisible)
	{
		// The screen-space marker remains in Slate when the world stops ticking.
		if (auto* Marker = Clock ? Clock->FindComponentByClass<UWidgetComponent>() : nullptr)
		{
			if (auto* Prompt = Marker->GetUserWidgetObject())
				Prompt->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

bool ATunaSweeperPlayerController::CanUseFloorClock(const AGrandfatherClock* Clock) const
{
	const auto* CharacterPawn = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	return IsLocalController() && IsBunkerMap() && IsValid(Clock) && !Clock->IsHidden() &&
		Clock->GetWorld() == GetWorld() && IsValid(CharacterPawn) && CharacterPawn->GetController() == this &&
		!CharacterPawn->IsDead() && !CharacterPawn->IsMountedInVehicle() && !CharacterPawn->IsRolling() &&
		Clock->IsWithinInteractionDistance(CharacterPawn) && !bDialogueSequenceActive && !IsHousingModeOpen() &&
		!WaveDefensePanel && !(DifficultyAdjustmentWidget && DifficultyAdjustmentWidget->IsInViewport());
}

bool ATunaSweeperPlayerController::OpenFloorClock(AGrandfatherClock* Clock)
{
	if (!CanUseFloorClock(Clock) || !Clock->PanelClass || IsPauseMenuOpen() || IsInventoryUiOpen() ||
		UGameplayStatics::IsGamePaused(this) || IsMoveInputIgnored() || IsLookInputIgnored()) return false;
	ClockPanel = CreateWidget<UFloorClockGPT63Astra>(this, Clock->PanelClass);
	if (!ClockPanel) return false;
	ActiveClock = Clock;
	ShowClockPrompt(Clock, false);
	CancelPawnGameplayActions();
	// UI-only input consumes the interact key-up. Clear the press before pausing so
	// Enhanced Input cannot start the same interaction again when the panel closes.
	FlushPressedKeys();
	ClockPanel->AddToViewport(940);
	bClockPausedGame = GetNetMode() == NM_Standalone && SetPause(true);
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	ApplyDefaultGameInputModeInternal(false);
	ClockPanel->SetKeyboardFocus();
	return true;
}

void ATunaSweeperPlayerController::CloseFloorClock()
{
	if (!ClockPanel) return;
	ClockPanel->RemoveFromParent();
	ClockPanel = nullptr;
	ShowClockPrompt(ActiveClock.Get(), true);
	ActiveClock.Reset();
	if (bClockPausedGame) SetPause(false);
	bClockPausedGame = false;
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	ApplyDefaultGameInputModeInternal(false);
}

bool ATunaSweeperPlayerController::ConfirmFloorClock(int32 TargetMinute)
{
	UpdateFloorClock();
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!ClockPanel || !Game || !Game->TryWaitUntil(TargetMinute)) return false;
	CloseFloorClock();
	return true;
}

void ATunaSweeperPlayerController::UpdateFloorClock()
{
	if (ClockPanel && (!ClockPanel->IsInViewport() || !CanUseFloorClock(ActiveClock.Get())))
		CloseFloorClock();
}
