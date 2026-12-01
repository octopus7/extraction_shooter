// Authored by gpt-6.2-astra with max reasoning effort.
#include "UI/Astra/TutorialChoiceGPT62Astra.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"

UTutorialChoiceGPT62Astra::UTutorialChoiceGPT62Astra(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UTutorialChoiceGPT62Astra::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	YesButton->OnHovered.AddDynamic(this, &ThisClass::HighlightYes);
	NoButton->OnHovered.AddDynamic(this, &ThisClass::HighlightNo);
	YesButton->OnClicked.AddDynamic(this, &ThisClass::AnswerYes);
	NoButton->OnClicked.AddDynamic(this, &ThisClass::AnswerNo);
}

void UTutorialChoiceGPT62Astra::NativePreConstruct()
{
	Super::NativePreConstruct();
	const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	const auto Language = Game ? Game->GetCurrentTextLanguage() : ETunaSweeperItemTextLanguage::Korean;
	const auto* Strings = Game ? Game->GetSubsystem<UTunaSweeperTextSubsystem>() : nullptr;
#if WITH_EDITOR
	if (IsDesignTime())
	{
		Strings = GetDefault<UTunaSweeperTextSubsystem>();
	}
#endif
	if (Strings)
	{
		auto SetLabel = [Strings, Language](UTextBlock* Label, FName Key)
		{
			if (Label)
			{
				FText Value;
				Strings->TryGetTextByKey(Key, Language, Value);
				Label->SetText(Value);
			}
		};
		SetLabel(PromptText, TEXT("ui.tutorial.entry_prompt"));
		SetLabel(YesText, TEXT("ui.tutorial.yes"));
		SetLabel(NoText, TEXT("ui.tutorial.no"));
	}
}

void UTutorialChoiceGPT62Astra::NativeConstruct()
{
	Super::NativeConstruct();
	bAnswered = false;
	SetSelection(true);
}

void UTutorialChoiceGPT62Astra::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	auto* PanelSlot = Cast<UCanvasPanelSlot>(ChoicePanel->Slot);
	const FVector2D Screen = Geometry.GetLocalSize();
	const FVector2D Desired = ChoicePanel->GetDesiredSize();
	if (!PanelSlot || Screen.X <= 0.0 || Screen.Y <= 0.0 || Desired.X <= 0.0 || Desired.Y <= 0.0)
	{
		return;
	}

	// AddToPlayerScreen gives the canvas this player's DPI-adjusted coordinates.
	FVector2D Anchor = Screen * 0.5;
	if (const APawn* Pawn = GetOwningPlayerPawn())
	{
		const FVector Shoulder = Pawn->GetActorLocation() + FVector::UpVector * (0.6f * Pawn->GetSimpleCollisionHalfHeight());
		FVector2D Projected;
		if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), Shoulder, Projected, true))
		{
			Anchor = Projected;
		}
	}

	const double Margin = FMath::Min3(12.0, Screen.X * 0.1, Screen.Y * 0.1);
	const double Scale = FMath::Min3(1.0, (Screen.X - 2.0 * Margin) / Desired.X, (Screen.Y - 2.0 * Margin) / Desired.Y);
	const FVector2D FittedSize = Desired * Scale;
	const FVector2D RenderScale(Scale, Scale);
	if (!ChoicePanel->GetRenderTransform().Scale.Equals(RenderScale))
	{
		ChoicePanel->SetRenderScale(RenderScale);
	}
	constexpr double SideGap = 48.0;
	const double Right = Anchor.X + SideGap;
	const double X = Right + FittedSize.X <= Screen.X - Margin ? Right : Anchor.X - SideGap - FittedSize.X;
	const FVector2D Position(
		FMath::Clamp(X, Margin, Screen.X - FittedSize.X - Margin),
		FMath::Clamp(Anchor.Y - FittedSize.Y * 0.5, Margin, Screen.Y - FittedSize.Y - Margin));
	if (!PanelSlot->GetPosition().Equals(Position, 0.1))
	{
		PanelSlot->SetPosition(Position);
	}
}

void UTutorialChoiceGPT62Astra::SetSelection(bool bYes)
{
	bYesSelected = bYes;
	YesHighlight->SetVisibility(bYes ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	NoHighlight->SetVisibility(bYes ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}

void UTutorialChoiceGPT62Astra::HighlightYes() { SetSelection(true); }
void UTutorialChoiceGPT62Astra::HighlightNo() { SetSelection(false); }
void UTutorialChoiceGPT62Astra::AnswerYes() { Answer(true); }
void UTutorialChoiceGPT62Astra::AnswerNo() { Answer(false); }

void UTutorialChoiceGPT62Astra::Answer(bool bYes)
{
	if (!bAnswered)
	{
		bAnswered = true;
		OnAnswer.Broadcast(bYes);
	}
}

FReply UTutorialChoiceGPT62Astra::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::W || Key == EKeys::A)
	{
		HighlightYes();
		return FReply::Handled();
	}
	if (Key == EKeys::S || Key == EKeys::D)
	{
		HighlightNo();
		return FReply::Handled();
	}
	if (FSlateApplication::Get().GetNavigationActionFromKey(Event) == EUINavigationAction::Accept)
	{
		if (!Event.IsRepeat())
		{
			Answer(bYesSelected);
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

FNavigationReply UTutorialChoiceGPT62Astra::NativeOnNavigation(
	const FGeometry& Geometry, const FNavigationEvent& Event, const FNavigationReply& DefaultReply)
{
	switch (Event.GetNavigationType())
	{
	case EUINavigation::Left:
	case EUINavigation::Up:
		HighlightYes();
		break;
	case EUINavigation::Right:
	case EUINavigation::Down:
		HighlightNo();
		break;
	case EUINavigation::Next:
	case EUINavigation::Previous:
		SetSelection(!bYesSelected);
		break;
	default:
		return Super::NativeOnNavigation(Geometry, Event, DefaultReply);
	}
	return FNavigationReply::Stop();
}

FReply UTutorialChoiceGPT62Astra::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}
