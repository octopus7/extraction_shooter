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
			if (!bErase)
				Draft.Pieces.Add({FVector(Point.X, Point.Y, UpperDeck - Slab * .5), FVector(Size, Size, Slab)});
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
	const auto& Existing = From.Base.UpperFloors;
	Draft.bUnchanged = true;
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const FIntPoint Cell(X, Y);
			if (!Plan.Inside(Cell))
			{
				Draft.Error = TEXT("support");
				Draft.Pieces.Add({FVector(X * Size + 100, Y * Size + 100, UpperDeck - 9), FVector(Size, Size, Slab)});
			}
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
	// The same subtracted panels as the finished upper deck keep the stair opening readable.
	for (const FIntRect& R : UpperPanels(bErase ? From.Base : Plan))
	{
		const FIntPoint Cell(FMath::FloorToInt32(R.Min.X / double(Size)), FMath::FloorToInt32(R.Min.Y / double(Size)));
		if (Cell.X < Min.X || Cell.Y < Min.Y || Cell.X > Max.X || Cell.Y > Max.Y) continue;
		if (!bErase && (Existing.Contains(Cell) || Required.Contains(Cell))) continue;
		Draft.Pieces.Add(
		    {FVector((R.Min.X + R.Max.X) * .5, (R.Min.Y + R.Max.Y) * .5, UpperDeck - Slab * .5 + (bErase ? 3 : 0)),
		     FVector(R.Width(), R.Height(), Slab)});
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

void ARetreatBuilder::PreviewStair(const FRetreatStair& Stair)
{
	using namespace RetreatLayout;
	const FQuat Turn = FRotator(0, Stair.Facing * 90., 0).Quaternion();
	const auto Part = [&](double X, double Y, double Z, FVector Dimensions, double Pitch = 0.)
	{ Draft.Pieces.Add({Stair.Point(X, Y, Z), Dimensions, Turn * FRotator(Pitch, 0, 0).Quaternion()}); };
	constexpr double Half = Rise * .5, Tread = Flight / 7., Step = Half / 8.;
	Part(Flight + Lane * .5, 0, Half - 8, {Lane, 2 * Lane, 18});
	Part(Flight * .5, 0, Half, {Flight, 9, Rise});
	for (int32 Run = 0; Run < 2; ++Run)
	{
		const double Sign = Run ? -1. : 1., Y = -Sign * Lane * .5, Base = Run * Half;
		for (int32 I = 0; I < 7; ++I)
		{
			const double X = Run ? Flight - (I + .5) * Tread : (I + .5) * Tread;
			Part(X, Y, Base + (I + .5) * Step, {Tread, 116, Step});
		}
		for (int32 I = 0; I <= 3; ++I)
			Part(Flight * I / 3., Y * 1.9, Base + (Run ? Half : 0.) + Sign * Half * I / 3. + 39, {7, 7, 82});
		Part(Flight * .5, Y * 1.9, Base + Half * .5 + 79, {FMath::Sqrt(Flight * Flight + Half * Half), 9, 8},
		     Sign * FMath::RadiansToDegrees(FMath::Atan2(Half, double(Flight))));
	}
	Part(-Lane * .5, Lane * .5, Rise - 6, {Lane, Lane, 12});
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
			FRetreatStair Invalid;
			Invalid.Center = {FMath::RoundToInt32(Point.X), FMath::RoundToInt32(Point.Y)};
			Invalid.Facing = StairFacing;
			PreviewStair(Invalid);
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
	PreviewStair(Stair);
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
