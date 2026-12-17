#include "Retreat/RetreatBuilder.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatGardenActor.h"

namespace RetreatGardenPlacement
{
	// Test both pairs of local axes. Flush edges of adjacent beds are allowed.
	bool Overlaps(const FRetreatGardenItem& Item, FVector Center, const FQuat& Facing, FVector2D HalfSize)
	{
		const FQuat Turn = Item.Transform().GetRotation();
		const FVector Half = Item.HalfSize();
		const double C = FMath::Abs(Turn.GetAxisX() | Facing.GetAxisX());
		const double S = FMath::Abs(Turn.GetAxisX() | Facing.GetAxisY());
		const FVector Delta = Item.Position - Center;
		const FVector A = Turn.UnrotateVector(Delta), B = Facing.UnrotateVector(Delta);
		return FMath::Abs(A.X) < Half.X + C * HalfSize.X + S * HalfSize.Y - .01 &&
		       FMath::Abs(A.Y) < Half.Y + C * HalfSize.Y + S * HalfSize.X - .01 &&
		       FMath::Abs(B.X) < HalfSize.X + C * Half.X + S * Half.Y - .01 &&
		       FMath::Abs(B.Y) < HalfSize.Y + C * Half.Y + S * Half.X - .01;
	}

	bool JoinsFence(const FRetreatGardenItem& A, const FRetreatGardenItem& B)
	{
		if (A.Kind != ERetreatGarden::Fence || B.Kind != ERetreatGarden::Fence) return false;
		// Only the posts may meet. A run doubling back along a neighbour is still blocked.
		for (double I : {-1., 1.})
			for (double J : {-1., 1.})
			{
				const FVector U = A.Transform().GetUnitAxis(EAxis::X) * I;
				const FVector V = B.Transform().GetUnitAxis(EAxis::X) * J;
				if ((U | V) > .5001) continue;
				const FVector EndA = A.Position + U * (A.Length * .5);
				const FVector EndB = B.Position + V * (B.Length * .5);
				if (FVector::DistSquared2D(EndA, EndB) <= 1.) return true;
			}
		return false;
	}

	FVector SnapPost(const TArray<FRetreatGardenItem>& Items, FVector Point, FVector* Outward = nullptr)
	{
		FVector Result = Point;
		double Best = 40. * 40.;
		for (const auto& Fence : Items)
		{
			if (Fence.Kind != ERetreatGarden::Fence) continue;
			for (double Sign : {-1., 1.})
			{
				const FVector Axis = Fence.Transform().GetUnitAxis(EAxis::X) * Sign;
				const FVector Post = Fence.Position + Axis * (Fence.Length * .5);
				const double Dist = FVector::DistSquared2D(Point, Post);
				if (Dist > Best) continue;
				Best = Dist;
				Result = FVector(Post.X, Post.Y, 0);
				if (Outward) *Outward = Axis;
			}
		}
		return Result;
	}

	bool CoversPath(const FRetreatGardenItem& Item, const TMap<FIntPoint, ERetreatPath>& Paths)
	{
		if (Paths.IsEmpty()) return false;
		constexpr double Pitch = RetreatLayout::PathSize;
		const auto Cell = [=](FVector V)
		{
			return FIntPoint(FMath::FloorToInt32(V.X / Pitch), FMath::FloorToInt32(V.Y / Pitch));
		};
		const FQuat Turn = Item.Transform().GetRotation();
		const FVector Half = Item.HalfSize();
		const FVector Extent = Turn.GetAxisX().GetAbs() * Half.X + Turn.GetAxisY().GetAbs() * Half.Y;
		const auto A = Cell(Item.Position - Extent), B = Cell(Item.Position + Extent);
		for (int32 X = A.X; X <= B.X; ++X)
			for (int32 Y = A.Y; Y <= B.Y; ++Y)
			{
				const FVector At((X + .5) * Pitch, (Y + .5) * Pitch, 0);
				if (Paths.Contains({X, Y}) && Overlaps(Item, At, FQuat::Identity, FVector2D(Pitch * .5))) return true;
			}
		return false;
	}
}

bool ARetreatBuilder::GardenOverlaps(FVector Center, const FQuat& Facing, FVector2D HalfSize) const
{
	for (const auto& Item : Garden())
		if (RetreatGardenPlacement::Overlaps(Item, Center, Facing, HalfSize)) return true;
	return false;
}

void ARetreatBuilder::DraftGarden(FVector Point, bool bStart)
{
	using namespace RetreatGardenPlacement;
	Point = FVector(FMath::GridSnap(Point.X, 10.), FMath::GridSnap(Point.Y, 10.), 0.);
	if (bStart)
	{
		Drag.Emplace();
		Drag->GardenStart = Point;
		Drag->GardenItem.Emplace().Id = FGuid::NewGuid();
	}

	auto& Item = Draft.GardenItem.Emplace();
	if (Drag.IsSet() && Drag->GardenItem.IsSet()) Item.Id = Drag->GardenItem->Id;
	Item.Position = Point;
	Item.Yaw = Rotation * 15.f;
	Item.Length = 0;
	switch (Tool)
	{
	case ERetreatTool::Fence:
	{
		Item.Kind = ERetreatGarden::Fence;
		Item.Length = 200;
		if (Drag.IsSet() && FVector::DistSquared2D(Point, Drag->GardenStart) > 40. * 40.)
		{
			const FVector Start = SnapPost(Garden(), Drag->GardenStart);
			const FVector Delta = SnapPost(Garden(), Point) - Start;
			const int32 Length = FMath::RoundToInt32(Delta.Size2D());
			Item.Length = FMath::Clamp(Length, 100, 1000);
			if (Length > 1000 || Length == 0) Draft.Error = TEXT("limit");
			Item.Yaw = FRotator::ClampAxis(Delta.Rotation().Yaw);
			Item.Position = Start + Item.Transform().GetUnitAxis(EAxis::X) * (Item.Length * .5);
		}
		else
		{
			FVector Outward = FVector::ZeroVector;
			const FVector Post = SnapPost(Garden(), Point, &Outward);
			const FVector Axis = Item.Transform().GetUnitAxis(EAxis::X);
			if (!Outward.IsZero()) Item.Position = Post + Axis * ((Outward | Axis) < -.0001 ? -100. : 100.);
		}
		break;
	}
	case ERetreatTool::Bed:
		Item.Kind = ERetreatGarden::Bed;
		break;
	case ERetreatTool::Bush:
		Item.Kind = ERetreatGarden::Bush;
		break;
	default:
		Item.Kind = ERetreatGarden::Flowers;
		break;
	}
	if (bStart) Drag->GardenItem = Item;
	if (Garden().Num() >= 4096) Draft.Error = TEXT("limit");
	if (!Draft.Error.IsNone()) return;

	const FVector Half = Item.HalfSize();
	const FQuat Facing = Item.Transform().GetRotation();
	// Cover a long rectangle with overlapping squares. This keeps the actual width of a
	// narrow fence alongside a winding bank, even if the bank crosses between the ends.
	const int32 Pieces = FMath::CeilToInt32(Half.X / Half.Y);
	for (int32 I = 0; I < Pieces; ++I)
	{
		const double Along = Pieces == 1 ? 0. : (Half.X - Half.Y) * (2. * I / (Pieces - 1) - 1.);
		const FVector P = Item.Position + Facing.GetAxisX() * Along;
		if (!InBounds(P, Facing, Half.Y + 2.))
		{
			Draft.Error = TEXT("outside");
			return;
		}
		if (HasGroundCover(P, Facing, Half.Y))
		{
			Draft.Error = TEXT("blocked");
			return;
		}
	}

	for (const auto& Other : Garden())
		if (Overlaps(Other, Item.Position, Facing, FVector2D(Half)) && !JoinsFence(Item, Other))
		{
			Draft.Error = TEXT("blocked");
			return;
		}
	if (CoversPath(Item, Paths()))
	{
		Draft.Error = TEXT("blocked");
		return;
	}
	for (const auto& Plan : Buildings())
	{
		const auto Transform = Plan.Transform();
		for (const auto& Door : Plan.Openings)
		{
			if (!Door.bDoor) continue;
			const RetreatLayout::FWall Wall{Door.Side, Door.Line, 0, 0};
			const FVector Front = Transform.TransformPosition(Wall.Point(Door.Along, 0, 80));
			const FVector2D Landing = Door.Side % 2 ? FVector2D(50, 80) : FVector2D(80, 50);
			if (Overlaps(Item, Front, Transform.GetRotation(), Landing))
			{
				Draft.Error = TEXT("no_space");
				return;
			}
		}
		constexpr double Size = RetreatLayout::Size;
		for (const auto& Tile : Plan.Floors)
		{
			const FVector Local((Tile.Key.X + .5) * Size, (Tile.Key.Y + .5) * Size, 0);
			if (Overlaps(Item, Transform.TransformPosition(Local), Transform.GetRotation(), FVector2D(Size * .5)))
			{
				Draft.Error = TEXT("blocked");
				return;
			}
		}
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatGardenPlacement), false, this);
	if (Controller.IsValid()) Query.AddIgnoredActor(Controller->GetPawn());
	// Fence colliders must not veto a joint already accepted by the footprint test.
	for (const auto& Pair : GardenActors)
		Query.AddIgnoredActor(Pair.Value.Get());
	const auto Sample = [&](FVector P, double& Height)
	{
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, P + FVector(0, 0, 80), P - FVector(0, 0, 80),
		                                          ECC_Visibility, Query)) return false;
		if (FMath::Abs(Ground.ImpactPoint.Z) > 16. || Ground.ImpactNormal.Z < .94) return false;
		Height = Ground.ImpactPoint.Z;
		return true;
	};
	if (!Sample(Item.Position, Item.Position.Z))
	{
		Draft.Error = TEXT("slope");
		return;
	}
	const int32 Steps = FMath::CeilToInt32(Half.X * 2. / 100.);
	for (int32 I = 0; I <= Steps; ++I)
	{
		const double X = Half.X * (2. * I / Steps - 1.);
		for (double Y : {-Half.Y, Half.Y})
		{
			double Height;
			if (!Sample(Item.Position + Facing.RotateVector(FVector(X, Y, 0)), Height) ||
			    FMath::Abs(Height - Item.Position.Z) > 7.)
			{
				Draft.Error = TEXT("slope");
				return;
			}
		}
	}
	const FVector Probe = Item.Position + FVector(0, 0, Half.Z + 4.);
	const FVector Volume = Half - FVector(.1, .1, 4.);
	if (GetWorld()->OverlapBlockingTestByChannel(Probe, Facing, ECC_Pawn, FCollisionShape::MakeBox(Volume), Query))
		Draft.Error = TEXT("blocked");
}

bool ARetreatBuilder::PickGardenForErase()
{
	if (Draft.Ray.Z >= -.001) return false;
	const FVector End = Draft.Eye - Draft.Ray * ((Draft.Eye.Z + 80.) / Draft.Ray.Z);
	const FRetreatGardenItem* Nearest = nullptr;
	float Best = 1.f;
	for (const auto& Item : Garden())
	{
		const auto Transform = Item.Transform();
		const FVector Half = Item.HalfSize(), Offset(0, 0, Half.Z);
		const FVector A = Transform.InverseTransformPosition(Draft.Eye) - Offset;
		const FVector B = Transform.InverseTransformPosition(End) - Offset;
		FVector Point, Normal;
		float Time;
		if (FMath::LineExtentBoxIntersection(FBox(-Half, Half), A, B, FVector::ZeroVector, Point, Normal, Time) &&
		    Time < Best)
		{
			Best = Time;
			Nearest = &Item;
		}
	}
	if (!Nearest) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatGardenPick), false, this);
	if (Controller.IsValid()) Query.AddIgnoredActor(Controller->GetPawn());
	if (const auto* Actor = GardenActors.Find(Nearest->Id)) Query.AddIgnoredActor(Actor->Get());
	const FVector Hit = FMath::Lerp(Draft.Eye, End, double(Best));
	if (GetWorld()->LineTraceTestByChannel(Draft.Eye, Hit, ECC_Visibility, Query)) return false;
	Draft.GardenItem = *Nearest;
	return true;
}
