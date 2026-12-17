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
	const FLinearColor Paper(.99f, .97f, .9f), Alert(1.f, .39f, .27f);

	// Layout and text use the same reference units. Hit testing and world lines use viewport pixels.
	struct FPainter
	{
		UCanvas* Canvas;
		FSlateFontMeasure& Measure;
		double Scale;
		FCanvasTriangleItem Shape{FCanvasUVTri{}, GWhiteTexture};

		const FRetreatBuildMenu* Clip = nullptr;
		FCanvasTriangleItem Clipped{FCanvasUVTri{}, GWhiteTexture};

		// Clip the artwork and the rounded frames at exactly the same two edges. Splitting
		// at the fade stops lets the GPU interpolate alpha without a dark overlay on the scene.
		void Submit()
		{
			if (!Clip)
			{
				Canvas->DrawItem(Shape);
				return;
			}
			struct FPoint
			{
				FVector2D Pos, UV;
				FLinearColor Tint;
			};
			using FPolygon = TArray<FPoint, TInlineAllocator<6>>;
			const auto Cut = [](const FPolygon& Input, FPolygon& Out, double Y, bool KeepBelow)
			{
				Out.Reset();
				if (Input.IsEmpty()) return;
				FPoint A = Input.Last();
				for (const FPoint& B : Input)
				{
					if ((A.Pos.Y < Y) != (B.Pos.Y < Y))
					{
						const double U = (Y - A.Pos.Y) / (B.Pos.Y - A.Pos.Y);
						Out.Add({FMath::Lerp(A.Pos, B.Pos, U), FMath::Lerp(A.UV, B.UV, U),
						         FMath::Lerp(A.Tint, B.Tint, float(U))});
					}
					if ((B.Pos.Y >= Y) == KeepBelow) Out.Add(B);
					A = B;
				}
			};
			Clipped.Texture = Shape.Texture;
			Clipped.BlendMode = SE_BLEND_Translucent;
			Clipped.TriangleList.Reset();
			const double Stops[] = {Clip->Top, Clip->Top + FMath::Min(Clip->Fade, Clip->Offset),
			                        Clip->Bottom - FMath::Min(Clip->Fade, Clip->Range() - Clip->Offset), Clip->Bottom};
			FPolygon Source, Lower, Band;
			for (const FCanvasUVTri& T : Shape.TriangleList)
			{
				Source.Reset();
				Source.Add({T.V0_Pos, T.V0_UV, T.V0_Color});
				Source.Add({T.V1_Pos, T.V1_UV, T.V1_Color});
				Source.Add({T.V2_Pos, T.V2_UV, T.V2_Color});
				for (int32 I = 1; I < UE_ARRAY_COUNT(Stops); ++I)
				{
					if (Stops[I] <= Stops[I - 1]) continue;
					Cut(Source, Lower, Stops[I - 1] * Scale, true);
					Cut(Lower, Band, Stops[I] * Scale, false);
					for (FPoint& V : Band)
						V.Tint.A *= Clip->Opacity(FMath::Clamp(V.Pos.Y / Scale, Clip->Top, Clip->Bottom));
					for (int32 J = 2; J < Band.Num(); ++J)
					{
						auto& Face = Clipped.TriangleList.AddDefaulted_GetRef();
						Face.V0_Pos = Band[0].Pos;
						Face.V1_Pos = Band[J - 1].Pos;
						Face.V2_Pos = Band[J].Pos;
						Face.V0_UV = Band[0].UV;
						Face.V1_UV = Band[J - 1].UV;
						Face.V2_UV = Band[J].UV;
						Face.V0_Color = Band[0].Tint;
						Face.V1_Color = Band[J - 1].Tint;
						Face.V2_Color = Band[J].Tint;
					}
				}
			}
			if (!Clipped.TriangleList.IsEmpty()) Canvas->DrawItem(Clipped);
		}

		void Icon(UTexture2D* Atlas, FVector2D Start, double Size, FVector2D UV, FVector2D UVSize)
		{
			if (!Atlas || !Atlas->GetResource()) return;
			Shape.Texture = Atlas->GetResource();
			Shape.BlendMode = SE_BLEND_Translucent;
			Shape.TriangleList.SetNum(2);
			for (int32 I = 0; I < 2; ++I)
			{
				const FVector2D Corner = I ? FVector2D(1., 0.) : FVector2D(0., 1.);
				auto& Face = Shape.TriangleList[I];
				Face.V0_Pos = (Start + Corner * Size) * Scale;
				Face.V1_Pos = (Start + FVector2D(Size) * I) * Scale;
				Face.V2_Pos = (Start + FVector2D(Size) * (1 - I)) * Scale;
				Face.V0_UV = UV + Corner * UVSize;
				Face.V1_UV = UV + UVSize * I;
				Face.V2_UV = UV + UVSize * (1 - I);
				Face.V0_Color = Face.V1_Color = Face.V2_Color = FLinearColor::White;
			}
			Submit();
			Shape.Texture = GWhiteTexture;
		}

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
			if (Clip)
			{
				const double Margin = FMath::Min(Y - Clip->Top, Clip->Bottom - Y);
				Color.A *= Clip->Opacity(Y) * FMath::Clamp((Margin - H * .5) / (H * .5), 0., 1.);
				if (Color.A <= .001f) return;
			}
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
			Submit();
		}

		void Mouse(double X, double Y)
		{
			Panel(X - 8, Y - 12, 16, 24, 8, FLinearColor::Transparent, Mint, 1.7);
			Panel(X - 1.5, Y - 8, 3, 8, 1.5, Mint);
		}

		void Keycap(double X, double Y, double W, const FString& Key)
		{
			Panel(X, Y - 12, W, 24, 6, FLinearColor(.12f, .22f, .235f, .86f));
			Text(Key, X + W * .5, Y, W - 5, 17, Paper);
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
	const bool bError = !Draft.Error.IsNone() && (Drag.IsSet() || LastPreviewTool != ERetreatTool::Passive);

	using E = ERetreatTool;
	constexpr int32 Tools = static_cast<int32>(E::Undo);
	constexpr int32 Actions = static_cast<int32>(E::Passive);
	PartsMenu.Resize(Scale, H);
	const int32 Hovered = ButtonAtMouse();
	Buttons.Init(FBox2D(ForceInit), Actions);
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
	                              TEXT("erase"), TEXT("stairs"), TEXT("upper"), TEXT("dirt_path"), TEXT("stone_path"),
	                              TEXT("fence"), TEXT("bed"),    TEXT("bush"),  TEXT("flowers")};
	static const FName Hints[] = {TEXT("floor_hint"),  TEXT("deck_hint"),   TEXT("opening_hint"), TEXT("opening_hint"),
	                              TEXT("wall_hint"),   TEXT("erase_level"), TEXT("stairs_hint"),  TEXT("upper_hint"),
	                              TEXT("path_hint"),   TEXT("stone_hint"),  TEXT("fence_hint"),   TEXT("garden_hint"),
	                              TEXT("garden_hint"), TEXT("garden_hint")};
	static_assert(UE_ARRAY_COUNT(Names) == Tools && UE_ARRAY_COUNT(Hints) == Tools);
	using Menu = FRetreatBuildMenu;
	auto DrawCard = [&](E Part, double X, double Y)
	{
		const int32 Index = int32(Part);
		const bool bSelected = Tool == Part, bHover = Hovered == Index;
		const auto Accent = Part == E::Erase ? Alert : Gold;
		P.Panel(X, Y + 3, Menu::Width, Menu::Height, 16, FLinearColor(0, 0, 0, .22f));
		P.Panel(X, Y, Menu::Width, Menu::Height, 16,
		        bSelected ? Selected
		        : bHover  ? Hover
		                  : Ink,
		        bSelected ? Accent
		        : bHover  ? Mint
		                  : Edge,
		        bSelected ? 2.6 : 1.2);
		const bool bGarden = Part >= E::Fence;
		const bool bPath = Part == E::DirtPath || Part == E::StonePath;
		auto* Atlas = bGarden ? GardenAtlas.Get() : bPath ? PathAtlas.Get() : ToolAtlas.Get();
		const int32 Cell = Index - (bGarden ? int32(E::Fence) : bPath ? int32(E::DirtPath) : 0);
		const int32 Columns = bGarden || bPath ? 2 : 4;
		const FVector2D UVSize(1. / Columns, bPath ? 1. : .5);
		const FVector2D UV = FVector2D(Cell % Columns, Cell / Columns) * UVSize;
		const double Size = bSelected ? 74 : 70;
		P.Icon(Atlas, {X + (Menu::Width - Size) * .5, Y + 39 - Size * .5}, Size, UV, UVSize);
		P.Text(Local(Names[Index]).ToString(), X + Menu::Width * .5, Y + 83, Menu::Width - 12, 20,
		       bSelected ? Accent : Paper);
	};

	for (int32 I = 0; I < Menu::Count; ++I)
	{
		const double Y = PartsMenu.RowY(I);
		if (Y >= PartsMenu.Bottom || Y + Menu::Height + 4 < Menu::Top) continue;
		if (Y < Menu::Top + Menu::Fade || Y + Menu::Height + 4 > PartsMenu.Bottom - Menu::Fade) P.Clip = &PartsMenu;
		DrawCard(Menu::Parts[I], Menu::Left, Y);
		P.Clip = nullptr;
	}
	if (PartsMenu.Range() > 0)
	{
		P.Panel(Menu::Track - 2, Menu::Top, 4, PartsMenu.Bottom - Menu::Top, 2, FLinearColor(.02f, .04f, .04f, .36f));
		P.Panel(Menu::Track - 2.5, PartsMenu.ThumbY(), 5, PartsMenu.ThumbSize(), 2.5,
		        PartsMenu.Grab.IsSet() ? Gold : FLinearColor(.47f, .84f, .76f, .83f));
	}
	const double RightX = W - Menu::Left - Menu::Width;
	HitBox(RightX, Menu::Top, Menu::Width, Menu::Height, E::Erase);
	DrawCard(E::Erase, RightX, Menu::Top);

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
	const double Width = FMath::Clamp(P.Width(Help, 20) + 54, 190., W - 2 * (Menu::Track + 20.));
	HitBox((W - Width) * .5, H - 64, Width, 46);
	P.Panel((W - Width) * .5, H - 64, Width, 46, 20, Ink, bError || bNotice ? Alert : Edge, 1.4);
	P.Text(Help, W * .5, H - 41, Width - 40, 20, bError || bNotice ? Alert : Paper);
}
