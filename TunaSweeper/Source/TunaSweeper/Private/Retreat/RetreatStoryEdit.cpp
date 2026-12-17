#include "Retreat/RetreatBuilder.h"

void ARetreatBuilder::DraftUpper(FVector Point, bool bStart, bool bErase)
{
	using namespace RetreatLayout;
	FDrag Anchor;
	if (!Drag.IsSet())
	{
		const auto* Building =
		    Buildings().FindByPredicate([&](const FRetreatPlan& B) { return B.Inside(B.CellAt(Point)); });
		if (!Building)
		{
			Draft.Error = TEXT("support");
			return;
		}
		Anchor.Base = *Building;
		Anchor.Start = Building->CellAt(Point);
		if (bStart) Drag = Anchor;
	}
	const auto& From = Drag.IsSet() ? Drag.GetValue() : Anchor;
	Draft.Plan = From.Base;
	auto& Plan = Draft.Plan;
	const auto Last = Plan.CellAt(Point);
	const auto Min = From.Start.ComponentMin(Last), Max = From.Start.ComponentMax(Last);
	Draft.Dimensions = (Max - Min + FIntPoint(1, 1)) * 2;
	if (Draft.Dimensions.X > 100 || Draft.Dimensions.Y > 100)
	{
		Draft.Error = TEXT("limit");
		return;
	}
	const auto Required = Landings(Plan);
	const auto Transform = Plan.Transform();
	const auto Line = [&](FIntPoint A, FIntPoint B)
	{
		for (const auto V : {A, B})
			Draft.Lines.Add(Transform.TransformPosition(FVector(V.X * Size, V.Y * Size, UpperDeck + 2)));
	};
	for (int32 X = Min.X; X <= Max.X + 1; ++X)
		Line({X, Min.Y}, {X, Max.Y + 1});
	for (int32 Y = Min.Y; Y <= Max.Y + 1; ++Y)
		Line({Min.X, Y}, {Max.X + 1, Y});
	Draft.bUnchanged = true;
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (!Plan.Inside(Cell))
				Draft.Error = TEXT("support");
			else if (bErase)
			{
				if (Required.Contains(Cell))
					Draft.Error = TEXT("stair_conflict");
				else if (Plan.UpperFloors.Remove(Cell))
					Draft.bUnchanged = false;
			}
			else if (!Plan.UpperFloors.Contains(Cell))
			{
				Plan.UpperFloors.Add(Cell);
				Draft.bUnchanged = false;
			}
		}
	}
	if (bErase && Draft.bUnchanged && Draft.Error.IsNone()) Draft.Error = TEXT("invalid_target");
}

// Pick either ramp or the middle landing, including high steps whose projection
// onto the ground lies outside the stair's footprint.
bool ARetreatBuilder::PickStair(FVector Eye, FVector Ray, const FRetreatPlan*& Plan, const FRetreatStair*& Stair,
                                double Nearest) const
{
	using namespace RetreatLayout;
	for (const auto& B : Buildings())
	{
		const FTransform T = B.Transform();
		for (const auto& S : B.Stairs)
		{
			const FQuat Turn = FRotator(0, S.Facing * 90., 0).Quaternion();
			const FVector P = Turn.UnrotateVector(T.InverseTransformPosition(Eye) - S.Point(0, 0));
			const FVector D = Turn.UnrotateVector(T.InverseTransformVector(Ray));
			auto Test = [&](double Slope, double Z, double A, double End, double Left, double Right)
			{
				const double Denom = D.Z - D.X * Slope;
				if (FMath::IsNearlyZero(Denom)) return;
				const double Time = (Z + P.X * Slope - P.Z) / Denom;
				if (Time < 0 || Time >= Nearest) return;
				const FVector At = P + D * Time;
				if (At.X < A || At.X > End || At.Y < Left || At.Y > Right) return;
				Nearest = Time;
				Plan = &B;
				Stair = &S;
			};
			Test(Rise * .5 / Flight, 0, 0, Flight, -Lane, 0);
			Test(-Rise * .5 / Flight, Rise, 0, Flight, 0, Lane);
			Test(0, Rise * .5, Flight, StairLength, -Lane, Lane);
		}
	}
	return Stair != nullptr;
}

void ARetreatBuilder::StairOutline(const FRetreatPlan& Plan, const FRetreatStair& Stair)
{
	using namespace RetreatLayout;
	const FTransform T = Plan.Transform();
	auto Line = [&](FVector A, FVector B)
	{
		Draft.Lines.Add(T.TransformPosition(A));
		Draft.Lines.Add(T.TransformPosition(B));
	};
	auto P = [&](double X, double Y, double Z) { return Stair.Point(X, Y, Z); };
	auto Rect = [&](int32 A, int32 B, int32 Left, int32 Right, int32 Z)
	{
		Line(P(A, Left, Z), P(B, Left, Z));
		Line(P(A, Right, Z), P(B, Right, Z));
		Line(P(A, Left, Z), P(A, Right, Z));
		Line(P(B, Left, Z), P(B, Right, Z));
	};
	Rect(-Lane, 0, -Lane, 0, 0);
	Rect(-Lane, 0, 0, Lane, Rise);
	Rect(Flight, StairLength, -Lane, Lane, Rise / 2);
	Rect(0, StairLength, -Lane, Lane, Rise);
	for (int32 I = 0; I <= 7; ++I)
	{
		const double X = Flight * I / 7., Z = Rise * .5 * I / 7.;
		Line(P(X, -Lane, Z), P(X, 0, Z));
		Line(P(X, 0, Rise - Z), P(X, Lane, Rise - Z));
	}
	Line(P(-Lane, -60, 0), P(0, -60, 0));
	for (int32 Y : {-82, -38})
		Line(P(-25, Y, 0), P(0, -60, 0));
}

void ARetreatBuilder::DraftStairs(FVector Point, bool bStart)
{
	using namespace RetreatLayout;
	const FRetreatPlan* Building = nullptr;
	const FRetreatStair* Selected = nullptr;
	FDrag Anchor;
	if (!Drag.IsSet())
	{
		if (PickStair(Draft.Eye, Draft.Ray, Building, Selected))
		{
			const FVector Local = Building->Transform().InverseTransformPosition(Point);
			Anchor.StairOffset = FVector(Selected->Center.X, Selected->Center.Y, 0) - Local;
			Anchor.Moving = Selected->Id;
			Anchor.StairFacing = Selected->Facing;
		}
		else
		{
			Building = Buildings().FindByPredicate([&](const auto& B) { return B.Inside(B.CellAt(Point)); });
			Anchor.StairFacing = StairFacing;
		}
		if (!Building)
		{
			Draft.Error = TEXT("stair_space");
			return;
		}
		Anchor.Base = *Building;
		if (bStart) Drag = Anchor;
	}
	const FDrag& From = Drag.IsSet() ? Drag.GetValue() : Anchor;
	Draft.Plan = From.Base;
	auto& Plan = Draft.Plan;
	const FVector Center = Plan.Transform().InverseTransformPosition(Point) + From.StairOffset;
	FRetreatStair Stair;
	Stair.Facing = From.StairFacing;
	Stair.Id = From.Moving.IsValid() ? From.Moving : FGuid::NewGuid();
	Stair.Center = {FMath::RoundToInt32(Center.X / 10.) * 10, FMath::RoundToInt32(Center.Y / 10.) * 10};
	StairOutline(Plan, Stair);
	if (!CanPlaceStair(Plan, Stair))
	{
		Draft.Error = TEXT("stair_space");
		return;
	}
	if (auto* Original = Plan.Stairs.FindByPredicate([&](const auto& S) { return S.Id == Stair.Id; }))
	{
		Draft.bUnchanged = *Original == Stair;
		*Original = Stair;
	}
	else
		Plan.Stairs.Add(Stair);
}
