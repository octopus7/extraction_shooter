#include "Retreat/RetreatBuilder.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatClearable.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatSave.h"

bool ARetreatBuilder::InBounds(FVector Center, const FQuat& Facing, double Radius) const
{
	// A concave bank can enter and leave the footprint even when all corners are inside.
	const FBox Box(FVector(-Radius, -Radius, -1), FVector(Radius, Radius, 1));
	bool bInside = false;
	FVector Prev = Facing.UnrotateVector(Border.Last() - Center);
	Prev.Z = 0;
	for (auto Vertex : Border)
	{
		FVector Next = Facing.UnrotateVector(Vertex - Center);
		Next.Z = 0;
		if ((Prev.Y > 0) != (Next.Y > 0) && Prev.X - Prev.Y * (Next.X - Prev.X) / (Next.Y - Prev.Y) > 0)
			bInside = !bInside;
		if (FMath::LineBoxIntersection(Box, Prev, Next, Next - Prev)) return false;
		Prev = Next;
	}
	return bInside;
}

bool ARetreatBuilder::HasGroundCover(FVector Center, const FQuat& Facing, double HalfWidth) const
{
	// Ground-cover actors and decals deliberately have no physical collision.
	for (TActorIterator<ARetreatClearable> It(GetWorld()); It; ++It)
	{
		if (It->IsHidden()) continue;
		const FVector D = Facing.UnrotateVector(It->GetActorLocation() - Center);
		const double Radius = It->IsA<ARetreatFellableTree>() ? 38. : It->IsA<ARetreatPathSegment>() ? 140. : 124.;
		if (FMath::Square(FMath::Max(0., FMath::Abs(D.X) - HalfWidth)) +
		        FMath::Square(FMath::Max(0., FMath::Abs(D.Y) - HalfWidth)) <
		    Radius * Radius)
			return true;
	}
	return false;
}

FName ARetreatBuilder::ValidateTile(const FRetreatPlan& Plan, FIntPoint Cell) const
{
	using namespace RetreatLayout;
	const auto T = Plan.Transform();
	const FVector Base = T.TransformPosition(FVector(Cell.X * Size + 100, Cell.Y * Size + 100, 0));
	if (!InBounds(Base, T.GetRotation(), 110)) return TEXT("outside");
	if (PathTouchesFloor(Plan, Cell) || GardenOverlaps(Base, T.GetRotation(), FVector2D(100., 100.)))
		return TEXT("blocked");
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

	if (HasGroundCover(Base, T.GetRotation(), 100)) return TEXT("blocked");
	return NAME_None;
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
		if (GardenOverlaps(At, T.GetRotation(), FVector2D(Extent))) return false;
		if (GetWorld()->OverlapBlockingTestByChannel(At, T.GetRotation(), ECC_Pawn, FCollisionShape::MakeBox(Extent),
		                                             Query))
			return false;
	}
	return true;
}

FName ARetreatBuilder::ValidateAccess(const FRetreatPlan& Plan) const
{
	if (!RetreatLayout::SupportsUpper(Plan)) return TEXT("stair_conflict");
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

void ARetreatBuilder::PreviewWall(const RetreatLayout::FWall& Wall, double A, double B, double Bottom, double Top)
{
	const bool bAlongX = Wall.Side % 2 != 0;
	const auto Piece = [&](double L, double R, double Low, double High, double Depth)
	{
		const FVector Extents = bAlongX ? FVector(R - L, Depth, High - Low) : FVector(Depth, R - L, High - Low);
		Draft.Pieces.Add({Wall.Point((L + R) * .5, (Low + High) * .5), Extents});
	};
	const bool bOpening =
	    Tool == ERetreatTool::Door || Tool == ERetreatTool::Window || (Tool == ERetreatTool::Erase && Top > 0);
	const bool bHighlight = Tool == ERetreatTool::Finish || Tool == ERetreatTool::Erase;
	Piece(A, B, Bottom, Top, bOpening || bHighlight ? 27 : 16);
	if (bOpening)
	{
		Piece(A - 4, A + 4, Bottom, Top, 31);
		Piece(B - 4, B + 4, Bottom, Top, 31);
		Piece(A - 6, B + 6, Top - 4, Top + 5, 32);
		if (Bottom > 0)
		{
			Piece(A - 6, B + 6, Bottom - 5, Bottom + 5, 33);
			Piece(A, B, (Bottom + Top) * .5 - 2, (Bottom + Top) * .5 + 2, 30);
			for (double Offset : {-30., 30.})
				Piece((A + B) * .5 + Offset - 2, (A + B) * .5 + Offset + 2, Bottom, Top, 30);
		}
		else
		{
			Piece(B - 24, B - 12, 96, 104, 36);
			Piece(A, B, 25, 30, 29);
			Piece(A, B, Top - 30, Top - 25, 29);
		}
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
	// Preview the actual delta, including only the new portions of perimeter runs.
	// The old house and its collision remain untouched until the stroke is accepted.
	TSet<FIntPoint> Feet;
	TArray<FGhostBox> Slabs;
	bool bAllNew = true;
	for (int32 X = A.X; X <= B.X; ++X)
		for (int32 Y = A.Y; Y <= B.Y; ++Y)
		{
			const FIntPoint Cell(X, Y);
			const auto* Old = From.Base.Floors.Find(Cell);
			if (Old) bAllNew = false;
			if (Old && *Old == Kind) continue;
			Slabs.Add({FVector(X * Size + 100, Y * Size + 100, Deck - (Old ? 4 : 8)), FVector(Size, Size, 16)});
			if (!Old)
				for (int32 Corner = 0; Corner < 4; ++Corner)
					Feet.Add(Cell + FIntPoint(Corner / 2, Corner % 2));
		}
	for (const auto& Foot : Feet)
		Draft.Pieces.Add({FVector(Foot.X * Size, Foot.Y * Size, 12), FVector(24, 24, 28)});
	// Keep the interior of a new room continuous. Only the outer rim should glow.
	if (bAllNew)
		Draft.Pieces.Add({FVector((A.X + B.X + 1) * Size * .5, (A.Y + B.Y + 1) * Size * .5, Deck - 8),
		                  FVector((B.X - A.X + 1) * Size, (B.Y - A.Y + 1) * Size, 16)});
	else
		Draft.Pieces.Append(MoveTemp(Slabs));
	TrimFinishes(Plan);
	for (const auto& Wall : Walls(Plan))
	{
		int32 Begin = INDEX_NONE;
		bool bAdding = false;
		for (int32 At = Wall.Start; At <= Wall.End; At += Size)
		{
			const auto Key = Wall.Key(At);
			const FIntPoint Cell(Key.X, Key.Y);
			const bool bAdded =
			    At < Wall.End && (!From.Base.Inside(Cell) || From.Base.Inside(Cell + Direction(Wall.Side)));
			if (bAdded && !bAdding) Begin = At;
			if (!bAdded && bAdding) PreviewWall(Wall, Begin, At, 0, Height);
			bAdding = bAdded;
		}
	}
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
		PreviewWall(E, E.Start, E.End, 0, Height);
		return;
	}
	const bool bDoor = Tool == ERetreatTool::Door;
	const bool bSameType = Target.Opening && Target.Opening->bDoor == bDoor;
	if (!Drag.IsSet() && bSameType)
	{
		const auto& O = *Target.Opening;
		PreviewWall(Wall, O.Along - O.HalfWidth(), O.Along + O.HalfWidth(), O.Bottom(), O.Top());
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
	PreviewWall(Wall, Opening.Along - Opening.HalfWidth(), Opening.Along + Opening.HalfWidth(), Opening.Bottom(),
	            Opening.Top());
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
		PreviewStair(*Stair);
		Draft.Plan.Stairs.Remove(*Stair);
		return;
	}
	if (Target.Opening)
	{
		Draft.Plan = *Target.Plan;
		const auto& O = *Target.Opening;
		PreviewWall(Target.Wall, O.Along - O.HalfWidth(), O.Along + O.HalfWidth(), O.Bottom(), O.Top());
		Draft.Plan.Openings.RemoveAll([&](const auto& Entry) { return Entry.Id == O.Id; });
		return;
	}
	for (const auto& Plan : Buildings())
	{
		const FIntPoint Cell = Plan.CellAt(Point);
		if (!Plan.Floors.Contains(Cell)) continue;
		Draft.Plan = Plan;
		Draft.Pieces.Add({FVector(Cell.X * Size + 100, Cell.Y * Size + 100, Deck + 2), FVector(Size, Size, 6)});
		Draft.Plan.Floors.Remove(Cell);
		TrimFinishes(Draft.Plan);
		if (!SupportsUpper(Draft.Plan))
			Draft.Error = TEXT("stair_conflict");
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
	HoverPlayer(Eye, Ray);
	// Reuse the preview while the pointer and camera are still. Always revalidate a click or drop.
	if (Event == IE_Axis && Draft.Eye.Equals(Eye, .01) && Draft.Ray.Equals(Ray, 1.e-6)) return Draft.Error.IsNone();
	if (bStart) Cancel();
	Draft = {};
	Draft.Eye = Eye;
	Draft.Ray = Ray;
	const bool bFloor = Tool == ERetreatTool::Floor || Tool == ERetreatTool::Porch;
	const double Plane = bUpperView ? RetreatLayout::UpperDeck : RetreatLayout::Deck;
	const FVector Point = Eye + Ray * ((Plane - Eye.Z) / Ray.Z);
	const FVector Ground = Eye - Ray * (Eye.Z / Ray.Z);
	const bool bPainting =
	    Tool == ERetreatTool::DirtPath || Tool == ERetreatTool::StonePath || (Drag.IsSet() && Drag->bPath);
	if (Tool >= ERetreatTool::Fence && Tool <= ERetreatTool::Flowers)
		DraftGarden(Ground, bStart);
	else if (bPainting)
		DraftPath(Ground, bStart);
	else if (bUpperView)
		DraftUpper(Point, bStart, Tool == ERetreatTool::Erase);
	else if (Tool == ERetreatTool::Stairs)
		DraftStairs(Point, bStart);
	else if (bFloor)
		DraftFloor(Point, bStart);
	else
	{
		if (bStart) Drag.Emplace();
		const auto Target = TraceWalls(Eye, Ray);
		if (Tool == ERetreatTool::Erase)
		{
			if (!PickGardenForErase()) DraftErase(Point, Target);
			// Lock each gesture to its initial target type, even when it crosses the porch.
			if (Draft.Error == TEXT("invalid_target") && (bStart || !Drag.IsSet()) && !Target.Plan)
				DraftPath(Ground, bStart);
		}
		else
			DraftWall(Target, bStart);
	}
	if (!Draft.bPath && !Draft.GardenItem.IsSet() && Draft.Error.IsNone()) Draft.Error = ValidateAccess(Draft.Plan);
	const bool bValid = Draft.Error.IsNone();
	if (bEnd)
	{
		if (bValid)
		{
			if (Draft.GardenItem.IsSet())
				ApplyGarden(Draft.GardenItem.GetValue(), Tool == ERetreatTool::Erase, false);
			else if (Draft.bPath)
				PaintPath();
			else if (!Draft.bUnchanged)
				Apply(Draft.Plan, false);
		}
		else
		{
			Notice = Draft.Error;
			NoticeUntil = GetWorld()->GetTimeSeconds() + 1.5;
		}
		Drag.Reset();
		ClearGhost();
		Draft = {};
	}
	else
		UpdateGhost();
	return bValid;
}
