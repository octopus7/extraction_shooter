#include "Retreat/RetreatHouse.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Retreat/RetreatLayout.h"
#include "UObject/ConstructorHelpers.h"

namespace RetreatArt
{
	const FColor Post(109, 62, 35), Trim(145, 88, 47), Honey(202, 147, 82), Stone(111, 113, 116);
	const FColor Plaster(240, 214, 171), Wood(181, 117, 65), Dark(68, 45, 33), Brass(252, 187, 56);
	const FColor Boards[] = {{184, 125, 75}, {203, 147, 93}, {191, 132, 80}, {211, 154, 97}};

	// Bake the repeated details into a single opaque section per house, with a separate glass pass.
	struct FHouseMesh
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> UV;
		TArray<int32> Indices;
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;

		void Box(FVector Center, FVector Size, FColor Color)
		{
			struct FUnitBox
			{
				TArray<FVector> P, N;
				TArray<FVector2D> T;
				TArray<int32> I;
				TArray<FProcMeshTangent> Tangent;
				FUnitBox()
				{
					UKismetProceduralMeshLibrary::GenerateBoxMesh(FVector(.5), P, I, N, T, Tangent);
				}
			};
			static const FUnitBox Unit;
			const int32 Base = Points.Num();
			const auto Tint = FLinearColor::FromSRGBColor(Color);
			for (auto V : Unit.P)
			{
				Points.Add(Center + V * Size);
				Colors.Add(Tint);
			}
			for (int32 I : Unit.I)
				Indices.Add(Base + I);
			UV.Append(Unit.T);
			Normals.Append(Unit.N);
			Tangents.Append(Unit.Tangent);
		}

		void Submit(UProceduralMeshComponent* Mesh, int32 Index, UMaterialInterface* Material) const
		{
			if (Points.IsEmpty()) return;
			Mesh->CreateMeshSection_LinearColor(Index, Points, Indices, Normals, UV, Colors, Tangents, false);
			Mesh->SetMaterial(Index, Material);
		}
	};

	void MakeLeaf(UProceduralMeshComponent* Mesh, UMaterialInterface* Surface)
	{
		FHouseMesh Leaf;
		Leaf.Box(FVector::ZeroVector, {110, 5, 214}, Post);
		for (int32 I = 0; I < 6; ++I)
		{
			Leaf.Box({-45 + I * 18., 0, 0}, {17.4, 6, 210}, Boards[I % 4]);
		}
		for (const double Z : {-94., -18., 94.})
			Leaf.Box({0, 0, Z}, {110, 9, 10}, Trim);
		for (double X : {-49., 49.})
			Leaf.Box({X, 0, 0}, {10, 8, 214}, Trim);
		Leaf.Box({41, 0, -9}, {6, 17, 7}, Brass);
		Leaf.Submit(Mesh, 0, Surface);
	}
}

ARetreatHouse::ARetreatHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	Geometry = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Structure"));
	SetRootComponent(Geometry);
	Geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Geometry->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Tint(
	    TEXT("/Game/Prototype/M_Voxel_VertexColor.M_Voxel_VertexColor"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pane(
	    TEXT("/Game/Environment/Buildings/MossCottage/MI_MossCottage_Glass.MI_MossCottage_Glass"));
	Surface = Tint.Object;
	Glass = Pane.Object;
}

UBoxComponent* ARetreatHouse::Collider(FVector Center, FVector Size)
{
	auto* Box = NewObject<UBoxComponent>(this);
	Box->SetupAttachment(Geometry);
	Box->SetRelativeLocation(Center);
	Box->SetBoxExtent(Size * .5, false);
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	Box->RegisterComponent();
	return Box;
}

void ARetreatHouse::Build(const FRetreatPlan& Plan)
{
	using namespace RetreatArt;
	using namespace RetreatLayout;
	SetActorTransform(Plan.Transform());
	FHouseMesh Shell, Panes;
	TSet<FIntPoint> Corners;

	for (const auto& Tile : Plan.Floors)
	{
		const FIntPoint P = Tile.Key;
		const double X = P.X * Size, Y = P.Y * Size;
		const bool bOutside = Tile.Value == ERetreatFloor::Porch;
		const FVector Middle(X + 100, Y + 100, Deck - 8);
		Shell.Box(Middle, {200, 200, 12}, Post);
		// One continuous floor collider for each row, including the transition onto the porch.
		if (!Plan.Floors.Contains(P - FIntPoint(0, 1)))
		{
			int32 Length = 1;
			while (Plan.Floors.Contains(P + FIntPoint(0, Length)))
				++Length;
			Collider({X + 100, Y + 100 * Length, Deck * .5}, {200, 200. * Length, Deck});
		}
		for (int32 I = 0; I < 10; ++I)
		{
			const int32 N = (FMath::Abs(P.X * 3 + P.Y) + I * 3) % 4;
			const FVector Local =
			    bOutside ? FVector(X + 10 + I * 20, Y + 100, Deck - 2) : FVector(X + 100, Y + 10 + I * 20, Deck - 2);
			Shell.Box(Local, bOutside ? FVector(19.5, 199.6, 4) : FVector(199.6, 19.5, 4), Boards[N]);
		}
		for (int32 I = 0; I < 4; ++I)
		{
			Corners.Add(P + FIntPoint(I / 2, I % 2));
			if (!Plan.Floors.Contains(P + Direction(I)))
			{
				const FWall E = Edge(P, I);
				Shell.Box(E.Point(E.Start + 100, -17, -5), I % 2 ? FVector(200, 10, 20) : FVector(10, 200, 20), Trim);
			}
		}
	}
	for (auto C : Corners)
	{
		const FVector P(C.X * Size, C.Y * Size, 0);
		Shell.Box(P + FVector(0, 0, -4), {34, 34, 38}, Stone);
		Shell.Box(P + FVector(0, 0, 23), {24, 24, 16}, Post);
	}

	TSet<FIntPoint> Posts;
	for (const FWall& Wall : Walls(Plan))
	{
		auto Extent = [&](double Width, double Thickness, double H)
		{ return Wall.Side % 2 ? FVector(Width, Thickness, H) : FVector(Thickness, Width, H); };
		auto Beam = [&](double A, double B, double Bottom, double Top, double Depth, FColor Color)
		{ Shell.Box(Wall.Point((A + B) * .5, (Bottom + Top) * .5), Extent(B - A, Depth, Top - Bottom), Color); };
		for (const auto& Piece : Panels(Plan, Wall))
		{
			const int32 A = Piece.From, B = Piece.To, H = Piece.Top - Piece.Bottom;
			const FVector Center = Wall.Point((A + B) * .5, (Piece.Bottom + Piece.Top) * .5);
			Shell.Box(Center, Extent(B - A, 14, H), Piece.bTimber ? Wood : Plaster);
			Collider(Center, Extent(B - A, 14, H));
			for (int32 Z = 21; Z < Height; Z += 21)
			{
				if (Z > Piece.Bottom && Z < Piece.Top)
					Beam(A, B, Z - 0.6, Z + .6, 14.6, Piece.bTimber ? Post : FColor(207, 175, 136));
			}
			if (Piece.Bottom == 0) Beam(A, B, 0, 13, 17, Trim);
		}
		Beam(Wall.Start, Wall.End, Height - 17, Height, 19, Post);
		Beam(Wall.Start, Wall.End, Height - 4, Height + .5, 21, Honey);
		for (int32 At : {Wall.Start, Wall.End})
		{
			const FVector Local = Wall.Point(At);
			const FIntPoint Corner(FMath::RoundToInt(Local.X), FMath::RoundToInt(Local.Y));
			if (!Posts.Contains(Corner))
			{
				Posts.Add(Corner);
				Shell.Box(Local + FVector(0, 0, Height * .5), {20, 20, Height}, Post);
			}
		}
		for (const auto& O : Plan.Openings)
		{
			if (!Wall.Owns(O)) continue;
			const int32 A = O.Along - O.HalfWidth(), B = O.Along + O.HalfWidth();
			const int32 Z = O.Bottom(), Top = O.Top();
			Beam(A - 5, A + 4, Z, Top, 22, Trim);
			Beam(B - 4, B + 5, Z, Top, 22, Trim);
			Beam(A - 8, B + 8, Top - 4, Top + 7, 24, Post);
			Beam(A - 9, B + 9, Top + 5, Top + 9, 26, Honey);
			if (!O.bDoor)
			{
				Beam(A - 8, B + 8, Z - 6, Z + 4, 29, Honey);
				Beam(A, B, 142, 147, 10, Post);
				for (int32 J : {-30, 30})
					Beam(O.Along + J - 2, O.Along + J + 2, Z, Top, 10, Post);
				const FVector PaneCenter = Wall.Point(O.Along, (Top + Z) * .5);
				Panes.Box(PaneCenter, Extent(B - A, 1, Top - Z), FColor(133, 198, 209));
				Collider(PaneCenter, Extent(B - A, 4, Top - Z));
				continue;
			}

			// Rotate a centered collision box about the jamb by updating its center and rotation together.
			const FVector Center = Wall.Point(O.Along, 109);
			const float Yaw = Wall.Side % 2 ? 0.f : 90.f;
			auto* Leaf = Collider(Center, {110, 6, 214});
			Leaf->SetRelativeRotation(FRotator(0, Yaw, 0));
			auto* Mesh = NewObject<UProceduralMeshComponent>(this);
			Mesh->SetupAttachment(Leaf);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			Mesh->RegisterComponent();
			MakeLeaf(Mesh, Surface);
			Doors.Add({Leaf, Center, Yaw});
		}
	}
	Shell.Submit(Geometry, 0, Surface);
	Panes.Submit(Geometry, 1, Glass);
	SetActorTickEnabled(!Doors.IsEmpty());
}

void ARetreatHouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	const FVector P = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	for (auto& Door : Doors)
	{
		auto* Box = Door.Leaf.Get();
		if (!Box) continue;
		const double Distance = FVector::Dist2D(P, Door.Center);
		const bool bOpen = Distance < (Door.Angle > 0 ? 205. : 170.) && FMath::Abs(P.Z - Door.Center.Z) < 180;
		const float Angle = FMath::FInterpConstantTo(Door.Angle, bOpen ? 90.f : 0.f, DeltaSeconds, 290.f);
		if (Door.Angle == Angle) continue;
		Door.Angle = Angle;
		const FRotator Turn(0, Door.ClosedYaw + Angle, 0);
		const FVector Hinge = Door.Center - FRotator(0, Door.ClosedYaw, 0).Vector() * 55;
		Box->SetCollisionEnabled(Angle > 0 ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		Box->SetRelativeLocationAndRotation(Hinge + Turn.Vector() * 55, Turn);
	}
}
