#include "TunaSweeperIntroMenuWidgetShared.h"
#include "UI/TunaSweeperGraphicsSettingsWidget.h"
#include "Components/ButtonSlot.h"
#include "Rendering/DrawElements.h"

int32 UTunaSweeperIntroMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const auto Root = GetCachedWidget();
	if (!bPauseSettingsMode && !bDifficultyAdjustmentMode && MainMenuPanel && MainMenuPanel->IsVisible() && Root)
	{
		// NativePaint receives the last child layer. Use the root's starting layer beneath the logo and controls.
		const int32 Background = Root->GetPersistentState().LayerId;
		const FVector2f Size(Geometry.GetLocalSize());
		const float Depth = Size.Y * .10f;
		const float Alpha = .40f * Style.GetColorAndOpacityTint().A;
		auto Edge = [&](FVector2f Origin, FVector2f Extent, EOrientation Orientation, bool bReverse)
		{
			TArray<FSlateGradientStop> Stops;
			Stops.Reserve(9);
			for (int32 Index = 0; Index <= 8; ++Index)
			{
				const float T = Index / 8.f;
				const float Weight = FMath::SmoothStep(0.f, 1.f, bReverse ? T : 1.f - T);
				Stops.Emplace(Extent * T, FLinearColor(0, 0, 0, Alpha * Weight));
			}
			FSlateDrawElement::MakeGradient(Elements, Background, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Origin)),
				MoveTemp(Stops), Orientation);
		};
		Edge({0, 0}, {Size.X, Depth}, Orient_Horizontal, false);
		Edge({0, Size.Y - Depth}, {Size.X, Depth}, Orient_Horizontal, true);
		Edge({0, 0}, {Depth, Size.Y}, Orient_Vertical, false);
		Edge({Size.X - Depth, 0}, {Depth, Size.Y}, Orient_Vertical, true);
	}
	return Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bParentEnabled);
}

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

	const auto Ivory = FLinearColor::FromSRGBColor(FColor(255, 247, 226));
	const auto Gold = FLinearColor::FromSRGBColor(FColor(255, 219, 142));
	auto Heading = [this](FName Name, int32 Size, FLinearColor Color)
	{
		UWidget* Widget = FindIntroWidget(Name);
		if (!Widget && TitleGraphicsSettingsWidget && TitleGraphicsSettingsWidget->WidgetTree)
			Widget = TitleGraphicsSettingsWidget->WidgetTree->FindWidget(Name);
		if (auto* Label = Cast<UTextBlock>(Widget))
		{
			TunaSweeperUIFont::ApplyFont(Label, Size);
			Label->SetColorAndOpacity(Color);
		}
	};
	Heading(TEXT("SaveSlotPanelTitleText"), 41, Gold);
	Heading(TEXT("SettingsTitleText"), 28, Gold);
	Heading(TEXT("GraphicsSectionTitleText"), 28, Gold);
	Heading(TEXT("ApplyGraphicsSettingsButtonText"), 17, Ivory);
	Heading(TEXT("CancelGraphicsSettingsButtonText"), 17, Ivory);
	for (const TCHAR* Name : {TEXT("SettingsGraphicsTabButtonText"), TEXT("SettingsInterfaceTabButtonText"), TEXT("SettingsQATabButtonText"), TEXT("SettingsDevelopmentTabButtonText")})
		Heading(Name, 22, Ivory);
	for (int32 Index = 1; Index <= 3; ++Index)
	{
		Heading(*FString::Printf(TEXT("SaveSlot%dNumber"), Index), 34, Gold);
		Heading(*FString::Printf(TEXT("SaveSlot%dText"), Index), 27, Ivory);
	}
	Heading(TEXT("PrimarySaveSlotButtonText"), 23, Gold);
	Heading(TEXT("BackToMainMenuButtonText"), 22, Ivory);
	Heading(TEXT("DeleteSaveSlotButtonText"), 20, Ivory);
	auto ActionStyle = [](UButton* Button, FLinearColor Base, FLinearColor Line)
	{
		if (!Button) return;
		auto Brush = [Line](FLinearColor Tint)
		{
			FSlateBrush B;
			B.DrawAs = ESlateBrushDrawType::RoundedBox;
			B.TintColor = Tint;
			B.OutlineSettings = FSlateBrushOutlineSettings(2.f, Line, 1.f);
			return B;
		};
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormal(Brush(Base)).SetHovered(Brush(FMath::Lerp(Base, Line, .17f)))
			.SetPressed(Brush(Base)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
		Button->SetStyle(Style);
		Button->SetBackgroundColor(FLinearColor::White);
	};
	ActionStyle(PrimarySaveSlotButton, FLinearColor(.085f,.072f,.034f,.94f), Gold);
	ActionStyle(BackToMainMenuButton, FLinearColor(.009f,.025f,.025f,.65f), FLinearColor(.41f,.35f,.21f,.65f));
	ActionStyle(DeleteSaveSlotButton, FLinearColor(.095f,.015f,.016f,.9f), FLinearColor(.73f,.20f,.15f,.9f));

	if (TitleGraphicsSettingsWidget && TitleGraphicsSettingsWidget->WidgetTree)
	{
		auto* GraphicsTree = TitleGraphicsSettingsWidget->WidgetTree.Get();
		for (const TCHAR* Name : {TEXT("ApplyGraphicsSettingsButton"), TEXT("CancelGraphicsSettingsButton")})
		{
			auto* Button = Cast<UButton>(GraphicsTree->FindWidget(Name));
			if (!Button || !Button->GetContent()) continue;
			if (auto* ContentSlot = Cast<UButtonSlot>(Button->GetContent()->Slot))
			{
				ContentSlot->SetHorizontalAlignment(HAlign_Center);
				ContentSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
		ActionStyle(Cast<UButton>(GraphicsTree->FindWidget(TEXT("ApplyGraphicsSettingsButton"))),
			FLinearColor(.085f,.072f,.034f,.94f), Gold);
		ActionStyle(Cast<UButton>(GraphicsTree->FindWidget(TEXT("CancelGraphicsSettingsButton"))),
			FLinearColor(.009f,.025f,.025f,.65f), FLinearColor(.41f,.35f,.21f,.65f));
	}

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
		TitleMenuStyleTextures.Add(TEXT("NoticeHeaderFade"), Gradient(256, 1, [](float X, float)
		{
			return FMath::Min(X / .10f, (1.f - X) / .90f) * .96f;
		}));
		TitleMenuStyleTextures.Add(TEXT("NoticeBodyFade"), Gradient(256, 1, [](float X, float)
		{
			if (X < .1f) return 9.2f * X;
			if (X < .44f) return FMath::Lerp(.92f, .80f, (X - .1f) / .34f);
			if (X < .76f) return FMath::Lerp(.80f, .56f, (X - .44f) / .32f);
			return .56f * (1.f - X) / .24f;
		}));
	}
	auto StyleNotice = [this](FName Name, FColor Tint)
	{
		if (auto* Image = Cast<UImage>(FindIntroWidget(Name)))
		{
			Image->SetBrushFromTexture(TitleMenuStyleTextures.FindRef(Name));
			Image->SetColorAndOpacity(FLinearColor::FromSRGBColor(Tint));
		}
	};
	StyleNotice(TEXT("NoticeHeaderFade"), FColor(255, 218, 100));
	StyleNotice(TEXT("NoticeBodyFade"), FColor(6, 25, 31));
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
