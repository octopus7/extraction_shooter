#include "Retreat/RetreatBuilder.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/HUD.h"
#include "Framework/Commands/InputChord.h"
#include "Player/TunaSweeperPlayerController.h"

void ARetreatBuilder::PostRenderFor(APlayerController* OwnerPC, UCanvas* Canvas, FVector, FVector)
{
	if (!Canvas || !Canvas->Canvas || !GEngine) return;
	auto* PC = Cast<ATunaSweeperPlayerController>(OwnerPC);
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!PC || !Game || (Controller.IsValid() ? Controller.Get() != PC : !CanStart(PC))) return;

	const auto Local = [Game](FName Key)
	{
		return Game->ResolveLocalizedText(FName(*(FString(TEXT("ui.retreat.build.")) + Key.ToString())),
		                                  FText::GetEmpty());
	};
	const FLinearColor Ink(.015f, .033f, .036f, .94f), Mint(.37f, .93f, .74f), Gold(1.f, .75f, .32f);
	const FLinearColor Paper(.96f, .95f, .91f), Alert(1.f, .31f, .23f);
	const double W = Canvas->SizeX, H = Canvas->SizeY;
	if (W < 10 || H < 10) return;
	const double Scale = FMath::Clamp(FMath::Min(W / 1280., H / 720.), .63, 2.4);
	UFont* Font = GEngine->GetMediumFont();
	const auto Box = [&](double X, double Y, double Width, double Height, FLinearColor Color)
	{
		FCanvasTileItem Item(FVector2D(X, Y), FVector2D(Width, Height), Color);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	};
	const auto Text = [&](const FString& Label, double X, double Y, double Width, double Height, FLinearColor Color)
	{
		const FVector2D Pixels = Canvas->K2_TextSize(Font, Label, FVector2D(1, 1));
		if (Pixels.X <= 0 || Pixels.Y <= 0) return;
		const double Size = FMath::Min(Height / Pixels.Y, Width / Pixels.X);
		Canvas->K2_DrawText(Font, Label, FVector2D(X, Y), FVector2D(Size, Size), Color, 0, FLinearColor::Transparent,
		                    FVector2D::ZeroVector, true, true);
	};
	if (!IsEditing())
	{
		const auto Hint = Local(State && Boundary ? TEXT("entry") : TEXT("invalid_save")).ToString();
		const double Width =
		    FMath::Min(W * .64, FMath::Max(135., Canvas->K2_TextSize(Font, Hint).X * 1.6 + 32) * Scale);
		Box((W - Width) / 2, 18 * Scale, Width, 32 * Scale, Ink);
		Text(Hint, W / 2, 34 * Scale, Width - 12 * Scale, 17 * Scale, Mint);
		return;
	}

	const auto Line = [&](FVector A, FVector B, FLinearColor Color, float Width)
	{
		FVector2D P, Q;
		if (!PC->ProjectWorldLocationToScreen(A, P, true) || !PC->ProjectWorldLocationToScreen(B, Q, true)) return;
		Canvas->K2_DrawLine(P, Q, (Width + 2) * Scale, FLinearColor(.012f, .018f, .015f, .65f));
		Canvas->K2_DrawLine(P, Q, Width * Scale, Color);
	};
	for (int32 I = 0; I < Border.Num(); ++I)
		Line(Border[I], Border[(I + 1) % Border.Num()], Gold, 1.5f);
	for (int32 I = 1; I < UpperGuides.Num(); I += 2)
		Line(UpperGuides[I - 1], UpperGuides[I], Gold, 1.f);
	const bool bError = !Draft.Error.IsNone() && (Drag.IsSet() || !Draft.Lines.IsEmpty());
	const auto Stroke = bError ? Alert : Tool == ERetreatTool::Erase ? Gold : Mint;
	for (int32 I = 1; I < Draft.Lines.Num(); I += 2)
		Line(Draft.Lines[I - 1], Draft.Lines[I], Stroke, 2.f);

	const double Total = FMath::Min(W - 24 * Scale, 1190 * Scale);
	constexpr int32 Count = static_cast<int32>(ERetreatTool::Close) + 1;
	constexpr int32 UndoIndex = static_cast<int32>(ERetreatTool::Undo);
	const double Left = (W - Total) / 2., Top = H - 105 * Scale, Width = Total / Count;
	Box(Left - 4 * Scale, Top - 4 * Scale, Total + 8 * Scale, 89 * Scale, Ink);
	Box((W - 580 * Scale) * .5, 16 * Scale, 580 * Scale, 34 * Scale, Ink);
	const auto Level = Local(bUpperView ? TEXT("upper_level") : TEXT("lower_level")).ToString();
	Text(Local(TEXT("title")).ToString() + TEXT("  ·  ") + Level, W / 2 - 213 * Scale, 33 * Scale, 135 * Scale, 18 * Scale, Gold);
	Text(Local(TEXT("camera")).ToString(), W / 2 + 68 * Scale, 33 * Scale, 420 * Scale, 16 * Scale, Paper);

	const FName Keys[] = {TEXT("floor"), TEXT("deck"),  TEXT("door"), TEXT("window"),
	                      TEXT("wall"),  TEXT("erase"), TEXT("stairs"), TEXT("upper"), TEXT("undo"), TEXT("close")};
	const FName Hints[] = {TEXT("floor_hint"),   TEXT("deck_hint"), TEXT("opening_hint"),
	                       TEXT("opening_hint"), TEXT("wall_hint"), TEXT("erase_level"),
	                       TEXT("stairs_hint"), TEXT("upper_hint")};
	static_assert(UE_ARRAY_COUNT(Keys) == Count && UE_ARRAY_COUNT(Hints) == UndoIndex);
	const int32 Hover = ButtonAtMouse();
	Buttons.Reset();
	for (int32 I = 0; I < Count; ++I)
	{
		const double X = Left + I * Width;
		Buttons.Add(FBox2D(FVector2D(X, Top), FVector2D(X + Width, Top + 43 * Scale)));
		const bool bSelected = I == static_cast<int32>(Tool);
		const auto Color = bSelected    ? Mint
		                   : I == Hover ? FLinearColor(.14f, .25f, .25f)
		                                : FLinearColor(.05f, .09f, .1f);
		Box(X + 2 * Scale, Top, Width - 4 * Scale, 43 * Scale, Color);
		const FString Shortcut = I < UndoIndex    ? FString::FromInt(I + 1)
		                         : I == UndoIndex ? FInputChord(EKeys::Z, false, true, false, false).GetInputText().ToString()
		                                  : EKeys::B.GetDisplayName().ToString();
		const auto Title = Shortcut + TEXT("  ") + Local(Keys[I]).ToString();
		Text(Title, X + Width * .5, Top + 21 * Scale, Width - 14 * Scale, 17 * Scale,
		     bSelected                       ? Ink
		     : (I == UndoIndex && History.IsEmpty()) ? FLinearColor(.4f, .48f, .47f)
		                                     : Paper);
	}

	const bool bNotice = !Notice.IsNone() && NoticeUntil > GetWorld()->GetTimeSeconds();
	const auto Hint = bNotice ? Notice : bError ? Draft.Error : Hints[static_cast<int32>(Tool)];
	FString Help = Local(Hint).ToString();
	if (Draft.Dimensions.X && !bError && !bNotice)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("X"), FText::AsNumber(Draft.Dimensions.X));
		Args.Add(TEXT("Y"), FText::AsNumber(Draft.Dimensions.Y));
		Help = FText::Format(Local(TEXT("dimensions")), Args).ToString() + TEXT("     ") + Help;
	}
	if (Drag.IsSet()) Help += TEXT("     ") + Local(TEXT("cancel")).ToString();
	Text(Help, W * .5, Top + 63 * Scale, Total - 28 * Scale, 17 * Scale, (bNotice || bError) ? Alert : Paper);
}
