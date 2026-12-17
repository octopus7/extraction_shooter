#include "Retreat/RetreatLayout.h"

FTransform FRetreatPlan::Transform() const
{
	return FTransform(FRotator(0, RotationStep * 15., 0), Origin);
}

FIntPoint FRetreatPlan::CellAt(const FVector& WorldPoint) const
{
	const FVector P = Transform().InverseTransformPosition(WorldPoint);
	return {FMath::FloorToInt32(P.X / RetreatLayout::Size), FMath::FloorToInt32(P.Y / RetreatLayout::Size)};
}

bool FRetreatPlan::Inside(FIntPoint Cell) const
{
	const ERetreatFloor* Type = Floors.Find(Cell);
	return Type && *Type == ERetreatFloor::Interior;
}

namespace RetreatLayout
{
	FIntPoint Direction(int32 Side)
	{
		static const FIntPoint Normals[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
		return Normals[Side];
	}

	FWall Edge(FIntPoint Cell, int32 Side)
	{
		const int32 Along = Cell[1 - Side % 2] * Size;
		return {Side, Cell[Side % 2] + (Side < 2 ? 1 : 0), Along, Along + Size};
	}

	FVector FWall::Point(double Along, double AboveFloor, double Outward) const
	{
		const double Across = Line * Size + (Side < 2 ? Outward : -Outward);
		return Side % 2 ? FVector(Along, Across, Deck + AboveFloor) : FVector(Across, Along, Deck + AboveFloor);
	}

	FIntVector FWall::Key(int32 Along) const
	{
		const int32 Cell = FMath::FloorToInt(static_cast<double>(Along) / Size);
		const int32 Across = Line - (Side < 2 ? 1 : 0);
		return Side % 2 ? FIntVector(Cell, Across, Side) : FIntVector(Across, Cell, Side);
	}

	bool FWall::Owns(const FRetreatOpening& O) const
	{
		return O.Side == Side && O.Line == Line && O.Along >= Start + O.HalfWidth() + 10 &&
		       O.Along <= End - O.HalfWidth() - 10;
	}

	TArray<FWall> Walls(const FRetreatPlan& Plan)
	{
		TArray<FWall> Runs;
		for (const auto& Tile : Plan.Floors)
		{
			if (Tile.Value != ERetreatFloor::Interior) continue;
			for (int32 Side = 0; Side < 4; ++Side)
			{
				if (!Plan.Inside(Tile.Key + Direction(Side))) Runs.Add(Edge(Tile.Key, Side));
			}
		}
		Runs.Sort(
		    [](const FWall& A, const FWall& B)
		    {
			    if (A.Side != B.Side) return A.Side < B.Side;
			    if (A.Line != B.Line) return A.Line < B.Line;
			    return A.Start < B.Start;
		    });
		int32 Count = 0;
		for (const FWall Run : Runs)
		{
			if (Count && Runs[Count - 1].Side == Run.Side && Runs[Count - 1].Line == Run.Line &&
			    Runs[Count - 1].End == Run.Start)
			{
				Runs[Count - 1].End = Run.End;
			}
			else
				Runs[Count++] = Run;
		}
		Runs.SetNum(Count);
		return Runs;
	}

	bool CanFit(const FRetreatPlan& Plan, const FRetreatOpening& O, const TArray<FWall>& Runs)
	{
		if (O.Along % 10 || !Runs.ContainsByPredicate([&](const FWall& Wall) { return Wall.Owns(O); })) return false;
		for (const auto& Other : Plan.Openings)
		{
			if (Other.Id != O.Id && Other.Line == O.Line && Other.Side == O.Side &&
			    FMath::Abs(static_cast<int64>(Other.Along) - O.Along) < Other.HalfWidth() + O.HalfWidth() + 20)
			{
				return false;
			}
		}
		return true;
	}

	TArray<FPanel> Panels(const FRetreatPlan& Plan, const FWall& Wall)
	{
		TArray<FPanel> Pieces;
		TArray<FRetreatOpening> Cuts;
		for (const auto& O : Plan.Openings)
			if (Wall.Owns(O)) Cuts.Add(O);
		Cuts.Sort([](const auto& A, const auto& B) { return A.Along < B.Along; });

		// Subtract entire openings first. Only the remaining solid strips are split by finish.
		auto Strip = [&](int32 Begin, int32 End, int32 Bottom, int32 Top)
		{
			if (Bottom >= Top) return;
			for (int32 At = Begin; At < End;)
			{
				const bool bWood = Plan.Timber.Contains(Wall.Key(At));
				const int32 Next = FMath::Min(End, Wall.Start + ((At - Wall.Start) / Size + 1) * Size);
				if (!Pieces.IsEmpty() && Pieces.Last().To == At && Pieces.Last().Bottom == Bottom &&
				    Pieces.Last().Top == Top && Pieces.Last().bTimber == bWood)
				{
					Pieces.Last().To = Next;
				}
				else
					Pieces.Add({At, Next, Bottom, Top, bWood});
				At = Next;
			}
		};
		int32 Cursor = Wall.Start;
		for (const FRetreatOpening& Cut : Cuts)
		{
			const int32 A = Cut.Along - Cut.HalfWidth(), B = Cut.Along + Cut.HalfWidth();
			Strip(Cursor, A, 0, Height);
			Strip(A, B, 0, Cut.Bottom());
			Strip(A, B, Cut.Top(), Height);
			Cursor = B;
		}
		Strip(Cursor, Wall.End, 0, Height);
		return Pieces;
	}

	static bool Exterior(const FRetreatPlan& Plan, FIntVector Key)
	{
		const FIntPoint P(Key.X, Key.Y);
		return Key.Z >= 0 && Key.Z < 4 && Plan.Inside(P) && !Plan.Inside(P + Direction(Key.Z));
	}

	void TrimFinishes(FRetreatPlan& Plan)
	{
		for (auto It = Plan.Timber.CreateIterator(); It; ++It)
		{
			if (!Exterior(Plan, *It)) It.RemoveCurrent();
		}
	}

	bool IsValidPlan(const FRetreatPlan& Plan)
	{
		if (!Plan.Id.IsValid() || Plan.RotationStep < 0 || Plan.RotationStep >= 24 || Plan.Origin.ContainsNaN() ||
		    Plan.Origin.GetAbsMax() > 20000 || Plan.Floors.IsEmpty() || Plan.Floors.Num() > 4096 ||
		    Plan.Openings.Num() > 4096)
			return false;
		for (const auto& Tile : Plan.Floors)
		{
			if (Tile.Key.X < -100 || Tile.Key.X > 100 || Tile.Key.Y < -100 || Tile.Key.Y > 100 ||
			    (Tile.Value != ERetreatFloor::Interior && Tile.Value != ERetreatFloor::Porch))
				return false;
		}
		for (const auto Key : Plan.Timber)
			if (!Exterior(Plan, Key)) return false;
		const auto Runs = Walls(Plan);
		TSet<FGuid> Ids;
		for (const auto& Opening : Plan.Openings)
		{
			if (!Opening.Id.IsValid() || Ids.Contains(Opening.Id) || !CanFit(Plan, Opening, Runs)) return false;
			Ids.Add(Opening.Id);
		}
		return SupportsUpper(Plan);
	}

	bool IsValidSave(const TArray<FRetreatPlan>& Plans)
	{
		TSet<FGuid> Ids;
		for (const auto& Plan : Plans)
		{
			if (!IsValidPlan(Plan) || Ids.Contains(Plan.Id)) return false;
			Ids.Add(Plan.Id);
		}
		return true;
	}
}
