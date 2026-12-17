#include "Retreat/RetreatBuilder.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatClearable.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatSave.h"

namespace RetreatPlacement
{
	using namespace RetreatLayout;
	bool InBounds(const TArray<FVector>& Border, const FTransform& T, FIntPoint Cell)
	{
		// A concave bank can enter and leave the footprint even when all corners are inside.
		const FVector Center = T.TransformPosition(FVector(Cell.X * Size + 100, Cell.Y * Size + 100, 0));
		const FBox Box(FVector(-110, -110, -1), FVector(110, 110, 1));
		bool bInside = false;
		FVector Prev = T.InverseTransformVector(Border.Last() - Center);
		Prev.Z = 0;
		for (auto Vertex : Border)
		{
			FVector Next = T.InverseTransformVector(Vertex - Center);
			Next.Z = 0;
			if ((Prev.Y > 0) != (Next.Y > 0) && Prev.X - Prev.Y * (Next.X - Prev.X) / (Next.Y - Prev.Y) > 0)
				bInside = !bInside;
			if (FMath::LineBoxIntersection(Box, Prev, Next, Next - Prev)) return false;
			Prev = Next;
		}
		return bInside;
	}

	bool HasPlayer(const ATunaSweeperPlayerController* PC, const FRetreatPlan& Plan, FIntPoint P)
	{
		if (!PC || !PC->GetPawn()) return false;
		const FVector Relative = Plan.Transform().InverseTransformPosition(PC->GetPawn()->GetActorLocation());
		return FMath::Abs(Relative.X - P.X * Size - 100.) < 145. && FMath::Abs(Relative.Y - P.Y * Size - 100.) < 145.;
	}
}

FName ARetreatBuilder::ValidateTile(const FRetreatPlan& Plan, FIntPoint Cell) const
{
	using namespace RetreatLayout;
	const auto T = Plan.Transform();
	if (!RetreatPlacement::InBounds(Border, T, Cell)) return TEXT("outside");
	if (RetreatPlacement::HasPlayer(Controller.Get(), Plan, Cell)) return TEXT("player");
	const FVector Base = T.TransformPosition(FVector(Cell.X * Size + 100, Cell.Y * Size + 100, 0));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatBuild), false);
	if (auto* Current = Houses.Find(Plan.Id)) Query.AddIgnoredActor(Current->Get());
	for (const FVector Offset :
	     {FVector::ZeroVector, FVector(-99, -99, 0), FVector(99, -99, 0), FVector(99, 99, 0), FVector(-99, 99, 0)})
	{
		FHitResult Ground;
		const FVector P = Base + T.TransformVector(Offset);
		if (!GetWorld()->LineTraceSingleByChannel(Ground, P + FVector(0, 0, 80), P - FVector(0, 0, 80), ECC_Visibility,
		                                          Query) ||
		    FMath::Abs(Ground.ImpactPoint.Z - Base.Z) > 16 || Ground.ImpactNormal.Z < .94)
			return TEXT("slope");
	}
	if (GetWorld()->OverlapBlockingTestByChannel(Base + FVector(0, 0, 162), T.GetRotation(), ECC_Pawn,
	                                             FCollisionShape::MakeBox(FVector(108, 108, 143)), Query))
		return TEXT("blocked");

	// A free-standing building must also leave the landing of an existing door accessible.
	for (const auto& Other : Buildings())
	{
		if (Other.Id == Plan.Id) continue;
		for (const auto& Door : Other.Openings)
		{
			if (!Door.bDoor) continue;
			const FWall Wall{Door.Side, Door.Line, 0, 0};
			for (double Depth : {55., 105.})
			{
				const auto Landing = Other.Transform().TransformPosition(Wall.Point(Door.Along, 0, Depth));
				const FVector Delta = T.InverseTransformVector(Landing - Base);
				if (FMath::Square(FMath::Max(0., FMath::Abs(Delta.X) - 100.)) +
				        FMath::Square(FMath::Max(0., FMath::Abs(Delta.Y) - 100.)) <
				    50. * 50.)
					return TEXT("no_space");
			}
		}
	}

	// Ground-cover actors and decals deliberately have no physical collision.
	for (TActorIterator<ARetreatClearable> It(GetWorld()); It; ++It)
	{
		if (It->IsHidden()) continue;
		const FVector D = T.InverseTransformVector(It->GetActorLocation() - Base);
		const double Radius = It->IsA<ARetreatFellableTree>() ? 38. : It->IsA<ARetreatPathSegment>() ? 140. : 124.;
		if (FMath::Square(FMath::Max(0., FMath::Abs(D.X) - 100)) +
		        FMath::Square(FMath::Max(0., FMath::Abs(D.Y) - 100)) <
		    Radius * Radius)
			return TEXT("blocked");
	}
	return NAME_None;
}

bool ARetreatBuilder::CanReplace(const FRetreatPlan& Plan) const
{
	// Restoring a wall or raising a platform under the player is unsafe, even during undo.
	if (!Controller.IsValid() || !Controller->GetPawn()) return false;
	const auto* Old = Buildings().FindByPredicate([&](const auto& P) { return P.Id == Plan.Id; });
	for (const auto& Tile : Plan.Floors)
	{
		if ((!Old || !Old->Floors.Contains(Tile.Key)) && RetreatPlacement::HasPlayer(Controller.Get(), Plan, Tile.Key))
			return false;
	}
	const FVector P = Plan.Transform().InverseTransformPosition(Controller->GetPawn()->GetActorLocation());
	if ((Old && (!Old->Stairs.IsEmpty() || !Old->UpperFloors.IsEmpty())) || !Plan.Stairs.IsEmpty())
	{
		const FVector Player = Controller->GetPawn()->GetActorLocation();
		const FVector Local = (Old ? Old->Transform() : Plan.Transform()).InverseTransformPosition(Player);
		const FIntPoint Feet(FMath::RoundToInt32(Local.X), FMath::RoundToInt32(Local.Y));
		const FIntPoint Radius(40,40);
		const FIntRect Footprint(Feet - Radius, Feet + Radius);
		for (const auto& Stair : Plan.Stairs)
			if ((!Old || !Old->Stairs.Contains(Stair)) && Stair.Opening().Intersect(Footprint)) return false;
		if (Old && Local.Z - Controller->GetPawn()->GetSimpleCollisionHalfHeight() > RetreatLayout::Deck + 5)
		{
			for (const auto& Stair : Old->Stairs)
				if (!Plan.Stairs.Contains(Stair) && Stair.Opening().Intersect(Footprint)) return false;
			const FIntPoint Under = Old->CellAt(Player);
			if (Old->Inside(Under) && !Old->Stairs.IsEmpty() && Plan.Stairs.IsEmpty()) return false;
			if ((Old->UpperFloors.Contains(Under) || RetreatLayout::Landings(*Old).Contains(Under)) &&
				!Plan.UpperFloors.Contains(Under) && !RetreatLayout::Landings(Plan).Contains(Under)) return false;
		}
	}
	for (const auto& Wall : RetreatLayout::Walls(Plan))
	{
		const double At = FMath::Clamp(P[1 - Wall.Side % 2], double(Wall.Start), double(Wall.End));
		if (FVector::Dist2D(P, Wall.Point(At)) < 46.) return false;
	}
	return true;
}

bool ARetreatBuilder::HasDoorSpace(const FRetreatPlan& Plan, const FRetreatOpening& O) const
{
	using namespace RetreatLayout;
	const FWall Wall{O.Side, O.Line, 0, 0};
	const auto T = Plan.Transform();
	const FVector Step = T.TransformPosition(Wall.Point(O.Along, 0, 81));
	if (!Boundary->ContainsPoint(Step)) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatEntry), false);
	if (auto* Own = Houses.Find(Plan.Id)) Query.AddIgnoredActor(Own->Get());
	if (Controller.IsValid()) Query.AddIgnoredActor(Controller->GetPawn());
	const FVector Extent = O.Side % 2 ? FVector(45, 72, 93) : FVector(72, 45, 93);
	for (double Dist : {-82., 82.})
	{
		const FVector At = T.TransformPosition(Wall.Point(O.Along, 100, Dist));
		if (GetWorld()->OverlapBlockingTestByChannel(At, T.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(Extent),
		                                             Query))
			return false;
	}
	return true;
}

FName ARetreatBuilder::ValidateAccess(const FRetreatPlan& Plan) const
{
	if (!RetreatLayout::SupportsUpper(Plan)) return TEXT("stair_conflict");
	if (!CanReplace(Plan)) return TEXT("player");
	for (const auto& O : Plan.Openings)
	{
		if (O.bDoor && !HasDoorSpace(Plan, O)) return TEXT("no_space");
	}
	return NAME_None;
}

ARetreatBuilder::FTarget ARetreatBuilder::TraceWalls(FVector Eye, FVector Ray) const
{
	using namespace RetreatLayout;
	FTarget Target;
	for (const auto& Plan : Buildings())
	{
		const auto T = Plan.Transform();
		const FVector Start = T.InverseTransformPosition(Eye), Dir = T.InverseTransformVector(Ray);
		for (const auto& Wall : Walls(Plan))
		{
			const int32 Axis = Wall.Side % 2;
			if (FMath::Abs(Dir[Axis]) < 0.0001) continue;
			const double Time = (Wall.Line * Size - Start[Axis]) / Dir[Axis];
			if (Time <= 0 || Time >= Target.Distance) continue;
			const FVector Hit = Start + Dir * Time;
			const double Along = Hit[1 - Axis];
			if (Hit.Z < Deck - 8 || Hit.Z > Deck + Height + 12 || Along < Wall.Start || Along > Wall.End) continue;
			Target.Distance = Time;
			Target.Plan = &Plan;
			Target.Wall = Wall;
			Target.Along = FMath::Clamp(FMath::FloorToInt32(Along), Wall.Start, Wall.End - 1);
			Target.Opening = Plan.Openings.FindByPredicate(
			    [&](const FRetreatOpening& O)
			    {
				    return Wall.Owns(O) && FMath::Abs(Along - O.Along) <= O.HalfWidth() + 4 &&
				           Hit.Z - Deck >= O.Bottom() - 6 && Hit.Z - Deck <= O.Top() + 6;
			    });
		}
	}
	return Target;
}

void ARetreatBuilder::Outline(const FRetreatPlan& Plan, const RetreatLayout::FWall& Wall, double A, double B,
                              double Bottom, double Top)
{
	const auto T = Plan.Transform();
	const auto P = [&](double At, double H) { return T.TransformPosition(Wall.Point(At, H)); };
	const FVector Q[] = {P(A, Bottom), P(B, Bottom), P(B, Top), P(A, Top)};
	for (int32 I = 0; I < 4; ++I)
	{
		Draft.Lines.Add(Q[I]);
		Draft.Lines.Add(Q[(I + 1) % 4]);
	}
}

void ARetreatBuilder::DraftFloor(FVector Point, bool bStart)
{
	using namespace RetreatLayout;
	FDrag Anchor;
	if (!Drag.IsSet())
	{
		const FRetreatPlan* Neighbour = nullptr;
		for (const auto& B : Buildings())
		{
			const auto Cell = B.CellAt(Point);
			if (B.Floors.Contains(Cell))
			{
				Neighbour = &B;
				break;
			}
			for (int32 Side = 0; Side < 4; ++Side)
				if (B.Floors.Contains(Cell + Direction(Side))) Neighbour = &B;
		}
		if (Neighbour)
			Anchor.Base = *Neighbour;
		else
		{
			Anchor.Base.Id = FGuid::NewGuid();
			Anchor.Base.RotationStep = Rotation;
			const auto Center = FVector(FMath::GridSnap(Point.X, 10.), FMath::GridSnap(Point.Y, 10.), 0);
			Anchor.Base.Origin = Center - Anchor.Base.Transform().TransformVector(FVector(100, 100, 0));
		}
		Anchor.Start = Anchor.Base.CellAt(Point);
		if (bStart) Drag = Anchor;
	}
	const FDrag& From = Drag.IsSet() ? Drag.GetValue() : Anchor;
	Draft.Plan = From.Base;
	auto& Plan = Draft.Plan;
	const auto Last = Plan.CellAt(Point);
	const auto A = From.Start.ComponentMin(Last), B = From.Start.ComponentMax(Last);
	const auto Kind = Tool == ERetreatTool::Floor ? ERetreatFloor::Interior : ERetreatFloor::Porch;
	const auto T = Plan.Transform();
	Draft.Dimensions = (B - A + FIntPoint(1, 1)) * 2;
	if (Draft.Dimensions.X > 100 || Draft.Dimensions.Y > 100)
	{
		Draft.Error = TEXT("limit");
		return;
	}
	Draft.bUnchanged = true;
	for (int32 X = A.X; X <= B.X; ++X)
	{
		for (int32 Y = A.Y; Y <= B.Y; ++Y)
		{
			const FIntPoint P(X, Y);
			if (const ERetreatFloor* Existing = Plan.Floors.Find(P); !Existing || *Existing != Kind)
			{
				Draft.bUnchanged = false;
				if (Draft.Error.IsNone()) Draft.Error = ValidateTile(Plan, P);
				Plan.Floors.Add(P, Kind);
			}
		}
	}
	auto GridLine = [&](int32 X, int32 Y, int32 X2, int32 Y2)
	{
		Draft.Lines.Add(T.TransformPosition(FVector(X * Size, Y * Size, Deck + 2)));
		Draft.Lines.Add(T.TransformPosition(FVector(X2 * Size, Y2 * Size, Deck + 2)));
	};
	for (int32 X = A.X; X <= B.X + 1; ++X)
		GridLine(X, A.Y, X, B.Y + 1);
	for (int32 Y = A.Y; Y <= B.Y + 1; ++Y)
		GridLine(A.X, Y, B.X + 1, Y);
	TrimFinishes(Plan);
	for (const auto& Wall : Walls(Plan))
		Outline(Plan, Wall, Wall.Start, Wall.End, 0, Height);
	if (Draft.Error.IsNone() && !IsValidPlan(Plan))
		Draft.Error = SupportsUpper(Plan) ? TEXT("conflict") : TEXT("stair_conflict");
}

void ARetreatBuilder::DraftWall(const FTarget& Target, bool bStart)
{
	using namespace RetreatLayout;
	if (!Target.Plan)
	{
		Draft.Error = TEXT("invalid_wall");
		return;
	}
	Draft.Plan = *Target.Plan;
	const auto& Wall = Target.Wall;
	if (Tool == ERetreatTool::Finish)
	{
		const auto Key = Wall.Key(Target.Along);
		if (!Draft.Plan.Timber.Remove(Key)) Draft.Plan.Timber.Add(Key);
		const auto E = Edge({Key.X, Key.Y}, Key.Z);
		Outline(Draft.Plan, E, E.Start, E.End, 0, Height);
		return;
	}
	const bool bDoor = Tool == ERetreatTool::Door;
	const bool bSameType = Target.Opening && Target.Opening->bDoor == bDoor;
	if (!Drag.IsSet() && bSameType)
	{
		const auto& O = *Target.Opening;
		Outline(Draft.Plan, Wall, O.Along - O.HalfWidth(), O.Along + O.HalfWidth(), O.Bottom(), O.Top());
		return;
	}
	if (bStart && bSameType)
	{
		Drag->Moving = Target.Opening->Id;
		Drag->Base.Id = Target.Plan->Id;
		Drag->GrabOffset = Target.Opening->Along - Target.Along;
	}
	FRetreatOpening Opening;
	if (Drag.IsSet() && Drag->Moving.IsValid())
	{
		if (Drag->Base.Id != Target.Plan->Id)
		{
			Draft.Error = TEXT("invalid_wall");
			return;
		}
		Opening.Id = Drag->Moving;
		Draft.Plan.Openings.RemoveAll([&](const auto& Entry) { return Entry.Id == Opening.Id; });
	}
	else
		Opening.Id = FGuid::NewGuid();
	Opening.bDoor = bDoor;
	Opening.Side = Wall.Side;
	Opening.Line = Wall.Line;
	const int32 Margin = Opening.HalfWidth() + 10;
	const int32 Desired = Target.Along + (Drag.IsSet() ? Drag->GrabOffset : 0);
	Opening.Along = FMath::Clamp(FMath::RoundToInt32(Desired / 10.) * 10, Wall.Start + Margin, Wall.End - Margin);
	Draft.bUnchanged = Target.Opening && Target.Opening->Id == Opening.Id && Target.Opening->Along == Opening.Along;
	Outline(Draft.Plan, Wall, Opening.Along - Opening.HalfWidth(), Opening.Along + Opening.HalfWidth(),
	        Opening.Bottom(), Opening.Top());
	if (!CanFit(Draft.Plan, Opening, {Wall}))
		Draft.Error = TEXT("invalid_wall");
	else
		Draft.Plan.Openings.Add(Opening);
}

void ARetreatBuilder::DraftErase(FVector Point, const FTarget& Target)
{
	using namespace RetreatLayout;
	const FRetreatPlan* OwnerPlan = nullptr;
	const FRetreatStair* Stair = nullptr;
	if (PickStair(Draft.Eye, Draft.Ray, OwnerPlan, Stair, Target.Distance))
	{
		Draft.Plan = *OwnerPlan;
		StairOutline(*OwnerPlan,*Stair);
		Draft.Plan.Stairs.Remove(*Stair);
		return;
	}
	if (Target.Opening)
	{
		Draft.Plan = *Target.Plan;
		const auto& O = *Target.Opening;
		Outline(Draft.Plan, Target.Wall, O.Along - O.HalfWidth(), O.Along + O.HalfWidth(), O.Bottom(), O.Top());
		Draft.Plan.Openings.RemoveAll([&](const auto& Entry) { return Entry.Id == O.Id; });
		return;
	}
	for (const auto& Plan : Buildings())
	{
		const FIntPoint Cell = Plan.CellAt(Point);
		if (!Plan.Floors.Contains(Cell)) continue;
		Draft.Plan = Plan;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FWall EdgeToErase = Edge(Cell, Side);
			Outline(Plan, EdgeToErase, EdgeToErase.Start, EdgeToErase.End, -8, 0);
		}
		Draft.Plan.Floors.Remove(Cell);
		TrimFinishes(Draft.Plan);
		if (!SupportsUpper(Draft.Plan)) Draft.Error = TEXT("stair_conflict");
		else if (Draft.Plan.Floors.IsEmpty() ? !Draft.Plan.Openings.IsEmpty() : !IsValidPlan(Draft.Plan))
			Draft.Error = TEXT("conflict");
		return;
	}
	Draft.Error = TEXT("invalid_target");
}

bool ARetreatBuilder::Pointer(FVector Eye, FVector Ray, EInputEvent Event)
{
	if (!IsEditing() || !State || !Boundary || Ray.Z >= -.001) return false;
	const bool bStart = Event == IE_Pressed, bEnd = Event == IE_Released;
	if (bEnd && !Drag.IsSet()) return false;
	// Reuse the preview while the pointer and camera are still. Always revalidate a click or drop.
	if (Event == IE_Axis && Draft.Eye.Equals(Eye, .01) && Draft.Ray.Equals(Ray, 1.e-6)) return Draft.Error.IsNone();
	if (bStart) Cancel();
	Draft = {};
	Draft.Eye = Eye;
	Draft.Ray = Ray;
	const bool bFloor = Tool == ERetreatTool::Floor || Tool == ERetreatTool::Porch;
	const double Plane = bUpperView ? RetreatLayout::UpperDeck : RetreatLayout::Deck;
	const FVector Point = Eye + Ray * ((Plane - Eye.Z) / Ray.Z);
	if (bUpperView)
		DraftUpper(Point,bStart,Tool == ERetreatTool::Erase);
	else if (Tool == ERetreatTool::Stairs)
		DraftStairs(Point,bStart);
	else if (bFloor)
		DraftFloor(Point, bStart);
	else
	{
		if (bStart) Drag.Emplace();
		const auto Target = TraceWalls(Eye, Ray);
		if (Tool == ERetreatTool::Erase)
			DraftErase(Point, Target);
		else
			DraftWall(Target, bStart);
	}
	if (Draft.Error.IsNone()) Draft.Error = ValidateAccess(Draft.Plan);
	const bool bValid = Draft.Error.IsNone();
	if (bEnd)
	{
		if (bValid)
		{
			if (!Draft.bUnchanged) Apply(Draft.Plan, false);
		}
		else
		{
			Notice = Draft.Error;
			NoticeUntil = GetWorld()->GetTimeSeconds() + 1.5;
		}
		Drag.Reset();
		Draft = {};
	}
	return bValid;
}
