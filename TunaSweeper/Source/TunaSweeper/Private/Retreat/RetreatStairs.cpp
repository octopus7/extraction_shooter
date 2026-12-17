#include "Retreat/RetreatLayout.h"

namespace
{
	FIntRect Between(const FVector& A, const FVector& B)
	{
		const FIntPoint First(FMath::RoundToInt32(A.X), FMath::RoundToInt32(A.Y));
		const FIntPoint Last(FMath::RoundToInt32(B.X), FMath::RoundToInt32(B.Y));
		return {First.ComponentMin(Last), First.ComponentMax(Last)};
	}

	bool ValidPose(const FRetreatStair& Stair)
	{
		return Stair.Facing >= 0 && Stair.Facing < 4 && Stair.Center.X >= -21000 && Stair.Center.X <= 21000 &&
		       Stair.Center.Y >= -21000 && Stair.Center.Y <= 21000 && Stair.Center.X % 10 == 0 &&
		       Stair.Center.Y % 10 == 0;
	}
}

FVector FRetreatStair::Point(double Along, double Across, double StepHeight) const
{
	using namespace RetreatLayout;
	const FIntPoint Axis = Direction(Facing);
	const double Long = Along - Flight * .5;
	return FVector(Center.X + Axis.X * Long - Axis.Y * Across, Center.Y + Axis.Y * Long + Axis.X * Across,
	               Deck + StepHeight);
}

FIntRect FRetreatStair::Bounds(int32 From, int32 To, int32 Left, int32 Right) const
{
	return Between(Point(From, Left), Point(To, Right));
}

FIntRect FRetreatStair::Opening() const
{
	using namespace RetreatLayout;
	return Bounds(0, StairLength, -Lane, Lane);
}

FIntRect FRetreatStair::Approach() const
{
	using namespace RetreatLayout;
	return Bounds(-Lane, StairLength, -Lane, Lane);
}

namespace RetreatLayout
{
	// All rectangles are half open. A cut ending on a seam never changes the next cell.
	template <typename Visitor> bool VisitCells(const FIntRect& Rect, Visitor Visit)
	{
		const FIntPoint A(FMath::FloorToInt32(Rect.Min.X / double(Size)),
		                  FMath::FloorToInt32(Rect.Min.Y / double(Size)));
		const FIntPoint B(FMath::FloorToInt32((Rect.Max.X - 1) / double(Size)),
		                  FMath::FloorToInt32((Rect.Max.Y - 1) / double(Size)));
		for (int32 X = A.X; X <= B.X; ++X)
			for (int32 Y = A.Y; Y <= B.Y; ++Y)
				if (!Visit(FIntPoint(X, Y))) return false;
		return true;
	}

	bool CanPlaceStair(const FRetreatPlan& Plan, const FRetreatStair& Stair)
	{
		if (!ValidPose(Stair)) return false;
		const auto Space = Stair.Approach();
		const FIntPoint Margin(12, 12);
		const FIntRect Padded(Space.Min - Margin, Space.Max + Margin);
		if (!VisitCells(Padded, [&](FIntPoint Cell) { return Plan.Inside(Cell); })) return false;
		for (const auto& Other : Plan.Stairs)
		{
			if (Other.Id == Stair.Id) continue;
			if (!ValidPose(Other) || Padded.Intersect(Other.Approach())) return false;
		}
		for (const auto& O : Plan.Openings)
		{
			if (!O.bDoor) continue;
			const FWall Wall{O.Side, O.Line, 0, 0};
			const FVector Near = Wall.Point(O.Along - O.HalfWidth(), 0, 0);
			const FVector Far = Wall.Point(O.Along + O.HalfWidth(), 0, -Lane);
			if (Stair.Opening().Intersect(Between(Near, Far))) return false;
		}
		return true;
	}

	bool SupportsUpper(const FRetreatPlan& Plan)
	{
		for (const auto& Cell : Plan.UpperFloors)
			if (!Plan.Inside(Cell)) return false;
		TSet<FGuid> Ids;
		for (const auto& Stair : Plan.Stairs)
		{
			if (!Stair.Id.IsValid() || Ids.Contains(Stair.Id) || !CanPlaceStair(Plan, Stair)) return false;
			Ids.Add(Stair.Id);
		}
		return true;
	}

	TSet<FIntPoint> Landings(const FRetreatPlan& Plan)
	{
		TSet<FIntPoint> Result;
		for (const auto& Stair : Plan.Stairs)
			VisitCells(Stair.Bounds(-Lane, 0, 0, Lane),
			           [&](FIntPoint Cell)
			           {
				           Result.Add(Cell);
				           return true;
			           });
		return Result;
	}

	TArray<FIntRect> UpperPanels(const FRetreatPlan& Plan)
	{
		auto Tiles = Landings(Plan);
		Tiles.Append(Plan.UpperFloors);
		TArray<FIntRect> Panels;
		for (const auto Cell : Tiles)
			Panels.Emplace(Cell * Size, Cell * Size + FIntPoint(Size, Size));

		// Never destroy the authored tiles. Recalculate the exact remaining wood and
		// collision together, so moving or removing a stair fills just its old cut.
		for (const auto& Stair : Plan.Stairs)
		{
			const FIntRect Hole = Stair.Opening();
			for (int32 I = Panels.Num() - 1; I >= 0; --I)
			{
				const auto R = Panels[I];
				if (!R.Intersect(Hole)) continue;
				auto Cut = R;
				Cut.Clip(Hole);
				Panels.RemoveAtSwap(I, 1, EAllowShrinking::No);
				if (R.Min.X < Cut.Min.X) Panels.Emplace(R.Min.X, R.Min.Y, Cut.Min.X, R.Max.Y);
				if (R.Max.X > Cut.Max.X) Panels.Emplace(Cut.Max.X, R.Min.Y, R.Max.X, R.Max.Y);
				if (R.Min.Y < Cut.Min.Y) Panels.Emplace(Cut.Min.X, R.Min.Y, Cut.Max.X, Cut.Min.Y);
				if (R.Max.Y > Cut.Max.Y) Panels.Emplace(Cut.Min.X, Cut.Max.Y, Cut.Max.X, R.Max.Y);
			}
		}
		return Panels;
	}
}
