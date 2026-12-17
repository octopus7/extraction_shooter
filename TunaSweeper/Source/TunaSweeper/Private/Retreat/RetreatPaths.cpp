#include "Retreat/RetreatBuilder.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Player/TunaSweeperPlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatSave.h"
#include "Retreat/RetreatSubsystem.h"

namespace RetreatPaths
{
	constexpr double Pitch = RetreatLayout::PathSize;
	constexpr double Half = Pitch * .5;
	constexpr double Brush = 85.;
	constexpr double SoilLift = 1.1;
	const FIntPoint Right(1, 0), Up(0, 1);

	FIntPoint Cell(FVector2D Point)
	{
		return {FMath::FloorToInt32(Point.X / Pitch), FMath::FloorToInt32(Point.Y / Pitch)};
	}

	FVector Center(FIntPoint P)
	{
		return FVector(P.X * Pitch + Half, P.Y * Pitch + Half, 0);
	}

	ERetreatPath Paint(ERetreatTool Tool)
	{
		if (Tool == ERetreatTool::DirtPath) return ERetreatPath::Dirt;
		if (Tool == ERetreatTool::StonePath) return ERetreatPath::Stone;
		return ERetreatPath::Grass;
	}

	bool HasDirt(ERetreatPath Kind)
	{
		return Kind == ERetreatPath::Dirt || Kind == ERetreatPath::StoneOnDirt;
	}

	bool HasStone(ERetreatPath Kind)
	{
		return Kind == ERetreatPath::Stone || Kind == ERetreatPath::StoneOnDirt;
	}

	ERetreatPath ApplyBrush(ERetreatPath Current, ERetreatPath BrushType)
	{
		if (BrushType == ERetreatPath::Stone) return HasDirt(Current) ? ERetreatPath::StoneOnDirt : ERetreatPath::Stone;
		if (BrushType == ERetreatPath::Dirt || Current == ERetreatPath::StoneOnDirt) return ERetreatPath::Dirt;
		return ERetreatPath::Grass;
	}

	bool Sample(UWorld* World, FVector& P, const FCollisionQueryParams& Query, FVector* Normal = nullptr)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 80), P - FVector(0, 0, 80), ECC_Visibility,
		                                     Query) ||
		    FMath::Abs(Hit.ImpactPoint.Z) > 16 || Hit.ImpactNormal.Z < .94)
			return false;
		P.Z = Hit.ImpactPoint.Z;
		if (Normal) *Normal = Hit.ImpactNormal;
		return true;
	}
}

const TMap<FIntPoint, ERetreatPath>& ARetreatBuilder::Paths() const
{
	static const TMap<FIntPoint, ERetreatPath> Empty;
	return State ? State->Paths : Empty;
}

bool ARetreatBuilder::PathTouchesFloor(const FRetreatPlan& Plan, FIntPoint Cell) const
{
	using namespace RetreatPaths;
	if (Paths().IsEmpty()) return false;
	const auto Transform = Plan.Transform();
	const double Radius = RetreatLayout::Size * .5;
	const FVector Base =
	    Transform.TransformPosition(FVector(Cell.X * Radius * 2 + Radius, Cell.Y * Radius * 2 + Radius, 0));
	// A free-standing house can be rotated in 15 degree steps. Check both pairs of axes.
	const FVector Axis = Transform.GetUnitAxis(EAxis::X);
	const double Projected = FMath::Abs(Axis.X) + FMath::Abs(Axis.Y);
	const double WorldExtent = Radius * Projected + Half - .01;
	const double LocalExtent = Half * Projected + Radius - .01;
	const FIntPoint First = RetreatPaths::Cell(FVector2D(Base) - FVector2D(WorldExtent, WorldExtent));
	const FIntPoint Last = RetreatPaths::Cell(FVector2D(Base) + FVector2D(WorldExtent, WorldExtent));
	for (int32 X = First.X; X <= Last.X; ++X)
		for (int32 Y = First.Y; Y <= Last.Y; ++Y)
		{
			if (!Paths().Contains({X, Y})) continue;
			const FVector D = Center({X, Y}) - Base;
			const FVector Local = Transform.InverseTransformVector(D);
			if (D.GetAbsMax() < WorldExtent && Local.GetAbsMax() < LocalExtent) return true;
		}
	return false;
}

void ARetreatBuilder::DraftPath(FVector Point, bool bStart)
{
	using namespace RetreatPaths;
	if (bStart && !Drag.IsSet()) Drag.Emplace();
	FDrag Preview;
	FDrag& BrushState = Drag.IsSet() ? Drag.GetValue() : Preview;
	BrushState.bPath = Draft.bPath = true;
	const FVector2D B(Point);
	const FVector2D A = BrushState.LastBrush.Get(B);
	BrushState.LastBrush = B;
	const ERetreatPath Kind = Paint(Tool);
	const bool bErase = Kind == ERetreatPath::Grass;
	Draft.Error = bErase ? TEXT("invalid_target") : TEXT("blocked");
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatPaint), false, Controller->GetPawn());

	// Interpolate between samples, including a release that arrives before the next frame.
	const int32 Steps = FMath::Clamp(FMath::CeilToInt32((B - A).Size() / Half), 1, 512);
	TSet<FIntPoint> Visited;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const FVector2D Cursor = FMath::Lerp(A, B, double(I) / Steps);
		const FIntPoint At = Cell(Cursor);
		// One eraser gesture lifts one layer, even at the junction with an unpaved trail.
		if (bErase && !BrushState.LiftStones.IsSet())
		{
			double Best = Brush * Brush;
			for (int32 DX = -2; DX <= 2; ++DX)
				for (int32 DY = -2; DY <= 2; ++DY)
				{
					const FIntPoint P = At + FIntPoint(DX, DY);
					const double Distance = (Cursor - FVector2D(Center(P))).SizeSquared();
					if (Distance > Best || !Paths().Contains(P)) continue;
					BrushState.LiftStones = HasStone(Paths().FindRef(P));
					Best = Distance;
				}
			if (!BrushState.LiftStones.IsSet()) continue;
		}
		for (int32 DX = -2; DX <= 2; ++DX)
			for (int32 DY = -2; DY <= 2; ++DY)
			{
				const FIntPoint P = At + FIntPoint(DX, DY);
				FVector Ground = Center(P);
				if ((Cursor - FVector2D(Ground)).SizeSquared() > Brush * Brush || BrushState.Stroke.Contains(P) ||
				    Visited.Contains(P))
					continue;
				const auto Current = Paths().FindRef(P);
				if (ApplyBrush(Current, Kind) == Current ||
				    (bErase && BrushState.LiftStones.GetValue() != HasStone(Current)))
					continue;
				Visited.Add(P);
				if (!InBounds(Ground, FQuat::Identity, Half + 4))
				{
					Draft.Error = TEXT("outside");
					continue;
				}
				if (!bErase)
				{
					if (!Sample(GetWorld(), Ground, Query)) continue;
					if (GetWorld()->OverlapBlockingTestByChannel(
					        Ground + FVector(0, 0, 86), FQuat::Identity, ECC_Pawn,
					        FCollisionShape::MakeBox(FVector(Half - .1, Half - .1, 76)), Query) ||
					    HasGroundCover(Ground, FQuat::Identity, Half) ||
					    GardenOverlaps(Ground, FQuat::Identity, FVector2D(Half, Half)))
						continue;
				}
				BrushState.Stroke.Add(P);
			}
	}
	if (BrushState.Stroke.IsEmpty())
	{
		if (!bErase) Draft.PathCells.Add(Cell(B));
		return;
	}
	Draft.Error = NAME_None;
	Draft.PathCells = BrushState.Stroke;
}

void ARetreatBuilder::PaintPath()
{
	if (!Drag.IsSet() || Drag->Stroke.IsEmpty()) return;
	const ERetreatPath Kind = RetreatPaths::Paint(Tool);
	auto& Before = Remember().Paths;
	for (const auto& P : Drag->Stroke)
	{
		const auto Current = State->Paths.FindRef(P);
		Before.Add(P, Current);
		const auto Next = RetreatPaths::ApplyBrush(Current, Kind);
		if (Next == ERetreatPath::Grass)
			State->Paths.Remove(P);
		else
			State->Paths.Add(P, Next);
	}
	RebuildPaths();
	GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
}

namespace RetreatPaths
{
	// A saved cell records brush coverage only. Scatter large and small sites across the
	// meadow, then divide the space between sites in proportion to their stone sizes.
	using FOutline = TArray<FVector2D, TInlineAllocator<24>>;

	void ClipToPlane(FOutline& Polygon, FVector2D Normal, double Distance)
	{
		if (Polygon.IsEmpty()) return;
		FOutline Clipped;
		FVector2D A = Polygon.Last();
		double DA = (A | Normal) - Distance;
		for (FVector2D B : Polygon)
		{
			const double DB = (B | Normal) - Distance;
			if ((DA > 0) != (DB > 0)) Clipped.Add(FMath::Lerp(A, B, DA / (DA - DB)));
			if (DB <= 0) Clipped.Add(B);
			A = B;
			DA = DB;
		}
		Polygon = MoveTemp(Clipped);
	}

	struct FSlatePiece
	{
		FOutline Corners;
		int32 Seed = 0;
	};

	struct FStoneField
	{
		static constexpr int32 Cells = 28;
		static constexpr double Span = Cells * Pitch;
		TArray<FSlatePiece> Buckets[Cells * Cells];

		// A periodic neighbourhood keeps the spacing continuous across the seam, including
		// negative coordinates. The pattern is shared across brushes, levels and save slots.
		static FVector2D Delta(FVector2D D)
		{
			return D - FVector2D(FMath::GridSnap(D.X, Span), FMath::GridSnap(D.Y, Span));
		}

		static int32 Bucket(FIntPoint P)
		{
			return (P.X % Cells + Cells) % Cells + Cells * ((P.Y % Cells + Cells) % Cells);
		}

		FStoneField()
		{
			struct FSite
			{
				FVector2D At;
				double Radius;
			};
			TArray<FSite> Sites;
			FRandomStream Random(0x51773a);
			for (int32 I = 0; I < 2300; ++I)
			{
				const double X = Random.FRand() * Span;
				const double Y = Random.FRand() * Span;
				const FVector2D At(X, Y);
				const double Radius = I < 820 ? Random.FRandRange(21.f, 38.f) : Random.FRandRange(11.f, 24.f);
				if (!Sites.ContainsByPredicate(
				        [&](const FSite& Other)
				        { return Delta(At - Other.At).SizeSquared() < FMath::Square(Radius + Other.Radius); }))
					Sites.Add({At, Radius});
			}
			for (const FSite& Site : Sites)
			{
				const FIntPoint P = Cell(Site.At);
				FSlatePiece& Stone = Buckets[Bucket(P)].AddDefaulted_GetRef();
				Stone.Seed = Random.GetUnsignedInt();
				const double Limit = 1.65 * Site.Radius;
				const double Phase = Random.FRandRange(0.f, 1.f);
				for (int32 I = 0; I < 7; ++I)
				{
					const double Angle = Phase + I * UE_TWO_PI / 7.;
					Stone.Corners.Add(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Limit);
				}
				const double Gap = Random.FRandRange(1.7f, 3.9f);
				for (const FSite& Other : Sites)
				{
					const auto D = Delta(Other.At - Site.At);
					if (&Site == &Other || D.SizeSquared() > FMath::Square(Limit + 1.65 * Other.Radius)) continue;
					const double Dist = D.Size();
					ClipToPlane(Stone.Corners, D / Dist, Dist * Site.Radius / (Site.Radius + Other.Radius) - Gap);
				}
				for (auto& Corner : Stone.Corners)
					Corner += Site.At - FVector2D(Center(P));
			}
		}
	};

	FOutline Flagstone(const FSlatePiece& Piece, FVector2D Origin, uint8 OpenSides, FRandomStream& Random)
	{
		FOutline Polygon = Piece.Corners;
		for (int32 I = 0; I < 4; ++I)
		{
			if (!(OpenSides & (1 << I))) continue;
			const FVector2D Axis(RetreatLayout::Direction(I));
			const double Tilt = Random.FRandRange(-.12f, .12f);
			ClipToPlane(Polygon, Axis + FVector2D(-Axis.Y, Axis.X) * Tilt, Half - Random.FRandRange(0.f, 6.f));
		}
		if (Polygon.Num() < 3) return {};
		for (int32 I = Polygon.Num() - 1; I >= 0 && Polygon.Num() > 3; --I)
		{
			const int32 J = (I + 1) % Polygon.Num();
			if ((Polygon[J] - Polygon[I]).SizeSquared() > 30.) continue;
			Polygon[J] = (Polygon[I] + Polygon[J]) * .5;
			Polygon.RemoveAt(I, 1, EAllowShrinking::No);
		}
		FOutline Rim;
		double Area = 0.;
		for (int32 I = 0; I < Polygon.Num(); ++I)
		{
			const auto A = Polygon[I], B = Polygon[(I + 1) % Polygon.Num()];
			Area += A ^ B;
			// Unequal cuts leave some sharp split faces among the worn corners.
			Rim.Add(Origin + FMath::Lerp(A, B, double(Random.FRandRange(.045f, .23f))));
			if ((B - A).SizeSquared() > 115.)
				Rim.Add(Origin + FMath::Lerp(A, B, double(Random.FRandRange(.71f, .94f))));
		}
		if (Area < 160.) Rim.Reset();
		return Rim;
	}

	struct FSurface
	{
		FProcMeshSection Section;

		uint32 Vertex(FVector Position, FLinearColor Color, FVector Normal = FVector::UpVector)
		{
			Section.SectionLocalBox += Position;
			auto& V = Section.ProcVertexBuffer.AddDefaulted_GetRef();
			V.Position = Position;
			V.UV0 = FVector2D(Position);
			V.Normal = Normal;
			V.Tangent = FProcMeshTangent(
			    (FMath::Abs(Normal.Z) > .9 ? FVector::RightVector : FVector::UpVector).Cross(Normal).GetSafeNormal(),
			    false);
			V.Color = Color.ToFColor(false);
			return Section.ProcVertexBuffer.Num() - 1;
		}

		void Face(uint32 A, uint32 B, uint32 C)
		{
			Section.ProcIndexBuffer.Append({A, C, B});
		}

		void Stone(const FSlatePiece& Piece, FIntPoint P, FVector Ground, FVector UpNormal, uint8 OpenSides,
		           bool bOnDirt)
		{
			FRandomStream Random(GetTypeHash(P) ^ Piece.Seed);
			const FOutline Rim = Flagstone(Piece, FVector2D(Ground), OpenSides, Random);
			if (Rim.Num() < 3) return;
			FVector2D Average(0., 0.);
			for (const auto& Point : Rim)
				Average += Point;
			Average /= Rim.Num();

			// Let the slate follow the terrain. Bury the skirt, then give the stone a
			// broken edge, a sloping bevel and a shallow, subtly mottled top.
			const auto OnGround = [&](FVector2D Point)
			{
				FVector Delta(Point - FVector2D(Ground), 0);
				Delta.Z = -(Delta | UpNormal) / UpNormal.Z;
				return Ground + Delta;
			};
			const FVector Mid = OnGround(Average);
			const double Height = Random.FRandRange(2.55f, 4.45f) + (bOnDirt ? SoilLift : 0.);
			const double Lip = Random.FRandRange(1.6f, 3.0f);
			static const FColor Palette[] = {{110, 112, 107}, {88, 97, 101},   {125, 119, 103}, {114, 119, 122},
			                                 {82, 92, 92},    {128, 127, 112}, {99, 96, 86}};
			const FLinearColor Tint =
			    FLinearColor::FromSRGBColor(Palette[Random.RandRange(0, UE_ARRAY_COUNT(Palette) - 1)]);
			// Preserve the outline and random sequence. Tilt the bedding plane and its shading together.
			const double Angle = Random.FRandRange(0.f, UE_TWO_PI);
			const FVector Axis =
			    FVector::VectorPlaneProject(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0), UpNormal).GetSafeNormal();
			const FVector Slope = Axis * Random.FRandRange(.021f, .054f);
			const FVector CapNormal = (UpNormal - Slope).GetSafeNormal();
			const uint32 Top = Vertex(Mid + UpNormal * (Height + .65), Tint * 1.05f, CapNormal);
			const int32 Count = Rim.Num();
			for (int32 I = 0; I < Count; ++I)
			{
				const auto& Point = Rim[I];
				const FVector D = OnGround(Point) - Mid;
				const FVector Edge = OnGround(Rim[(I + 1) % Count]) - OnGround(Rim[(I + Count - 1) % Count]);
				const FVector Out = (Edge ^ UpNormal).GetSafeNormal();
				const bool Chipped = Random.FRand() < .19f;
				const double Cut = FMath::Min(
				    D.Size() * .35, double(Chipped ? Random.FRandRange(4.f, 8.f) : Random.FRandRange(1.3f, 3.8f)));
				const double Elevation = Height + (D | Slope);
				const FVector Crown =
				    Mid + D - D.GetSafeNormal() * Cut + UpNormal * (Elevation + Random.FRandRange(-.64f, .26f));
				const FVector Shoulder =
				    Mid + D + UpNormal * (Elevation - Lip - (Chipped ? 1.45 : 0.) + Random.FRandRange(-.6f, .6f));
				const float Grain = 1.f + FMath::PerlinNoise2D(Point * .047) * .32f + Random.FRandRange(-.105f, .105f);
				const FVector Bevel = (Out * Random.FRandRange(.48f, 1.18f) + CapNormal).GetSafeNormal();
				Vertex(Crown, Tint * Grain, (CapNormal + Out * Random.FRandRange(.01f, .11f)).GetSafeNormal());
				Vertex(Crown, Tint * (Grain * (Chipped ? .8f : 1.04f)), Bevel);
				Vertex(Shoulder, Tint * (Grain * .78f), Bevel);
				Vertex(Shoulder, Tint * (Grain * .74f), Out);
				Vertex(Shoulder - D * Random.FRandRange(.01f, .09f) - UpNormal * 7., Tint * .37f, Out);
			}
			for (int32 I = 0; I < Count; ++I)
			{
				const uint32 A = Top + 1 + I * 5, B = Top + 1 + ((I + 1) % Count) * 5;
				Face(Top, A, B);
				for (uint32 Band : {1u, 3u})
				{
					Face(A + Band, A + Band + 1, B + Band + 1);
					Face(A + Band, B + Band + 1, B + Band);
				}
			}
		}

		// The mesh spans the centres of four brush cells. UV1.x carries the filtered soil coverage
		// across their shared edges. Only the finished trail uses the material's broken outer fringe.
		void TrailQuad(const FVector Corners[4], const double Coverage[4], bool bPreview)
		{
			auto Add = [&](FVector V, double Weight)
			{
				const uint32 Index = Vertex(V, FLinearColor::White);
				Section.ProcVertexBuffer[Index].UV1 = FVector2D(Weight, 1.);
				return Index;
			};
			const bool bInterior = Coverage[0] == 1. && Coverage[1] == 1. && Coverage[2] == 1. && Coverage[3] == 1.;
			const int32 Divisions = bInterior ? 1 : 3;
			uint32 Grid[4][4];
			for (int32 Y = 0; Y <= Divisions; ++Y)
				for (int32 X = 0; X <= Divisions; ++X)
				{
					const double U = X / double(Divisions), V = Y / double(Divisions);
					const auto SampleQuad = [](const auto* Values, double S, double T)
					{
						return FMath::Lerp(FMath::Lerp(Values[0], Values[1], S), FMath::Lerp(Values[3], Values[2], S),
						                   T);
					};
					const auto Ease = [](double T) { return T + .52 * T * (1. - T) * (2. * T - 1.); };
					Grid[Y][X] = Add(SampleQuad(Corners, U, V), SampleQuad(Coverage, Ease(U), Ease(V)));
				}

			// The ghost uses a shared hologram material. Clip it at the average edge of the worn band.
			auto Triangle = [&](uint32 A, uint32 B, uint32 C)
			{
				if (!bPreview || bInterior) return Face(A, B, C);
				const auto& V = Section.ProcVertexBuffer;
				uint32 Polygon[4];
				int32 Count = 0;
				uint32 Prev = C;
				for (const uint32 I : {A, B, C})
				{
					const double W0 = V[Prev].UV1.X, W1 = V[I].UV1.X;
					if ((W0 < .5) != (W1 < .5))
						Polygon[Count++] = Add(FMath::Lerp(V[Prev].Position, V[I].Position, (.5 - W0) / (W1 - W0)), .5);
					if (W1 >= .5) Polygon[Count++] = I;
					Prev = I;
				}
				for (int32 I = 2; I < Count; ++I)
					Face(Polygon[0], Polygon[I - 1], Polygon[I]);
			};
			for (int32 Y = 0; Y < Divisions; ++Y)
				for (int32 X = 0; X < Divisions; ++X)
				{
					Triangle(Grid[Y][X], Grid[Y][X + 1], Grid[Y + 1][X + 1]);
					Triangle(Grid[Y][X], Grid[Y + 1][X + 1], Grid[Y + 1][X]);
				}
		}

		void Pebbles(FVector Mid, FRandomStream& Random)
		{
			for (int32 J = 0; J < 2; ++J)
			{
				const double R = Random.FRandRange(1.2f, 4.7f);
				const FVector At = Mid + FVector(Random.FRandRange(-11, 11), Random.FRandRange(-11, 11), .28);
				const FLinearColor Sand = FLinearColor::FromSRGBColor(FColor(218, 175, 121));
				const uint32 I = Vertex(At + FVector(0, 0, 1.2), Sand);
				Vertex(At + FVector(R, 0, 0), Sand * .7f);
				Vertex(At + FVector(.3 * R, .6 * R, 0), Sand * .83f);
				Vertex(At + FVector(-R, .1 * R, 0), Sand * .58f);
				Vertex(At + FVector(-.3 * R, -.75 * R, 0), Sand * .4f);
				for (uint32 K = 0; K < 4; ++K)
					Face(I, I + 1 + K, I + 1 + (K + 1) % 4);
			}
		}
	};
}

void ARetreatBuilder::CacheLawn()
{
	// The authored meadow has static clumps. Keep the original transforms in this game world only.
	FBox2D Bounds(ForceInit);
	for (const FVector& Point : Border)
		Bounds += FVector2D(Point);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Fields(*It);
		for (auto* Field : Fields)
		{
			if (!Field->GetStaticMesh() || Field->GetStaticMesh()->GetFName() != TEXT("SM_ForestLawnGrass")) continue;
			for (int32 Index = 0; Index < Field->GetInstanceCount(); ++Index)
			{
				FTransform Transform;
				if (Field->GetInstanceTransform(Index, Transform, true) &&
				    Bounds.IsInside(FVector2D(Transform.GetLocation())) &&
				    InBounds(Transform.GetLocation(), FQuat::Identity, 1))
					Lawn.Add({Field, Index, Transform});
			}
		}
	}
}

void ARetreatBuilder::UpdateLawn()
{
	using namespace RetreatPaths;
	TSet<UInstancedStaticMeshComponent*> Changed;
	for (auto& Clump : Lawn)
	{
		auto* Field = Clump.Component.Get();
		if (!Field || !Field->GetStaticMesh()) continue;
		const FVector Pos = Clump.Original.GetLocation();
		const double Reach = Field->GetStaticMesh()->GetBounds().BoxExtent.X * Clump.Original.GetScale3D().X;
		const FVector2D Extent(Reach, Reach);
		const FIntPoint A = Cell(FVector2D(Pos) - Extent), B = Cell(FVector2D(Pos) + Extent);
		bool bCovered = false;
		if (Boundary && !Paths().IsEmpty())
			for (int32 X = A.X; X <= B.X && !bCovered; ++X)
				for (int32 Y = A.Y; Y <= B.Y; ++Y)
					if (Paths().Contains({X, Y}))
					{
						bCovered = true;
						break;
					}
		if (!bCovered && Boundary && !Garden().IsEmpty()) bCovered = GardenOverlaps(Pos, FQuat::Identity, Extent);
		if (Clump.bCovered == bCovered) continue;
		FTransform Result = Clump.Original;
		if (bCovered) Result.SetScale3D(FVector(.001));
		if (Field->UpdateInstanceTransform(Clump.Index, Result, true, false, true))
		{
			Changed.Add(Field);
			Clump.bCovered = bCovered;
		}
	}
	for (auto* Field : Changed)
		Field->MarkRenderStateDirty();
}

void ARetreatBuilder::RebuildPaths()
{
	using namespace RetreatPaths;
	UpdateLawn();
	if (Paths().IsEmpty())
	{
		PathSurface->ClearAllMeshSections();
		return;
	}
	FProcMeshSection Soil, Stones;
	MakePathMesh(Soil, Stones, false);
	const auto Submit = [this](int32 Index, const FProcMeshSection& Section)
	{
		if (Section.ProcVertexBuffer.IsEmpty())
		{
			PathSurface->ClearMeshSection(Index);
			return;
		}
		PathSurface->SetProcMeshSection(Index, Section);
		PathSurface->SetMaterial(Index, Index == 1 ? StoneMaterial : PathMaterial);
	};
	Submit(0, Soil);
	Submit(1, Stones);
}

void ARetreatBuilder::MakePathMesh(FProcMeshSection& SoilOut, FProcMeshSection& StoneOut, bool bPreview) const
{
	using namespace RetreatPaths;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatSurface), false);
	if (const auto* PC = GetWorld()->GetFirstPlayerController()) Query.AddIgnoredActor(PC->GetPawn());
	for (const auto& Pair : Houses)
		Query.AddIgnoredActor(Pair.Value.Get());

	TMap<FIntPoint, ERetreatPath> Preview;
	if (bPreview)
		for (const auto& Cell : Draft.PathCells)
		{
			const auto Current = Paths().FindRef(Cell);
			const auto Type = Tool == ERetreatTool::Erase ? Current : ApplyBrush(Current, Paint(Tool));
			Preview.Add(Cell, Type);
		}
	const auto& Surface = bPreview ? Preview : Paths();
	const auto DirtAt = [&](FIntPoint P)
	{
		const auto Kind = Surface.FindRef(P);
		return HasDirt(Kind) && (!bPreview || !HasStone(Kind));
	};
	TSet<FIntPoint> TrailQuads;
	TMap<FIntPoint, FVector> Cached;
	const auto TrailPoint = [&](FIntPoint P)
	{
		if (const auto* Found = Cached.Find(P)) return *Found;
		FVector V = Center(P);
		Sample(GetWorld(), V, Query);
		V.Z += SoilLift;
		Cached.Add(P, V);
		return V;
	};

	FSurface Mesh, Stones;
	for (const auto& Entry : Surface)
	{
		const FIntPoint P = Entry.Key;
		const bool bDirt = HasDirt(Entry.Value);
		if (HasStone(Entry.Value))
		{
			FVector Ground = Center(P), Normal = FVector::UpVector;
			if (Sample(GetWorld(), Ground, Query, &Normal) || bPreview)
			{
				static const FStoneField Field;
				uint8 OpenSides = 0;
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const auto Next = P + RetreatLayout::Direction(Side);
					if (!HasStone(Paths().FindRef(Next)) && !HasStone(Preview.FindRef(Next))) OpenSides |= 1 << Side;
				}
				for (const auto& Piece : Field.Buckets[FStoneField::Bucket(P)])
					Stones.Stone(Piece, P, Ground, Normal, OpenSides, bDirt);
			}
			if (bPreview) continue;
		}
		if (!bDirt) continue;
		for (const auto& Base : {P, P - Right, P - Up, P - Right - Up})
			TrailQuads.Add(Base);
		FRandomStream Seed(GetTypeHash(P) ^ 0x3875);
		if (Seed.FRand() < .54f) Mesh.Pebbles(TrailPoint(P), Seed);
	}

	// Filter the union once, including the soil below stones. No internal seams at bends or stroke joins.
	for (const auto& P : TrailQuads)
	{
		FVector Corners[4];
		double Coverage[4];
		int32 Index = 0;
		for (const auto& At : {P, P + Right, P + Right + Up, P + Up})
		{
			Corners[Index] = TrailPoint(At);
			const int32 Neighbors = DirtAt(At + Right) + DirtAt(At - Right) + DirtAt(At + Up) + DirtAt(At - Up);
			Coverage[Index++] = (DirtAt(At) ? .75 : 0.) + Neighbors * .0625;
		}
		Mesh.TrailQuad(Corners, Coverage, bPreview);
	}
	SoilOut = MoveTemp(Mesh.Section);
	StoneOut = MoveTemp(Stones.Section);
}
