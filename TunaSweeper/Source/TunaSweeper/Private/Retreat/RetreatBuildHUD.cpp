#include "Retreat/RetreatBuilder.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "UI/TunaSweeperUIFont.h"
#include "Engine/Texture2D.h"
#include "Framework/Commands/InputChord.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/HUD.h"
#include "GlobalRenderResources.h"
#include "Player/TunaSweeperPlayerController.h"

namespace RetreatHUD
{
	const FLinearColor Ink(.011f, .032f, .041f, .85f), Hover(.045f, .13f, .145f, .94f),
	    Selected(.038f, .16f, .165f, .96f);
	const FLinearColor Edge(.57f, .78f, .77f, .4f), Mint(.41f, .96f, .8f), Gold(1.f, .72f, .28f);
	const FLinearColor Paper(.99f, .97f, .9f), Alert(1.f, .39f, .27f), KeyInk(.008f, .02f, .023f);

	// Layout and text use the same reference units. Hit testing and world lines use viewport pixels.
	struct FPainter
	{
		UCanvas* Canvas;
		FSlateFontMeasure& Measure;
		double Scale;
		FCanvasTriangleItem Shape{FCanvasUVTri{}, GWhiteTexture};

		FSlateFontInfo Font(double Height) const
		{
			const auto Size = FMath::Max(1, FMath::RoundToInt32(Height * Scale * .65));
			return TunaSweeperUIFont::MakeFont(nullptr, Size, ETunaSweeperUIFontWeight::Bold);
		}

		double Width(const FString& Label, double Height) const
		{
			return Measure.Measure(Label, Font(Height)).X / Scale;
		}

		void Text(const FString& Label, double X, double Y, double W, double H, FLinearColor Color) const
		{
			if (Label.IsEmpty()) return;
			const auto Info = Font(H);
			const auto Size = Measure.Measure(Label, Info);
			const double Fit = FMath::Min(1., W * Scale / FMath::Max(1., double(Size.X)));
			const auto Pos = FVector2D(X, Y) * Scale - FVector2D(Size) * Fit * .5;
			FCanvasTextItem Item(FVector2D(FMath::RoundToDouble(Pos.X), FMath::RoundToDouble(Pos.Y)),
			                     FText::FromString(Label), Info, Color);
			Item.Scale = FVector2D(Fit, Fit);
			Canvas->DrawItem(Item);
		}

		void Line(FVector2D A, FVector2D B, FLinearColor Color) const
		{
			Canvas->K2_DrawLine(A * Scale, B * Scale, 2 * Scale, Color);
		}

		// Draw a separate rim so that a translucent center never picks up its border color.
		void Panel(double X, double Y, double W, double H, double R, FLinearColor Fill,
		           FLinearColor Rim = FLinearColor::Transparent, double Thickness = 0)
		{
			constexpr int32 Arc = 6;
			Shape.TriangleList.Reset(4 * (Arc + 1) * 5);
			Shape.BlendMode = SE_BLEND_Translucent;
			auto Face = [&](FVector2D A, FVector2D B, FVector2D C, FLinearColor Tint)
			{
				auto& T = Shape.TriangleList.AddDefaulted_GetRef();
				T.V0_Pos = A * Scale;
				T.V1_Pos = B * Scale;
				T.V2_Pos = C * Scale;
				T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
				T.V0_Color = T.V1_Color = T.V2_Color = Tint;
			};
			const FVector2D Center(X + W * .5, Y + H * .5);
			FVector2D Outer(X + W - R, Y), Inner(X + W - R, Y + Thickness);
			const double Feather = .85 / Scale;
			FVector2D PrevFade = Outer - FVector2D(0, Feather);
			for (int32 I = 1; I <= 4 * (Arc + 1); ++I)
			{
				const int32 Corner = I / (Arc + 1) % 4;
				const double Angle = (Corner - 1 + double(I % (Arc + 1)) / Arc) * UE_DOUBLE_HALF_PI;
				const FVector2D Offset(FMath::Cos(Angle), FMath::Sin(Angle));
				const FVector2D Pivot(X + (Corner < 2 ? W - R : R), Y + ((Corner == 0 || Corner == 3) ? R : H - R));
				const auto A = Pivot + Offset * R, B = Pivot + Offset * (R - Thickness);
				if (Fill.A > 0) Face(Center, Inner, B, Fill);
				if (Thickness > 0)
				{
					Face(Outer, A, B, Rim);
					Face(Outer, B, Inner, Rim);
				}
				const auto Fade = A + Offset * Feather;
				const auto Tint = Thickness > 0 ? Rim : Fill;
				Face(Outer, PrevFade, Fade, Tint);
				Shape.TriangleList.Last().V1_Color.A = Shape.TriangleList.Last().V2_Color.A = 0;
				Face(Outer, Fade, A, Tint);
				Shape.TriangleList.Last().V1_Color.A = 0;
				PrevFade = Fade;
				Outer = A;
				Inner = B;
			}
			Canvas->DrawItem(Shape);
		}

		void Mouse(double X, double Y)
		{
			Panel(X - 8, Y - 12, 16, 24, 8, FLinearColor::Transparent, Mint, 1.7);
			Panel(X - 1.5, Y - 8, 3, 8, 1.5, Mint);
		}

		void Keycap(double X, double Y, double W, const FString& Key, bool bActive = false)
		{
			Panel(X, Y - 12, W, 24, 6, bActive ? Gold : FLinearColor(.12f, .22f, .235f, .86f));
			Text(Key, X + W * .5, Y, W - 5, 17, bActive ? KeyInk : Paper);
		}
	};
}

void ARetreatBuilder::PostRenderFor(APlayerController* OwnerPC, UCanvas* Canvas, FVector, FVector)
{
	using namespace RetreatHUD;
	if (!Canvas || !Canvas->Canvas || !GEngine) return;
	auto* PC = Cast<ATunaSweeperPlayerController>(OwnerPC);
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!PC || !Game || (Controller.IsValid() ? Controller.Get() != PC : !CanStart(PC))) return;
	const auto Local = [Game](FName Key)
	{
		return Game->ResolveLocalizedText(FName(*(FString(TEXT("ui.retreat.build.")) + Key.ToString())),
		                                  FText::GetEmpty());
	};

	if (Canvas->SizeX < 10 || Canvas->SizeY < 10) return;
	const double Scale = FMath::Min(Canvas->SizeX / 1200., Canvas->SizeY / 720.);
	const double W = Canvas->SizeX / Scale, H = Canvas->SizeY / Scale;
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer()) return;
	FPainter P{Canvas, *FSlateApplication::Get().GetRenderer()->GetFontMeasureService(), Scale};
	const auto Key = [](const FKey& K) { return K.GetDisplayName().ToString(); };
	if (IsWalking())
	{
		if (!CanStart(PC)) return;
		auto WalkHint = [&](double X, FName Label, const FKey& Shortcut, FLinearColor Color)
		{
			P.Panel(X, 17, 156, 44, 15, Ink, Edge, 1.35);
			P.Keycap(X + 10, 39, 26, Key(Shortcut));
			P.Text(Local(Label).ToString(), X + 95, 39, 100, 19, Color);
		};
		WalkHint(W * .5 - 161, TEXT("resume"), EKeys::V, Mint);
		WalkHint(W * .5 + 5, TEXT("close"), EKeys::B, Paper);
		return;
	}
	if (!IsEditing())
	{
		const auto Hint = Local(State && Boundary ? TEXT("entry") : TEXT("invalid_save")).ToString();
		const double Width = FMath::Clamp(P.Width(Hint, 19) + 42, 150., W * .65);
		P.Panel((W - Width) / 2, 18, Width, 40, 16, Ink, Edge, 1.3);
		P.Text(Hint, W / 2, 38, Width - 24, 19, Mint);
		return;
	}

	const auto Line = [&](FVector A, FVector B, FLinearColor Color, float Width)
	{
		FVector2D Start, End;
		if (!PC->ProjectWorldLocationToScreen(A, Start, true) || !PC->ProjectWorldLocationToScreen(B, End, true))
			return;
		Canvas->K2_DrawLine(Start, End, (Width + 2) * Scale, FLinearColor(.012f, .018f, .015f, .65f));
		Canvas->K2_DrawLine(Start, End, Width * Scale, Color);
	};
	for (int32 I = 0; I < Border.Num(); ++I)
		Line(Border[I], Border[(I + 1) % Border.Num()], Gold, 1.5f);
	for (int32 I = 1; I < UpperGuides.Num(); I += 2)
		Line(UpperGuides[I - 1], UpperGuides[I], Gold, 1.f);
	const bool bError = !Draft.Error.IsNone() && (Drag.IsSet() || !Draft.Lines.IsEmpty());
	const auto Stroke = bError ? Alert : Tool == ERetreatTool::Erase ? Gold : Mint;
	for (int32 I = 1; I < Draft.Lines.Num(); I += 2)
		Line(Draft.Lines[I - 1], Draft.Lines[I], Stroke, 2.f);

	using E = ERetreatTool;
	constexpr int32 Tools = static_cast<int32>(E::Undo);
	constexpr int32 Actions = static_cast<int32>(E::Passive);
	const int32 Hovered = ButtonAtMouse();
	Buttons.Reset();
	Buttons.SetNum(Actions);
	auto HitBox = [&](double X, double Y, double Width, double Height, E Button = E::Passive)
	{
		const FBox2D Box(FVector2D(X, Y) * Scale, FVector2D(X + Width, Y + Height) * Scale);
		if (Button == E::Passive)
			Buttons.Add(Box);
		else
			Buttons[int32(Button)] = Box;
	};
	auto Header = [&](double X, double Width, FName Name, const FString& Key, double CapWidth, E Action = E::Passive)
	{
		const bool bHot = Action != E::Passive && Hovered == int32(Action);
		const bool bDisabled = Action == E::Undo && History.IsEmpty();
		HitBox(X, 17, Width, 44, Action);
		P.Panel(X, 17, Width, 44, 15, bHot && !bDisabled ? Hover : Ink, bHot ? Mint : Edge, 1.35);
		if (!Key.IsEmpty())
			P.Keycap(X + 10, 39, CapWidth, Key);
		else if (Name == TEXT("title"))
		{
			P.Line({X + 13, 39}, {X + 24, 29}, Gold);
			P.Line({X + 24, 29}, {X + 35, 39}, Gold);
			P.Line({X + 16, 37}, {X + 16, 48}, Gold);
			P.Line({X + 32, 37}, {X + 32, 48}, Gold);
			P.Line({X + 16, 48}, {X + 32, 48}, Gold);
			P.Panel(X + 22, 41, 4, 7, 1, Gold);
		}
		else
			P.Mouse(X + 22, 39);
		P.Text(Local(Name).ToString(), X + (Width + CapWidth + 8) * .5, 39, Width - CapWidth - 30, 19,
		       bDisabled                  ? FLinearColor(.5f, .58f, .58f)
		       : Name == TEXT("title")    ? Gold
		       : Action == E::ToggleStory ? Mint
		                                  : Paper);
	};
	Header(20, 140, TEXT("title"), {}, 26);
	Header(169, 108, bUpperView ? TEXT("upper_level") : TEXT("lower_level"), Key(EKeys::Tab), 46, E::ToggleStory);
	Header(W * .5 - 305, 132, TEXT("camera_move"), Key(EKeys::W) + Key(EKeys::A) + Key(EKeys::S) + Key(EKeys::D), 62);
	Header(W * .5 - 164, 126, TEXT("camera_zoom"), {}, 24);
	Header(W * .5 - 29, 145, TEXT("camera_turn"), Key(EKeys::Q) + TEXT("/") + Key(EKeys::E), 44);
	Header(W - 463, 156, TEXT("undo"), FInputChord(EKeys::Z, false, true, false, false).GetInputText().ToString(), 61,
	       E::Undo);
	Header(W - 298, 135, TEXT("walk"), Key(EKeys::V), 26, E::Walk);
	Header(W - 154, 134, TEXT("close"), Key(EKeys::B), 26, E::Close);

	static const FName Names[] = {TEXT("floor"), TEXT("deck"),   TEXT("door"),  TEXT("window"),    TEXT("wall"),
	                              TEXT("erase"), TEXT("stairs"), TEXT("upper"), TEXT("dirt_path"), TEXT("stone_path")};
	static const FName Hints[] = {TEXT("floor_hint"), TEXT("deck_hint"),   TEXT("opening_hint"), TEXT("opening_hint"),
	                              TEXT("wall_hint"),  TEXT("erase_level"), TEXT("stairs_hint"),  TEXT("upper_hint"),
	                              TEXT("path_hint"),  TEXT("path_hint")};
	constexpr E Order[] = {E::Floor, E::Porch,  E::Stairs, E::Upper, E::DirtPath,
	                       E::Door,  E::Window, E::Finish, E::Erase, E::StonePath};
	static_assert(UE_ARRAY_COUNT(Order) == Tools && UE_ARRAY_COUNT(Names) == Tools && UE_ARRAY_COUNT(Hints) == Tools);
	constexpr double CardW = 120, CardH = 101, Gap = 10;
	for (int32 I = 0; I < Tools; ++I)
	{
		const int32 Index = int32(Order[I]);
		const double X = I < 5 ? 20 : W - 20 - CardW;
		const double Y = (H - 5 * CardH - 4 * Gap) * .5 + (I % 5) * (CardH + Gap);
		HitBox(X, Y, CardW, CardH, Order[I]);
		const bool bSelected = Tool == Order[I], bHover = Hovered == Index;
		P.Panel(X, Y + 3, CardW, CardH, 16, FLinearColor(0, 0, 0, .22f));
		P.Panel(X, Y, CardW, CardH, 16,
		        bSelected ? Selected
		        : bHover  ? Hover
		                  : Ink,
		        bSelected ? Gold
		        : bHover  ? Mint
		                  : Edge,
		        bSelected ? 2.6 : 1.2);
		const bool bPath = Order[I] == E::DirtPath || Order[I] == E::StonePath;
		auto* Atlas = bPath ? PathAtlas.Get() : ToolAtlas.Get();
		if (Atlas)
		{
			const FVector2D UVSize = bPath ? FVector2D(.5, 1) : FVector2D(.25, .5);
			const FVector2D UV =
			    bPath ? FVector2D((Index - 8) * .5, 0) : FVector2D((Index % 4) * .25, (Index / 4) * .5);
			const double Size = bSelected ? 72 : 68;
			Canvas->K2_DrawTexture(Atlas, FVector2D(X + CardW * .5 + 4 - Size * .5, Y + 40 - Size * .5) * Scale,
			                       FVector2D(Size, Size) * Scale, UV, UVSize, FLinearColor::White, BLEND_Translucent);
		}
		P.Keycap(X + 7, Y + 19, 22, FString::FromInt((Index + 1) % 10), bSelected);
		P.Text(Local(Names[Index]).ToString(), X + CardW * .5, Y + 85, CardW - 12, 20, bSelected ? Gold : Paper);
	}

	const bool bNotice = !Notice.IsNone() && NoticeUntil > GetWorld()->GetTimeSeconds();
	const auto Hint = bNotice ? Notice : bError ? Draft.Error : Hints[int32(Tool)];
	FString Help = Local(Hint).ToString();
	if (Draft.Dimensions.X && !bError && !bNotice)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("X"), FText::AsNumber(Draft.Dimensions.X));
		Args.Add(TEXT("Y"), FText::AsNumber(Draft.Dimensions.Y));
		Help = FText::Format(Local(TEXT("dimensions")), Args).ToString() + TEXT("     ") + Help;
	}
	if (Drag.IsSet()) Help += TEXT("     ") + Local(TEXT("cancel")).ToString();
	const double Width = FMath::Clamp(P.Width(Help, 20) + 54, 190., W - 80);
	HitBox((W - Width) * .5, H - 64, Width, 46);
	P.Panel((W - Width) * .5, H - 64, Width, 46, 20, Ink, bError || bNotice ? Alert : Edge, 1.4);
	P.Text(Help, W * .5, H - 41, Width - 40, 20, bError || bNotice ? Alert : Paper);
}
