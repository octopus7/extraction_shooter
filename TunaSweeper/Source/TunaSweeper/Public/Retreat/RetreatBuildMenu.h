#pragma once

#include "CoreMinimal.h"

enum class ERetreatTool : uint8
{
	Floor,
	Porch,
	Door,
	Window,
	Finish,
	Erase,
	Stairs,
	Upper,
	DirtPath,
	StonePath,
	Fence,
	Bed,
	Bush,
	Flowers,
	Undo,
	Close,
	ToggleStory,
	Walk,
	Passive
};

// The HUD, mouse hit tests and scrollbar all operate on the same column in reference pixels.
struct FRetreatBuildMenu
{
	using E = ERetreatTool;
	static constexpr E Parts[] = {E::Floor,    E::Porch,     E::Door,  E::Window, E::Finish, E::Stairs, E::Upper,
	                              E::DirtPath, E::StonePath, E::Fence, E::Bed,    E::Bush,   E::Flowers};
	static constexpr int32 Count = UE_ARRAY_COUNT(Parts);
	static_assert(Count + 1 == int32(E::Undo));

	static constexpr double Left = 20., Top = 80., Width = 112., Height = 100., Pitch = 112., Fade = 56.;
	static constexpr double Track = Left + Width + 12., Content = (Count - 1) * Pitch + Height;
	double Bottom = 700., Offset = 0., Goal = 0., Scale = 1.;
	TOptional<double> Grab;

	double Range() const
	{
		return FMath::Max(0., Content - (Bottom - Top));
	}
	double RowY(int32 Row) const
	{
		return Top + Row * Pitch - Offset;
	}
	double ThumbSize() const
	{
		return FMath::Square(Bottom - Top) / Content;
	}
	double ThumbY() const
	{
		return Top + Offset * (Bottom - Top) / Content;
	}
	bool Contains(FVector2D Pixel) const
	{
		const FVector2D P = Pixel / Scale;
		return P.X >= Left - 9 && P.X <= Track + 12 && P.Y >= Top && P.Y <= Bottom;
	}

	void Resize(double InScale, double ScreenHeight)
	{
		Scale = InScale;
		Bottom = ScreenHeight - 20.;
		Goal = FMath::Clamp(Goal, 0., Range());
		Offset = FMath::Clamp(Offset, 0., Range());
	}

	// When a list end is reached the first/last card remains fully legible.
	double Opacity(double Y) const
	{
		if (Y < Top || Y > Bottom) return 0.;
		return FMath::Clamp(
		    FMath::Min(Y - Top + FMath::Max(0., Fade - Offset), Bottom - Y + FMath::Max(0., Fade - Range() + Offset)) /
		        Fade,
		    0., 1.);
	}

	E PartAt(FVector2D Pixel) const
	{
		const FVector2D P = Pixel / Scale;
		const int32 Row = FMath::FloorToInt32((P.Y - Top + Offset) / Pitch);
		if (P.X < Left || P.X > Left + Width || Row < 0 || Row >= Count || P.Y > RowY(Row) + Height ||
		    Opacity(P.Y) < .18)
			return E::Passive;
		return Parts[Row];
	}

	void Reveal(E Part)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			if (Parts[I] != Part) continue;
			const double Y = Top + I * Pitch - Goal;
			if (Y < Top + Fade)
				Goal += Y - Top - Fade;
			else if (Y + Height > Bottom - Fade)
				Goal += Y + Height - Bottom + Fade;
			Goal = FMath::Clamp(Goal, 0., Range());
			break;
		}
	}

	void Scroll(int32 Rows)
	{
		Goal = FMath::Clamp(Goal + Rows * Pitch, 0., Range());
	}
	bool BeginDrag(FVector2D Pixel)
	{
		if (Range() <= 0 || !Contains(Pixel) || FMath::Abs(Pixel.X / Scale - Track) > 10.) return false;
		const double Relative = Pixel.Y / Scale - ThumbY();
		Grab = (Relative >= 0 && Relative < ThumbSize()) ? Relative : ThumbSize() * .5;
		DragTo(Pixel);
		return true;
	}
	void DragTo(FVector2D Pixel)
	{
		if (Grab.IsSet())
			Goal = Offset =
			    FMath::Clamp((Pixel.Y / Scale - Top - Grab.GetValue()) * Content / (Bottom - Top), 0., Range());
	}
	void Advance(double Seconds)
	{
		Offset += (Goal - Offset) * (1. - FMath::Exp(-19. * Seconds));
		if (FMath::Abs(Goal - Offset) < .1) Offset = Goal;
	}
};
