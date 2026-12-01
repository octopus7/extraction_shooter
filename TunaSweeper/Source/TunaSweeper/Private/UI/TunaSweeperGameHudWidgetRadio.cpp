#include "UI/TunaSweeperGameHudWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Tutorial/VRTutorialDirector.h"
#include "UI/TunaSweeperScreenSpaceSpeechBubbleWidget.h"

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
	const FText Message = Game->ResolveLocalizedText(TrainingRadioKey, FText::GetEmpty());
	const FText Speaker = Game->ResolveLocalizedText(TEXT("ui.tutorial.speaker_mole"), FText::GetEmpty());
	const FText Course = Game->ResolveLocalizedText(TEXT("ui.training.title"), FText::GetEmpty());
	TrainingRadioSpeaker->SetText(FText::Format(INVTEXT("{0}  ·  {1}"), Speaker, Course));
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
