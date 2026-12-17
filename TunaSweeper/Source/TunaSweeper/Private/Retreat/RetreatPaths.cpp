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

	bool Sample(UWorld* World, FVector& P, const FCollisionQueryParams& Query)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 80), P - FVector(0, 0, 80), ECC_Visibility,
		                                     Query) ||
		    FMath::Abs(Hit.ImpactPoint.Z) > 16 || Hit.ImpactNormal.Z < .94)
			return false;
		P.Z = Hit.ImpactPoint.Z;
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
		for (int32 DX = -2; DX <= 2; ++DX)
			for (int32 DY = -2; DY <= 2; ++DY)
			{
				const FIntPoint P = At + FIntPoint(DX, DY);
				FVector Ground = Center(P);
				if ((Cursor - FVector2D(Ground)).SizeSquared() > Brush * Brush || BrushState.Stroke.Contains(P) ||
				    Visited.Contains(P) || Paths().FindRef(P) == Kind)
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
					    HasGroundCover(Ground, FQuat::Identity, Half))
						continue;
				}
				BrushState.Stroke.Add(P);
			}
	}
	if (BrushState.Stroke.IsEmpty()) return;
	Draft.Error = NAME_None;
	for (FIntPoint P : BrushState.Stroke)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const FIntPoint D = RetreatLayout::Direction(I);
			if (BrushState.Stroke.Contains(P + D)) continue;
			const FVector Mid = Center(P) + FVector(D.X * Half, D.Y * Half, 4);
			const FVector Along(-D.Y * Half, D.X * Half, 0);
			Draft.Lines.Add(Mid - Along);
			Draft.Lines.Add(Mid + Along);
		}
	}
}

void ARetreatBuilder::PaintPath()
{
	if (!Drag.IsSet() || Drag->Stroke.IsEmpty()) return;
	const ERetreatPath Kind = RetreatPaths::Paint(Tool);
	auto& Before = Remember().Paths;
	for (const auto& P : Drag->Stroke)
	{
		Before.Add(P, State->Paths.FindRef(P));
		if (Kind == ERetreatPath::Grass)
			State->Paths.Remove(P);
		else
			State->Paths.Add(P, Kind);
	}
	RebuildPaths();
	GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
}

namespace RetreatPaths
{
	struct FSurface
	{
		FProcMeshSection Section;

		uint32 Vertex(FVector Position, FLinearColor Color)
		{
			Section.SectionLocalBox += Position;
			auto& V = Section.ProcVertexBuffer.AddDefaulted_GetRef();
			V.Position = Position;
			V.Normal = FVector::UpVector;
			V.Color = Color.ToFColor(false);
			return Section.ProcVertexBuffer.Num() - 1;
		}

		void Face(uint32 A, uint32 B, uint32 C)
		{
			Section.ProcIndexBuffer.Append({A, C, B});
		}

		// Clip the corners of each slab and bevel its lip down into the soil.
		void Stone(const FVector* Corners, FVector Mid, FRandomStream& Random)
		{
			static const FColor Palette[] = {
			    {114, 126, 131}, {139, 137, 125}, {97, 113, 121}, {145, 153, 153}, {117, 131, 148}};
			const auto Tint = FLinearColor::FromSRGBColor(Palette[Random.RandRange(0, UE_ARRAY_COUNT(Palette) - 1)]);
			const FVector Rise(0, 0, Random.FRandRange(2.2f, 3.4f));
			const uint32 CenterIndex = Vertex(Mid + Rise, Tint);
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector A = Corners[I], B = Corners[(I + 1) % 4];
				for (double Cut : {Random.FRandRange(.09f, .27f), Random.FRandRange(.73f, .91f)})
				{
					const FVector Q = FMath::Lerp(A, B, Cut);
					Vertex(FMath::Lerp(Mid, Q, .84) + Rise, Tint * Random.FRandRange(.94f, 1.06f));
					Vertex(FMath::Lerp(Mid, Q, .96) + FVector(0, 0, .15), Tint * .41f);
				}
			}
			for (uint32 I = 0; I < 8; ++I)
			{
				const uint32 A = CenterIndex + 1 + I * 2, B = CenterIndex + 1 + ((I + 1) % 8) * 2;
				Face(CenterIndex, A, B);
				Face(A, A + 1, B + 1);
				Face(A, B + 1, B);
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
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatSurface), false);
	if (const auto* PC = GetWorld()->GetFirstPlayerController()) Query.AddIgnoredActor(PC->GetPawn());
	for (const auto& Pair : Houses)
		Query.AddIgnoredActor(Pair.Value.Get());

	// Adjacent tiles sample exactly the same corners. Pull isolated corners toward the trail,
	// and vary them deterministically so curves, forks and paving survive a reload unchanged.
	TMap<FIntPoint, FVector> Cached;
	const auto Corner = [&](FIntPoint P)
	{
		if (const auto* Found = Cached.Find(P)) return *Found;
		FVector V(P.X * Pitch, P.Y * Pitch, 0);
		FVector Bias = FVector::ZeroVector;
		int32 Count = 0;
		for (FIntPoint At : {P, P - Right, P - Up, P - Right - Up})
		{
			if (!Paths().Contains(At)) continue;
			Bias += Center(At) - V;
			++Count;
		}
		FRandomStream Seed(GetTypeHash(P));
		const float Wobble = Count == 4 ? 8.f : 3.5f;
		// Round the two sides of a bend in opposite directions.
		if (Count == 1) V += Bias * .7; // Convex tip
		if (Count == 3)
		{
			const auto Rounded = V - Bias * .7;
			if (InBounds(Rounded, FQuat::Identity, 4)) V = Rounded;
		}
		V += FVector(Seed.FRandRange(-Wobble, Wobble), Seed.FRandRange(-Wobble, Wobble), 0);
		Sample(GetWorld(), V, Query);
		V.Z += 1.1;
		Cached.Add(P, V);
		return V;
	};

	FSurface Mesh;
	for (const auto& Entry : Paths())
	{
		const FIntPoint P = Entry.Key;
		const FVector Points[] = {Corner(P), Corner(P + Right), Corner(P + Right + Up), Corner(P + Up)};
		const FVector Mid = (Points[0] + Points[1] + Points[2] + Points[3]) * .25;
		const bool bStone = Entry.Value == ERetreatPath::Stone;
		const FLinearColor Earth = FLinearColor::FromSRGBColor(bStone ? FColor(76, 70, 58) : FColor(164, 100, 55));
		const uint32 Root = Mesh.Vertex(Mid, Earth);
		const FIntPoint Sides[] = {P - Up, P + Right, P + Up, P - Right};
		for (int32 I = 0; I < 4; ++I)
		{
			const auto& V = Points[I];
			const float Noise = FMath::PerlinNoise2D(FVector2D(V) * .021);
			const bool bEdge = !Paths().Contains(Sides[I]) || !Paths().Contains(Sides[(I + 3) % 4]);
			Mesh.Vertex(V, Earth * ((bEdge ? .62f : .97f) + .39f * Noise));
		}
		for (uint32 I = 0; I < 4; ++I)
			Mesh.Face(Root, Root + 1 + I, Root + 1 + (I + 1) % 4);
		FRandomStream Seed(GetTypeHash(P) ^ 0x3875);
		if (bStone)
			Mesh.Stone(Points, Mid, Seed);
		else if (Seed.FRand() < .54f)
			Mesh.Pebbles(Mid, Seed);
	}
	PathSurface->SetProcMeshSection(0, Mesh.Section);
	PathSurface->SetMaterial(0, PathMaterial);
}
