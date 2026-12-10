#include "TunaSweeperIntroMenuWidgetShared.h"

namespace TunaSweeperTitleStyle
{
	// Alpha-only profiles for the two highlights and the soft shadow under the menu.
	UTexture2D* Gradient(int32 Width, int32 Height, TFunctionRef<float(float, float)> Opacity)
	{
		TArray<uint8> Bytes;
		Bytes.Init(255, Width * Height * 4);
		for (int32 Y = 0; Y < Height; ++Y)
		for (int32 X = 0; X < Width; ++X)
		{
			const float Alpha = Opacity((X + .5f) / Width, (Y + .5f) / Height);
			Bytes[(Y * Width + X) * 4 + 3] = FMath::RoundToInt(255.f * FMath::Clamp(Alpha, 0.f, 1.f));
		}
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bytes);
		if (Texture)
		{
			Texture->LODGroup = TEXTUREGROUP_UI;
			Texture->Filter = TF_Bilinear;
			Texture->AddressX = Texture->AddressY = TA_Clamp;
			Texture->UpdateResource();
		}
		return Texture;
	}
}

void UTunaSweeperIntroMenuWidget::ApplyReferenceTitleStyle()
{
	using namespace TunaSweeperTitleStyle;
	if (!MainMenuPanel || !TitleFishCursor || !TitleGoldLine || !TitleGlint) return;

	TitleActions = { StartButton, SlotSelectButton, SettingsButton, QuitButton, TrailerModeButton };
	TitleLabels.Reset();
	for (UButton* Action : TitleActions)
	{
		TitleLabels.Add(Action ? Cast<UTextBlock>(FindIntroWidget(*(Action->GetName() + TEXT("Text")))) : nullptr);
	}
	if (TitleMenuStyleTextures.IsEmpty())
	{
		TitleMenuStyleTextures.Add(TEXT("Line"), Gradient(512, 1, [](float X, float)
		{
			return .93f * FMath::SmoothStep(0.f, .12f, X) * (1.f - FMath::SmoothStep(.35f, 1.f, X));
		}));
		TitleMenuStyleTextures.Add(TEXT("Glint"), Gradient(160, 40, [](float U, float V)
		{
			const float X = U * 2 - 1, Y = V * 2 - 1;
			return .48f * FMath::Exp(-5*X*X - 7*Y*Y) + FMath::Exp(-100*X*X - 20*Y*Y)
				+ .75f * FMath::Exp(-9*X*X - 140*Y*Y);
		}));
		TitleMenuStyleTextures.Add(TEXT("Scrim"), Gradient(256, 1, [](float X, float)
		{
			return 1.f - FMath::SmoothStep(.08f, 1.f, X);
		}));
	}
	TitleGoldLine->SetBrushFromTexture(TitleMenuStyleTextures.FindRef(TEXT("Line")));
	TitleGoldLine->SetRenderTransformPivot(FVector2D(0, .5f));
	TitleGlint->SetBrushFromTexture(TitleMenuStyleTextures.FindRef(TEXT("Glint")));
	if (auto* Scrim = Cast<UBorder>(FindIntroWidget(TEXT("LeftScrim"))))
	{
		Scrim->SetBrushFromTexture(TitleMenuStyleTextures.FindRef(TEXT("Scrim")));
		Scrim->SetBrushColor(FLinearColor(.003f, .014f, .014f, .61f));
		if (auto* ScrimSlot = Cast<UCanvasPanelSlot>(Scrim->Slot))
		{
			ScrimSlot->SetAnchors(FAnchors(0, 0, 0, 1));
			ScrimSlot->SetOffsets(FMargin(0, 0, 825, 0));
		}
	}
}

void UTunaSweeperIntroMenuWidget::TickTitleSelection(float DeltaSeconds)
{
	if (!MainMenuPanel || !MainMenuPanel->IsVisible() || TitleActions.IsEmpty()) return;
	UButton* Selected = StartButton;
	for (UButton* Action : TitleActions)
	{
		if (!Action || !Action->IsVisible() || !Action->GetIsEnabled() ||
			!Action->GetParent() || !Action->GetParent()->IsVisible()) continue;
		if (Action->HasAnyUserFocus()) Selected = Action;
		if (Action->IsHovered())
		{
			Selected = Action;
			break;
		}
	}
	if (Selected) AnimateTitleSelection(Selected, DeltaSeconds);
}

void UTunaSweeperIntroMenuWidget::AnimateTitleSelection(UButton* Selected, float DeltaSeconds)
{
	const FGeometry& Panel = MainMenuPanel->GetCachedGeometry();
	if (Panel.GetLocalSize().Y <= 0) return;
	const FGeometry& Row = Selected->GetCachedGeometry();
	if (Row.GetLocalSize().Y <= 0) return;
	const FVector2D Center = Panel.AbsoluteToLocal(Row.LocalToAbsolute(Row.GetLocalSize() * .5f));
	const bool bFooter = Selected == TrailerModeButton;
	const float Blend = 1.f - FMath::Exp(-16.f * DeltaSeconds);
	TitleCursorY = FMath::Lerp(TitleCursorY, float(Center.Y), Blend);
	TitleLightTime = FMath::Fmod(TitleLightTime + DeltaSeconds, 4.8f);
	const float Phase = TitleLightTime / 4.8f;
	const float Wave = FMath::Sin(Phase * 2.f * PI);
	const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(255, 219, 142));
	const FLinearColor Ivory = FLinearColor::FromSRGBColor(FColor(255, 247, 226));
	for (int32 I = 0; I < TitleActions.Num(); ++I)
	{
		UButton* Action = TitleActions[I];
		UTextBlock* Label = TitleLabels[I];
		if (!Action || !Label) continue;
		const bool bActive = Action == Selected;
		const bool bSmall = Action == TrailerModeButton;
		UWidget* Content = Action->GetContent();
		const float X = FMath::Lerp(float(Content->GetRenderTransform().Translation.X),
			bActive ? (bSmall ? 10.f : 26.f) : 0.f, Blend);
		Content->SetRenderTranslation(FVector2D(X, 0));
		Label->SetColorAndOpacity(bActive ? Gold : Ivory);
		Label->SetRenderOpacity(Action->IsPressed() ? .65f : bSmall && !bActive ? .8f : 1.f);
	}
	TitleFishCursor->SetRenderTranslation({(bFooter ? -32.f : 0.f) + 4.f * Wave, TitleCursorY - 50.f + 1.5f * Wave});
	TitleFishCursor->SetRenderScale(FVector2D(bFooter ? .54f : 1.f));
	const float LineY = TitleCursorY + (bFooter ? 25.f : 44.f) - 97.f;
	TitleGoldLine->SetRenderScale({bFooter ? .46f : 1.f, 1.f});
	TitleGoldLine->SetRenderTranslation({bFooter ? -35.f : 0.f, LineY});
	TitleGlint->SetRenderTranslation({(bFooter ? 180.f : 390.f) * Phase - (bFooter ? 210.f : 170.f), LineY});
	TitleGlint->SetRenderOpacity(FMath::Sin(PI * Phase));
	TitleFishCursor->SetRenderOpacity(.91f + .09f * Wave);
}
