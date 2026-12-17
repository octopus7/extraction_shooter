#include "UI/TunaSweeperGameHudWidget.h"
#include "TunaSweeperGameHudWidgetShared.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Image.h"
#include "Components/TileView.h"
#include "Fonts/FontMeasure.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Layout/Clipping.h"
#include "Math/Box2D.h"
#include "Rendering/SlateRenderer.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "UI/TunaSweeperItemDragDropOperation.h"
#include "UI/TunaSweeperScreenSpaceSpeechBubbleWidget.h"

namespace
{
	const FLinearColor TrainingSourceColor(1.f, .76f, .20f);
	const FLinearColor TrainingTargetColor(.18f, .97f, .87f);
	const FLinearColor TrainingInk(.012f, .023f, .034f, .97f);

	FSlateRect TrainingWidgetRect(const UWidget* Widget, const FGeometry& Hud, bool bFitText = false)
	{
		if (!Widget || !Widget->IsVisible()) return FSlateRect();
		const FGeometry& Child = Widget->GetPaintSpaceGeometry();
		const FVector2D Size = bFitText ? FVector2D::Min(Child.GetLocalSize(), Widget->GetDesiredSize()) : FVector2D(Child.GetLocalSize());
		const FSlateRect Painted = Child.GetRenderBoundingRect(FSlateRect(FVector2D::ZeroVector, Size));
		return FSlateRect(Hud.AbsoluteToLocal(Painted.GetTopLeft()), Hud.AbsoluteToLocal(Painted.GetBottomRight()))
			.IntersectionWith(FSlateRect(FVector2D::ZeroVector, Hud.GetLocalSize()));
	}

	FName TrainingActionKey(EVRTutorialInputKind Kind, bool bDragging)
	{
		switch (Kind)
		{
		case EVRTutorialInputKind::Interact: return TEXT("ui.training.input.interact");
		case EVRTutorialInputKind::SelectWeapon: return TEXT("ui.training.input.select_weapon");
		case EVRTutorialInputKind::AmmoSelect: return TEXT("ui.training.input.ammo_select");
		case EVRTutorialInputKind::Reload: return TEXT("ui.training.input.reload");
		case EVRTutorialInputKind::HipFire: return TEXT("ui.training.input.hip_fire");
		case EVRTutorialInputKind::Aim: return TEXT("ui.training.input.aim");
		case EVRTutorialInputKind::Fire: return TEXT("ui.training.input.aimed_fire");
		case EVRTutorialInputKind::UseQuickSlot: return TEXT("ui.training.food.use_action");
		case EVRTutorialInputKind::Sprint: return TEXT("ui.training.input.sprint");
		case EVRTutorialInputKind::DragToQuickSlot:
			return bDragging ? TEXT("ui.training.food.drop_action") : TEXT("ui.training.food.drag_action");
		default: return NAME_None;
		}
	}

	bool IsDraggingTrainingSource(const FTunaSweeperItemSlotReference& Source)
	{
		const auto* Drag = Cast<UTunaSweeperItemDragDropOperation>(UWidgetBlueprintLibrary::GetDragDroppingContent());
		return Drag && !Drag->TileData.bIsEmpty && Drag->TileData.SlotReference.Source == Source.Source &&
			Drag->TileData.SlotReference.SlotIndex == Source.SlotIndex;
	}

	FVector2D TrainingRectEdge(const FSlateRect& Rect, const FVector2D& UnitDirection)
	{
		const FVector2D HalfSize = FVector2D(Rect.GetSize()) * .5;
		const double XDistance = FMath::IsNearlyZero(UnitDirection.X) ? UE_DOUBLE_BIG_NUMBER : HalfSize.X / FMath::Abs(UnitDirection.X);
		const double YDistance = FMath::IsNearlyZero(UnitDirection.Y) ? UE_DOUBLE_BIG_NUMBER : HalfSize.Y / FMath::Abs(UnitDirection.Y);
		return FVector2D(Rect.GetCenter()) + UnitDirection * FMath::Min(XDistance, YDistance);
	}

	struct FTrainingPromptPaint
	{
		const FGeometry& Hud;
		FSlateWindowElementList& Elements;
		int32 Layer;
		float Phase;
		float Pulse;
		const FSlateFontMeasure& Measure;

		void Box(const FSlateRect& Rect, const FLinearColor& Color, int32 Depth, float Radius = 0.f) const
		{
			if (Rect.IsEmpty()) return;
			const FSlateRoundedBoxBrush Rounded(FLinearColor::White, Radius);
			const FSlateBrush* Brush = Radius > 0.f ? &Rounded : FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
			FSlateDrawElement::MakeBox(Elements, Layer + Depth,
				MakeHudLocalBoxGeometry(Hud, Rect.GetTopLeft(), Rect.GetSize()), Brush, ESlateDrawEffect::None, Color);
		}

		void Line(const TArray<FVector2D>& Points, const FLinearColor& Color, float Width, int32 Depth) const
		{
			FSlateDrawElement::MakeLines(Elements, Layer + Depth, Hud.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Width);
		}

		void Frame(const FSlateRect& Rect, const FLinearColor& Color, float Width, int32 Depth) const
		{
			Line({ {Rect.Left, Rect.Top}, {Rect.Right, Rect.Top}, {Rect.Right, Rect.Bottom},
				{Rect.Left, Rect.Bottom}, {Rect.Left, Rect.Top} }, Color, Width, Depth);
		}

		// Split only the shaded region. The actual icons and their drop surfaces remain visible through the holes.
		void Shade(const FSlateRect& Region, TConstArrayView<FSlateRect> Holes, const FLinearColor& Color) const
		{
			if (Region.IsEmpty()) return;
			if (Holes.IsEmpty())
			{
				Box(Region, Color, 1);
				return;
			}
			const FSlateRect Hole = Region.IntersectionWith(Holes[0]);
			const auto Remaining = Holes.RightChop(1);
			if (Hole.IsEmpty())
			{
				Shade(Region, Remaining, Color);
				return;
			}
			Shade(FSlateRect(Region.Left, Region.Top, Region.Right, Hole.Top), Remaining, Color);
			Shade(FSlateRect(Region.Left, Hole.Bottom, Region.Right, Region.Bottom), Remaining, Color);
			Shade(FSlateRect(Region.Left, Hole.Top, Hole.Left, Hole.Bottom), Remaining, Color);
			Shade(FSlateRect(Hole.Right, Hole.Top, Region.Right, Hole.Bottom), Remaining, Color);
		}

		void Spotlight(const FSlateRect& Rect, const FLinearColor& Color, bool bPrimary) const
		{
			if (Rect.IsEmpty()) return;
			Frame(Rect, TrainingInk, bPrimary ? 9.f : 7.f, 4);
			Frame(Rect, Color, bPrimary ? 4.5f : 3.f, 5);
			if (bPrimary)
			{
				Frame(Rect.ExtendBy(FMargin(4.f + Pulse * 4.f)), Color.CopyWithNewOpacity(.65f - .32f * Pulse), 2.f, 5);
			}
		}

		void Keycap(const FSlateRect& Rect, bool bPressNow) const
		{
			if (Rect.IsEmpty()) return;
			const FSlateRect Rim = Rect.ExtendBy(FMargin(1.5f));
			if (bPressNow)
				Frame(Rim.ExtendBy(FMargin(2.f + 2.f * Pulse)), TrainingSourceColor.CopyWithNewOpacity(.68f - .28f * Pulse), 2.f, 5);
			Frame(Rim, TrainingInk, bPressNow ? 5.f : 3.5f, 5);
			Frame(Rim, bPressNow ? TrainingSourceColor : TrainingTargetColor, bPressNow ? 2.8f : 1.75f, 6);
		}

		void Arrow(const FSlateRect& From, const FSlateRect& To) const
		{
			const FVector2D Direction = (FVector2D(To.GetCenter()) - FVector2D(From.GetCenter())).GetSafeNormal();
			const FVector2D Start = TrainingRectEdge(From, Direction) + Direction * 10.;
			const FVector2D End = TrainingRectEdge(To, -Direction) - Direction * 10.;
			if (FVector2D::DotProduct(End - Start, Direction) < 30.) return;
			const FVector2D Side(-Direction.Y, Direction.X);
			Line({ Start, End }, TrainingInk, 8.f, 2);
			Line({ Start, End }, TrainingTargetColor, 3.f, 3);
			auto Chevron = [&](const FVector2D& Tip, double Length, const FLinearColor& Color)
			{
				const FVector2D Base = Tip - Direction * Length;
				const TArray<FVector2D> Points{ Base + Side * Length * .65, Tip, Base - Side * Length * .65 };
				Line(Points, TrainingInk, 8.f, 3);
				Line(Points, Color, 4.f, 4);
			};
			Chevron(End, 18., TrainingTargetColor);
			Chevron(FMath::Lerp(Start + Direction * 10., End, static_cast<double>(Phase)), 11., FLinearColor::White);
		}

		void Text(const FText& Value, const FSlateFontInfo& Font, FVector2D Size, FVector2D At, FLinearColor Color) const
		{
			FSlateDrawElement::MakeText(Elements, Layer + 8, MakeHudLocalBoxGeometry(Hud, At, Size), Value, Font, ESlateDrawEffect::None, Color);
		}

		FSlateRect Caption(const FSlateRect& Focus, const FText& Value, const FLinearColor& Color, bool bAbove) const
		{
			if (Focus.IsEmpty() || Value.IsEmpty()) return FSlateRect();
			const auto Font = TunaSweeperUIFont::MakeFont(nullptr, 16, ETunaSweeperUIFontWeight::Bold);
			const FVector2D TextSize = Measure.Measure(Value, Font);
			const FVector2D BoxSize = TextSize + FVector2D(20, 8);
			const FVector2D ViewSize = Hud.GetLocalSize();
			const double Above = Focus.Top - BoxSize.Y - 11.;
			const double Below = Focus.Bottom + 11.;
			const double Y = (bAbove && Above >= 5.) || Below + BoxSize.Y > ViewSize.Y - 5. ? Above : Below;
			const FVector2D At(
				FMath::Clamp(Focus.GetCenter().X - BoxSize.X * .5, 5., FMath::Max(5., ViewSize.X - BoxSize.X - 5.)),
				FMath::Clamp(Y, 5., FMath::Max(5., ViewSize.Y - BoxSize.Y - 5.)));
			const FSlateRect Bounds = FSlateRect::FromPointAndExtent(At, BoxSize);
			Box(Bounds, Color, 7, 4.f);
			Text(Value, Font, TextSize, At + FVector2D(10, 4), TrainingInk);
			return Bounds;
		}

		void PressedLeftMouse(const FVector2D& At, float Scale) const
		{
			const FVector2D Size = FVector2D(32, 44) * Scale;
			const FSlateRect Body = FSlateRect::FromPointAndExtent(At, Size);
			Box(Body, TrainingInk, 8, 14.f * Scale);
			const FSlateRect Inside = Body.InsetBy(FMargin(2.6f * Scale));
			Box(Inside, FLinearColor::White, 8, 11.5f * Scale);
			const float Middle = Body.GetCenter().X;
			const float Split = Body.Top + 23.f * Scale;
			const FSlateRect Left(Inside.Left, Inside.Top, Middle, Split);
			Elements.PushClip(FSlateClippingZone(MakeHudLocalBoxGeometry(Hud, Left.GetTopLeft(), Left.GetSize())));
			Box(Inside, FLinearColor(.035f, .29f, .33f), 8, 11.5f * Scale);
			Elements.PopClip();
			Line({ {Middle, Inside.Top}, {Middle, Split} }, TrainingInk, 2.f * Scale, 8);
			Line({ {Inside.Left, Split}, {Inside.Right, Split} }, TrainingInk, 2.f * Scale, 8);
			const FSlateRect Wheel(Middle - 3.7f * Scale, Inside.Top + 6.f * Scale, Middle + 3.7f * Scale, Inside.Top + 17.f * Scale);
			Box(Wheel, TrainingInk, 8, 3.7f * Scale);
			Box(Wheel.InsetBy(FMargin(1.8f * Scale)), FLinearColor::White, 8, 2.f * Scale);
		}

		void Action(const FText& Key, bool bDrawMouse, const FText& ActionText, const FSlateRect& Shortcuts) const
		{
			if (ActionText.IsEmpty()) return;
			const FVector2D View = Hud.GetLocalSize();
			auto Font = TunaSweeperUIFont::MakeFont(nullptr, 22, ETunaSweeperUIFontWeight::Bold);
			const FVector2D NaturalKey = bDrawMouse ? FVector2D(32, 44) : FVector2D(Measure.Measure(Key, Font));
			const FVector2D NaturalAction = Measure.Measure(ActionText, Font);
			const double NaturalWidth = NaturalKey.X + NaturalAction.X + 82.;
			const double Fit = FMath::Clamp((View.X - 24.) / NaturalWidth, .1, 1.);
			Font.Size = FMath::Max(1, FMath::FloorToInt(Font.Size * Fit));
			const FVector2D LabelSize = Measure.Measure(ActionText, Font);
			const FVector2D KeySize = bDrawMouse ? NaturalKey * Fit : FVector2D(Measure.Measure(Key, Font));
			const double KeyWidth = bDrawMouse ? KeySize.X : (Key.IsEmpty() ? 0. : FMath::Max(42. * Fit, KeySize.X + 16. * Fit));
			const double Gap = KeyWidth > 0. ? 14. * Fit : 0.;
			const double Height = FMath::Max(LabelSize.Y, KeySize.Y) + 18. * Fit;
			const FVector2D Size(KeyWidth + Gap + LabelSize.X + 32. * Fit, Height);
			const double CenterX = Shortcuts.IsEmpty() ? View.X * .5 : Shortcuts.GetCenter().X;
			const double RowTop = Shortcuts.IsEmpty() ? View.Y - 90. : Shortcuts.Top;
			const FVector2D At(FMath::Clamp(CenterX - Size.X * .5, 6., FMath::Max(6., View.X - Size.X - 6.)), FMath::Max(6., RowTop - 12. - Height));
			const FSlateRect Plate = FSlateRect::FromPointAndExtent(At, Size);
			Box(Plate.ExtendBy(FMargin(1.5f)), FLinearColor(.16f, .46f, .67f), 5, 10.f);
			const float H = static_cast<float>(Height);
			FSlateDrawElement::MakeGradient(Elements, Layer + 6, MakeHudLocalBoxGeometry(Hud, At, Size),
				{{FVector2f(0, 0), FLinearColor(.91f, .98f, 1.f)},
				 {FVector2f(0, H * .12f), FLinearColor(.65f, .91f, 1.f)},
				 {FVector2f(0, H * .46f), FLinearColor(.47f, .80f, .98f)},
				 {FVector2f(0, H * .52f), FLinearColor(.31f, .67f, .92f)},
				 {FVector2f(0, H), FLinearColor(.58f, .88f, .99f)}},
				Orient_Horizontal, ESlateDrawEffect::None, FVector4f(9.f, 9.f, 9.f, 9.f));
			const double X = At.X + 16. * Fit;
			if (bDrawMouse)
			{
				PressedLeftMouse(FVector2D(X, At.Y + (Size.Y - KeySize.Y) * .5), Fit);
			}
			else if (!Key.IsEmpty())
			{
				const FSlateRect Keycap(X, At.Y + 6. * Fit, X + KeyWidth, At.Y + Size.Y - 6. * Fit);
				Box(Keycap, FLinearColor(.25f, .29f, .32f), 7, 5.f);
				Box(Keycap.InsetBy(FMargin(1.5f * Fit)), FLinearColor(.88f, .91f, .92f), 7, 4.f);
				Text(Key, Font, KeySize, FVector2D(Keycap.GetCenter()) - KeySize * .5, TrainingInk);
			}
			Text(ActionText, Font, LabelSize, FVector2D(X + KeyWidth + Gap, At.Y + (Size.Y - LabelSize.Y) * .5), TrainingInk);
		}
	};
}

UTunaSweeperItemThumbnailSlotWidget* UTunaSweeperGameHudWidget::FindTrainingSlotWidget(const FTunaSweeperItemSlotReference& SlotRef) const
{
	if (ActiveHudMode != ETunaSweeperHudMode::Inventory || !SlotRef.IsValid()) return nullptr;
	if (SlotRef.Source == ETunaSweeperItemSlotSource::UsableQuickSlot)
	{
		return InventoryQuickSlotPanel && InventoryQuickSlotPanel->IsVisible() && InventoryQuickSlotWidgets.IsValidIndex(SlotRef.SlotIndex)
			? InventoryQuickSlotWidgets[SlotRef.SlotIndex].Get() : nullptr;
	}
	const UTileView* View = InventoryAreaWidget ? InventoryAreaWidget->GetSlotView(SlotRef.Source) : nullptr;
	return View && View->IsVisible() ? View->GetEntryWidgetFromItem<UTunaSweeperItemThumbnailSlotWidget>(View->GetItemAt(SlotRef.SlotIndex)) : nullptr;
}

void UTunaSweeperGameHudWidget::UpdateTrainingRadioPosition() const
{
	if (!TrainingRadioRow || !TrainingRadioRow->IsVisible()) return;
	const auto* CanvasSlot = Cast<UCanvasPanelSlot>(TrainingRadioRow->Slot);
	if (!CanvasSlot) return;
	const FGeometry& Hud = GetPaintSpaceGeometry();
	const FVector2D View = Hud.GetLocalSize();
	const FVector2D Desired = TrainingRadioRow->GetDesiredSize();
	const UWidget* Panel = InventoryAreaWidget ? InventoryAreaWidget->GetInventoryPanel() : nullptr;
	const FSlateRect Bag = TrainingWidgetRect(Panel, Hud);
	FVector2D Translation = FVector2D::ZeroVector;
	double Scale = 1.;
	if (ActiveHudMode == ETunaSweeperHudMode::Inventory && !Bag.IsEmpty() && Desired.GetMin() > 0.)
	{
		constexpr double Gap = 20.;
		const FSlateRect Shortcuts = TrainingWidgetRect(InventoryQuickSlotPanel, Hud);
		const double Left = FMath::Clamp(Bag.Right + Gap, Gap, FMath::Max(Gap, View.X - Gap - 1.));
		// Leave room above the shortcut panel for the active input banner.
		const double Bottom = Shortcuts.IsEmpty() ? View.Y - Gap : Shortcuts.Top - 96.;
		Scale = FMath::Clamp(FMath::Min((View.X - Gap - Left) / Desired.X, (Bottom - Gap) / Desired.Y), .01, 1.);
		const FVector2D Size = Desired * Scale;
		const FVector2D Min(Left, Gap);
		const FVector2D Max = FVector2D::Max(Min, FVector2D(View.X - Gap, Bottom) - Size);
		const FVector2D Ideal = (View - Size) * .5;
		const FVector2D Centered = FVector2D::Min(FVector2D::Max(Ideal, Min), Max);
		FSlateRect Source, Target;
		const auto* Controller = GetOwningPlayer<ATunaSweeperPlayerController>();
		if (Controller)
		{
			const auto& Prompt = Controller->GetVRTrainingInputPrompt();
			if (Prompt.Kind == EVRTutorialInputKind::DragToQuickSlot)
			{
				Source = TrainingWidgetRect(FindTrainingSlotWidget(Prompt.Source), Hud);
				Target = TrainingWidgetRect(FindTrainingSlotWidget(Prompt.Target), Hud);
			}
		}
		const FSlateRect External = ExternalPanelWidget && ExternalPanelWidget->GetExternalPanelMode() != ETunaSweeperHudExternalPanelMode::None
			? TrainingWidgetRect(ExternalPanelWidget, Hud) : FSlateRect();
		const double CollisionCost = View.SizeSquared();
		FVector2D Best = Centered;
		double BestScore = TNumericLimits<double>::Max();
		// Try the center, then the edges of the remaining space. Prefer a clear drag path even when it runs diagonally.
		for (const double X : {Centered.X, Min.X, Max.X})
		{
			for (const double Y : {Centered.Y, Min.Y, Max.Y})
			{
				const FVector2D At(X, Y);
				const FSlateRect Bounds = FSlateRect::FromPointAndExtent(At, Size).ExtendBy(FMargin(12.f));
				double Score = (At - Ideal).SizeSquared() + Bounds.IntersectionWith(External).GetArea() * 3.;
				if (!Source.IsEmpty() && !Target.IsEmpty() &&
					FMath::LineBoxIntersection2D(FBox2D(Bounds.GetTopLeft(), Bounds.GetBottomRight()), FVector2D(Source.GetCenter()), FVector2D(Target.GetCenter())))
				{
					Score += CollisionCost;
				}
				if (!Bounds.IntersectionWith(Source).IsEmpty() || !Bounds.IntersectionWith(Target).IsEmpty())
					Score += CollisionCost * 2.;
				if (Score < BestScore)
				{
					BestScore = Score;
					Best = At;
				}
			}
		}
		// Convert the chosen top-left back into a render offset from the authored canvas anchor.
		const FVector2D Authored = CanvasSlot->GetAnchors().Minimum * View + CanvasSlot->GetPosition() - CanvasSlot->GetAlignment() * Desired;
		Translation = Best - Authored - TrainingRadioRow->GetRenderTransformPivot() * (Desired - Size);
	}
	FWidgetTransform Transform = TrainingRadioRow->GetRenderTransform();
	if (!Transform.Translation.Equals(Translation, .2) || !Transform.Scale.Equals(FVector2D(Scale), .001))
	{
		Transform.Translation = Translation;
		Transform.Scale = FVector2D(Scale);
		TrainingRadioRow->SetRenderTransform(Transform);
	}
}

void UTunaSweeperGameHudWidget::RevealTrainingDragSource() const
{
	const auto* Controller = GetOwningPlayer<ATunaSweeperPlayerController>();
	if (!Controller || !InventoryAreaWidget || ActiveHudMode != ETunaSweeperHudMode::Inventory) return;
	const auto& Prompt = Controller->GetVRTrainingInputPrompt();
	if (Prompt.Kind != EVRTutorialInputKind::DragToQuickSlot) return;
	auto* View = InventoryAreaWidget->GetSlotView(Prompt.Source.Source);
	auto* Item = View ? View->GetItemAt(Prompt.Source.SlotIndex) : nullptr;
	if (!Item) return;
	const auto* Entry = View->GetEntryWidgetFromItem(Item);
	if (!Entry || !View->GetCachedGeometry().GetRenderBoundingRect().ContainsPoint(Entry->GetCachedGeometry().GetRenderBoundingRect().GetCenter()))
	{
		View->RequestScrollItemIntoView(Item);
	}
}

FText UTunaSweeperGameHudWidget::GetHudKeyText(const FKey& Key) const
{
	if (!Key.IsValid()) return FText::GetEmpty();
	FName Name;
	if (Key == EKeys::LeftMouseButton) Name = TEXT("ui.training.key.mouse_left");
	else if (Key == EKeys::RightMouseButton) Name = TEXT("ui.training.key.mouse_right");
	else if (Key == EKeys::LeftShift) Name = TEXT("ui.training.key.shift_left");
	else if (Key == EKeys::RightShift) Name = TEXT("ui.training.key.shift_right");
	const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	return Game && !Name.IsNone() ? Game->ResolveLocalizedText(Name, FText::GetEmpty()) : Key.GetDisplayName(false);
}

void UTunaSweeperGameHudWidget::RefreshWeaponKeyLabels()
{
	const auto* Controller = GetOwningPlayer<ATunaSweeperPlayerController>();
	if (!QuickSlotBarWidget || !Controller) return;
	auto KeyLabel = [this](const TArray<FKey>& Keys)
	{
		return Keys.IsEmpty() ? FText::GetEmpty() : GetHudKeyText(Keys[0]);
	};
	QuickSlotBarWidget->SetWeaponKeyLabels(KeyLabel(Controller->GetQuickSlotKeys(1)),
		KeyLabel(Controller->GetQuickSlotKeys(2)), KeyLabel(Controller->GetAmmoSelectKeys()));
}

void UTunaSweeperGameHudWidget::DrawTrainingInput(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32& Layer) const
{
	auto* Controller = GetOwningPlayer<ATunaSweeperPlayerController>();
	const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!Controller || !Game) return;
	const auto& Prompt = Controller->GetVRTrainingInputPrompt();
	if (Prompt.Kind == EVRTutorialInputKind::None) return;

	const FSlateRect Screen(FVector2D::ZeroVector, Geometry.GetLocalSize());
	const float Phase = FMath::Frac(FSlateApplication::Get().GetCurrentTime() * .72);
	const FTrainingPromptPaint Paint{Geometry, Elements, Layer, Phase, FMath::Square(FMath::Sin(Phase * PI)),
		*FSlateApplication::Get().GetRenderer()->GetFontMeasureService()};
	const bool bDrag = Prompt.Kind == EVRTutorialInputKind::DragToQuickSlot;
	const bool bHolding = bDrag && IsDraggingTrainingSource(Prompt.Source);
	FSlateRect Source;
	FSlateRect Target;
	FWeaponSlotKeycapGeometry Keycaps;
	if (bDrag)
	{
		Source = TrainingWidgetRect(FindTrainingSlotWidget(Prompt.Source), Geometry);
		if (const auto* View = InventoryAreaWidget ? InventoryAreaWidget->GetSlotView(Prompt.Source.Source) : nullptr)
		{
			Source = Source.IntersectionWith(TrainingWidgetRect(View, Geometry));
		}
		Target = TrainingWidgetRect(FindTrainingSlotWidget(Prompt.Target), Geometry);
	}
	else if (Prompt.Kind == EVRTutorialInputKind::Interact && Prompt.Interactable.IsValid())
	{
		FVector2D Position;
		if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, Prompt.Interactable->GetInteractionLocation(), Position, true))
		{
			const FGeometry PlayerScreen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
			const FVector2D Center = GetTickSpaceGeometry().AbsoluteToLocal(PlayerScreen.LocalToAbsolute(Position));
			Target = FSlateRect(Center - FVector2D(48, 44), Center + FVector2D(48, 44)).IntersectionWith(Screen);
		}
	}
	else if (QuickSlotBarWidget && QuickSlotBarWidget->IsVisible())
	{
		int32 SlotNumber = INDEX_NONE;
		if (Prompt.Kind == EVRTutorialInputKind::UseQuickSlot && Prompt.Target.IsValid())
			SlotNumber = Prompt.Target.SlotIndex + InventoryQuickSlotFirstNumber;
		else if (Prompt.Target.Source == ETunaSweeperItemSlotSource::Equipment && Prompt.Target.IsValid())
			SlotNumber = Prompt.Target.SlotIndex + 1;
		if (SlotNumber > 0)
		{
			const FName BackgroundName(*FString::Printf(TEXT("QuickSlot%dBackground"), SlotNumber));
			Target = TrainingWidgetRect(QuickSlotBarWidget->GetWidgetFromName(BackgroundName), Geometry);
			if (SlotNumber <= 2)
				Keycaps = QuickSlotBarWidget->GetVisibleWeaponKeycaps(SlotNumber, Geometry);
		}
	}

	if (Prompt.bRequired)
	{
		TArray<FSlateRect, TInlineAllocator<10>> Holes;
		if (!Source.IsEmpty()) Holes.Add(Source);
		if (!Target.IsEmpty()) Holes.Add(Target);
		for (const FSlateRect& Part : {Keycaps.WeaponKey, Keycaps.AmmoType, Keycaps.AmmoKey, Keycaps.SelectorKey})
			if (!Part.IsEmpty()) Holes.Add(Part);
		if (TrainingRadioRow && TrainingRadioRow->IsVisible())
		{
			auto KeepReadable = [&](const UWidget* Part, bool bFitText = false)
			{
				const FSlateRect Area = TrainingWidgetRect(Part, Geometry, bFitText);
				if (!Area.IsEmpty()) Holes.Add(Area);
			};
			KeepReadable(TrainingRadioPortrait);
			KeepReadable(TrainingRadioSpeaker, true);
			if (TrainingRadioBubble)
			{
				KeepReadable(TrainingRadioBubble->GetWidgetFromName(TEXT("BodyBox")));
				KeepReadable(TrainingRadioBubble->GetWidgetFromName(TEXT("TailBox")));
			}
		}
		Paint.Shade(Screen, Holes, FLinearColor(.005f, .012f, .020f, bDrag && !Source.IsEmpty() && !Target.IsEmpty() ? .68f : .22f));
	}

	FSlateRect Shortcuts;
	if (ActiveHudMode == ETunaSweeperHudMode::Inventory && InventoryQuickSlotPanel && InventoryQuickSlotPanel->IsVisible())
	{
		Shortcuts = TrainingWidgetRect(InventoryQuickSlotPanel, Geometry);
	}
	else if (QuickSlotBarWidget && QuickSlotBarWidget->IsVisible())
	{
		Shortcuts = TrainingWidgetRect(QuickSlotBarWidget->GetWidgetFromName(TEXT("SlotRow")), Geometry);
		const FSlateRect FirstSlot = TrainingWidgetRect(QuickSlotBarWidget->GetWidgetFromName(TEXT("QuickSlot1Background")), Geometry);
		if (!Shortcuts.IsEmpty() && !FirstSlot.IsEmpty()) Shortcuts.Top = FirstSlot.Top;
		const FSlateRect AmmoChoices = TrainingWidgetRect(QuickSlotBarWidget->GetWidgetFromName(TEXT("AmmoSelectorPanel")), Geometry);
		if (!Shortcuts.IsEmpty() && !AmmoChoices.IsEmpty()) Shortcuts.Top = FMath::Min(Shortcuts.Top, AmmoChoices.Top);
		if (!Shortcuts.IsEmpty() && !Keycaps.AmmoKey.IsEmpty()) Shortcuts.Top = FMath::Min(Shortcuts.Top, Keycaps.AmmoKey.Top);
	}
	if (bDrag)
	{
		if (!Source.IsEmpty() && !Target.IsEmpty()) Paint.Arrow(Source, Target);
		Paint.Spotlight(Source, TrainingSourceColor, !bHolding);
		Paint.Spotlight(Target, TrainingTargetColor, bHolding);
		const bool bSourceAbove = Source.GetCenter().Y <= Target.GetCenter().Y;
		Paint.Caption(Source, Game->ResolveLocalizedText(TEXT("ui.training.food.source"), FText::GetEmpty()), TrainingSourceColor, bSourceAbove);
		FFormatNamedArguments Args;
		Args.Add(TEXT("Slot"), FText::AsNumber(Prompt.Target.SlotIndex + InventoryQuickSlotFirstNumber));
		const FText To = FText::Format(Game->ResolveLocalizedText(TEXT("ui.training.food.target"), FText::GetEmpty()), Args);
		const FSlateRect TargetCaption = Paint.Caption(Target, To, TrainingTargetColor, !bSourceAbove);
		if (!Shortcuts.IsEmpty() && !TargetCaption.IsEmpty()) Shortcuts.Top = FMath::Min(Shortcuts.Top, TargetCaption.Top);
	}
	else
	{
		const bool bSelectWeapon = Prompt.Kind == EVRTutorialInputKind::SelectWeapon;
		const bool bSelectAmmo = Prompt.Kind == EVRTutorialInputKind::AmmoSelect;
		Paint.Spotlight(Target, TrainingTargetColor, Keycaps.WeaponKey.IsEmpty());
		Paint.Keycap(Keycaps.WeaponKey, bSelectWeapon);
		Paint.Keycap(Keycaps.AmmoKey, bSelectAmmo);
		Paint.Keycap(Keycaps.SelectorKey, bSelectAmmo);
	}
	const FKey Key = bDrag ? EKeys::LeftMouseButton : (Prompt.Keys.IsEmpty() ? EKeys::Invalid : Prompt.Keys[0]);
	Paint.Action(GetHudKeyText(Key), Key == EKeys::LeftMouseButton,
		Game->ResolveLocalizedText(TrainingActionKey(Prompt.Kind, bHolding), FText::GetEmpty()), Shortcuts);
	Layer += 8;
}
