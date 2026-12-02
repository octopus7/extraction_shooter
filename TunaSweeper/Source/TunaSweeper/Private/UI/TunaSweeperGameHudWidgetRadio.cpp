#include "UI/TunaSweeperGameHudWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Tutorial/VRTutorialDirector.h"
#include "UI/TunaSweeperScreenSpaceSpeechBubbleWidget.h"

namespace
{
	const FName TrainingBagUseRadio(TEXT("ui.training.radio.07"));
	const FName TrainingQuickSlotRadio(TEXT("ui.training.radio.08"));
	const FName TrainingHipFireRadio(TEXT("ui.training.combat.hip_radio"));
	const FName TrainingAimedFireRadio(TEXT("ui.training.combat.aim_radio"));

	FKey GetFoodQuickSlotKey(const UUserWidget& Hud)
	{
		const auto* Controller = Hud.GetOwningPlayer<ATunaSweeperPlayerController>();
		FTunaSweeperItemSlotReference FoodSlot;
		TArray<FKey> Keys;
		if (Controller && Controller->GetVRTrainingFoodQuickSlot(FoodSlot, Keys) && !Keys.IsEmpty())
		{
			return Keys[0];
		}
		return EKeys::Invalid;
	}
}

bool UTunaSweeperGameHudWidget::UpdateTrainingCombatRadioKeys()
{
	if (TrainingRadioKey != TrainingHipFireRadio && TrainingRadioKey != TrainingAimedFireRadio) return false;
	const auto* PC = GetOwningPlayer<ATunaSweeperPlayerController>();
	if (!PC) return false;
	const auto& Prompt = PC->GetVRTrainingInputPrompt();
	if (TrainingRadioAimKey == Prompt.AimKey && TrainingRadioFireKey == Prompt.FireKey) return false;
	TrainingRadioAimKey = Prompt.AimKey;
	TrainingRadioFireKey = Prompt.FireKey;
	return true;
}

void UTunaSweeperGameHudWidget::TickTrainingRadio(float DeltaSeconds)
{
	if (!TrainingRadioDirector.IsValid())
	{
		RadioBindDelay -= DeltaSeconds;
		if (RadioBindDelay > 0.f) return;
		RadioBindDelay = 0.25f;
		if (auto* Director = AVRTutorialDirector::Find(this))
		{
			TrainingRadioDirector = Director;
			Director->OnRadioMessage.AddUniqueDynamic(this, &ThisClass::ShowTrainingRadio);
			ShowTrainingRadio(Director->GetCurrentRadioKey());
		}
	}
	if (TrainingRadioKey == TrainingQuickSlotRadio)
	{
		const FKey CurrentKey = GetFoodQuickSlotKey(*this);
		if (CurrentKey.IsValid() && CurrentKey != TrainingRadioFoodKey)
		{
			TrainingRadioFoodKey = CurrentKey;
			RefreshTrainingRadioText();
		}
	}
	if (UpdateTrainingCombatRadioKeys()) RefreshTrainingRadioText();
	if (!TrainingRadioPortrait || RadioBurstTime <= 0.f) return;
	RadioBurstTime = FMath::Max(0.f, RadioBurstTime - DeltaSeconds);
	const bool bInterference = RadioBurstTime > 0.f && FMath::Sin(RadioBurstTime * 145.f) > 0.1f;
	TrainingRadioPortrait->SetRenderOpacity(bInterference ? 0.52f : 1.f);
	TrainingRadioPortrait->SetRenderTranslation(FVector2D(bInterference ? 2.f : 0.f, 0.f));
	if (TrainingRadioScan)
	{
		TrainingRadioScan->SetRenderOpacity(bInterference ? 0.28f : 0.f);
		TrainingRadioScan->SetRenderTranslation(FVector2D(0.f, 78.f * FMath::Frac(RadioBurstTime * 7.f)));
	}
}

void UTunaSweeperGameHudWidget::ShowTrainingRadio(FName Key)
{
	TrainingRadioKey = Key;
	TrainingRadioFoodKey = Key == TrainingQuickSlotRadio ? GetFoodQuickSlotKey(*this) : EKeys::Invalid;
	UpdateTrainingCombatRadioKeys();
	RadioBurstTime = 0.30f;
	RefreshTrainingRadioText();
}

void UTunaSweeperGameHudWidget::RefreshTrainingRadioText()
{
	if (!TrainingRadioRow || !TrainingRadioSpeaker || !TrainingRadioBubble) return;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!Game || TrainingRadioKey.IsNone())
	{
		TrainingRadioRow->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	FText Message = Game->ResolveLocalizedText(TrainingRadioKey, FText::GetEmpty());
	if (TrainingRadioKey == TrainingBagUseRadio || TrainingRadioKey == TrainingQuickSlotRadio)
	{
		const FKey Key = TrainingRadioKey == TrainingBagUseRadio ? ATunaSweeperPlayerController::GetInventoryUseKey() : TrainingRadioFoodKey;
		if (!Key.IsValid())
		{
			TrainingRadioRow->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
		FFormatNamedArguments Args;
		Args.Add(TEXT("Key"), GetHudKeyText(Key));
		Message = FText::Format(Message, Args);
	}
	else if (TrainingRadioKey == TrainingHipFireRadio || TrainingRadioKey == TrainingAimedFireRadio)
	{
		if (!TrainingRadioFireKey.IsValid() || !TrainingRadioAimKey.IsValid())
		{
			TrainingRadioRow->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
		FFormatNamedArguments Args;
		Args.Add(TEXT("FireKey"), GetHudKeyText(TrainingRadioFireKey));
		Args.Add(TEXT("AimKey"), GetHudKeyText(TrainingRadioAimKey));
		Message = FText::Format(Message, Args);
	}
	const FText Speaker = Game->ResolveLocalizedText(TEXT("ui.tutorial.speaker_mole"), FText::GetEmpty());
	TrainingRadioSpeaker->SetText(Speaker);
	TrainingRadioBubble->Configure(Message, ETunaSweeperSpeechBubbleTailDirection::Left);
	TrainingRadioRow->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UTunaSweeperGameHudWidget::DetachTrainingRadio()
{
	if (auto* Director = TrainingRadioDirector.Get())
	{
		Director->OnRadioMessage.RemoveDynamic(this, &ThisClass::ShowTrainingRadio);
	}
	TrainingRadioDirector.Reset();
	TrainingRadioKey = NAME_None;
	if (TrainingRadioRow) TrainingRadioRow->SetVisibility(ESlateVisibility::Collapsed);
}
