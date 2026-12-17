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

		void Box(FVector Center, FVector Size, FColor Color, const FQuat& Rotation = FQuat::Identity)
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
			for (int32 I = 0; I < Unit.P.Num(); ++I)
			{
				Points.Add(Center + Rotation.RotateVector(Unit.P[I] * Size));
				Normals.Add(Rotation.RotateVector(Unit.N[I]));
				Tangents.Emplace(Rotation.RotateVector(Unit.Tangent[I].TangentX), Unit.Tangent[I].bFlipTangentY);
				Colors.Add(Tint);
			}
			for (int32 I : Unit.I)
				Indices.Add(Base + I);
			UV.Append(Unit.T);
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
			Doors.Add({Leaf, Mesh, Center, Yaw, 0.f, {}});
		}
	}
	Shell.Submit(Geometry, 0, Surface);
	Panes.Submit(Geometry, 1, Glass);
	if (!Plan.Stairs.IsEmpty() || !Plan.UpperFloors.IsEmpty()) BuildUpper(Plan);
	SetActorTickEnabled(!Doors.IsEmpty() || !Interior.IsEmpty());
}

void ARetreatHouse::BuildUpper(const FRetreatPlan& Plan)
{
	using namespace RetreatArt;
	using namespace RetreatLayout;
	FHouseMesh Upper, Steps;
	for (const auto& Tile : Plan.Floors)
		if (Tile.Value == ERetreatFloor::Interior) Interior.Add(Tile.Key);

	const auto Solid = [&](FVector At, FVector Dimensions, FQuat Turn = FQuat::Identity)
	{
		auto* Component = Collider(At, Dimensions);
		Component->SetRelativeRotation(Turn);
		Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	};

	// The plank edges, joists and solid floor all stop at exactly the same cut.
	for (const FIntRect& R : UpperPanels(Plan))
	{
		const FVector Center((R.Min.X + R.Max.X) * .5, (R.Min.Y + R.Max.Y) * .5, UpperDeck);
		const double W = R.Width(), D = R.Height();
		Solid(Center - FVector(0, 0, Slab * .5), {W, D, Slab});
		Upper.Box(Center - FVector(0, 0, 12), {W, D, 16}, Trim);
		for (int32 Y = R.Min.Y; Y < R.Max.Y;)
		{
			const int32 Row = FMath::FloorToInt32(Y / 20.);
			const int32 End = FMath::Min(R.Max.Y, (Row + 1) * 20);
			Upper.Box({Center.X, (Y + End) * .5, UpperDeck - 2.}, {W - .25, End - Y - .45, 4},
			          Boards[FMath::Abs(Row) % 4]);
			Y = End;
		}
	}

	for (const auto& Stair : Plan.Stairs)
	{
		const FQuat Yaw = FRotator(0, Stair.Facing * 90., 0).Quaternion();
		auto P = [&](double X, double Y, double Z) { return Stair.Point(X, Y, Z); };
		constexpr double Half = Rise * .5;
		constexpr double Tread = Flight / 7.;
		constexpr double Riser = Half / 8.;
		constexpr double Middle = Flight + Lane * .5;
		const FVector Platform = P(Middle, 0, Half - 9);
		// Subtract the finish from each support. Coincident top faces flicker as the camera moves.
		constexpr double Finish = 4.;
		Steps.Box(P(Middle, 0, Half - (18 + Finish) * .5), {Lane, 2 * Lane, 18 - Finish}, Post, Yaw);
		Solid(Platform, {Lane, 2 * Lane, 18}, Yaw);
		for (int32 I = 0; I < 6; ++I)
			Steps.Box(P(Flight + 10 + I * 20, 0, Half - Finish * .5), {19.6, 2 * Lane, Finish}, Boards[I % 4], Yaw);
		for (int32 Side : {-1, 1})
		{
			Steps.Box(P(StairLength - 9, Side * 110, (Half - 18) * .5), {14, 14, Half - 18}, Post, Yaw);
			Steps.Box(P(Flight + 9, Side * 110, (Half - 18) * .5), {14, 14, Half - 18}, Post, Yaw);
		}
		// Keep the two flights separated below the turn. The middle landing spans both lanes.
		Solid(P(Flight * .5, 0, Half), {Flight, 8, Rise}, Yaw);
		Steps.Box(P(Flight * .5, 0, Half - 3), {Flight, 8, Rise - 6}, Trim, Yaw);
		Steps.Box(P(Flight * .5, 0, Rise - 3), {Flight, 11, 6}, Honey, Yaw);
		for (int32 Run = 0; Run < 2; ++Run)
		{
			const double Sign = Run ? -1. : 1.;
			const double Y = -Sign * Lane * .5;
			const double Base = Run * Half;
			const double Length = FMath::Sqrt(Flight * Flight + Half * Half);
			const FQuat Tilt =
			    Yaw * FRotator(Sign * FMath::RadiansToDegrees(FMath::Atan2(Half, double(Flight))), 0, 0).Quaternion();
			const FVector Mid = P(Flight * .5, Y, Base + Half * .5);
			// The upper face of each ramp passes through the two finished floor heights.
			Solid(Mid + Tilt.RotateVector(FVector(0, 0, -8)), {Length, Lane - 4., 16}, Tilt);
			for (int32 I = 0; I < 7; ++I)
			{
				const double X = Run ? Flight - (I + .5) * Tread : (I + .5) * Tread;
				const double Z = Base + (I + 1) * Riser;
				Steps.Box(P(X, Y, Z - (Riser + Finish) * .5), {Tread, 110, Riser - Finish}, Trim, Yaw);
				// The nosing replaces the first 2 cm of the plank and overhangs the riser by 1 cm.
				Steps.Box(P(X + Sign, Y, Z - Finish * .5), {Tread - 2, 114, Finish}, Boards[(I + Run) % 4], Yaw);
				Steps.Box(P(X - Sign * (Tread - 1) * .5, Y, Z - Finish * .5), {3, 114, Finish}, Honey, Yaw);
			}
			for (int32 Edge : {-1, 1})
				Steps.Box(P(Flight * .5, Y + Edge * 54, Base + Half * .5 - 9), {Length, 8, 16}, Post, Tilt);
			const double Outside = Y * 1.9;
			for (int32 I = 0; I <= 3; ++I)
			{
				const double X = Flight * I / 3.;
				const double Z = Base + (Run ? Half : 0.) + Sign * Half * I / 3.;
				const double PostHeight = I == 3 ? 88. : 80.;
				Steps.Box(P(X, Outside, Z + PostHeight * .5), {7, 7, PostHeight}, Trim, Yaw);
			}
			Steps.Box(P(Flight * .5, Outside, Base + Half * .5 + 80), {Length + 6, 8, 7}, Honey, Tilt);
			Solid(P(Flight * .5, Outside, Base + Half * .5 + 36), {Length, 6, 86}, Tilt);
		}
		// Guard the middle landing and the stairwell, keeping both entrances clear.
		auto Guard = [&](FHouseMesh& Mesh, double X, double Y, double Length, bool bCross, double Z)
		{
			const FQuat Turn = bCross ? Yaw * FRotator(0, 90, 0).Quaternion() : Yaw;
			const FVector A = P(X, Y, Z);
			Solid(A + FVector(0, 0, 44), {Length, 6, 88}, Turn);
			// Side rails meet the inside faces of the end rails. The turns share one post.
			const double Inset = bCross ? 4.5 : 0.;
			Mesh.Box(A + FVector(0, 0, 88), {Length - 2 * Inset, 9, 7}, Honey, Turn);
			Mesh.Box(A + FVector(0, 0, 22), {Length - 2 * Inset, 5, 5}, Trim, Turn);
			const int32 Count = FMath::CeilToInt32(Length / 60.);
			for (int32 I = 1; I < Count; ++I)
				Mesh.Box(A + Turn.RotateVector(FVector(Length * (I / double(Count) - .5), 0, 44)), {7, 7, 88}, Post,
				         Turn);
		};
		constexpr double Back = StairLength - 5.;
		for (int32 Side : {-1, 1})
		{
			Guard(Steps, (Flight + Back) * .5, Side * 115, Back - Flight, false, Half);
			Guard(Upper, StairLength * .5, Side * 121, StairLength, false, Rise);
			Upper.Box(P((StairLength - 5) * .5, Side * 121, Rise - 7), {StairLength - 5, 9, 18}, Post, Yaw);
			Steps.Box(P(Back, Side * 115, (Rise + Half) * .5), {9, 9, Half}, Post, Yaw);
			for (const double X : {0., double(StairLength)})
				Upper.Box(P(X, Side * 121, Rise + 44), {7, 7, 88}, Post, Yaw);
		}
		Guard(Steps, Back, 0, 230, true, Half);
		Guard(Upper, StairLength, 0, 242, true, Rise);
		Guard(Upper, 0, -60.5, 121, true, Rise);
		Upper.Box(P(0, 0, Rise + 44), {7, 7, 88}, Post, Yaw);
		Upper.Box(P(StairLength, 0, Rise - 7), {10, 2 * Lane, 18}, Post, Yaw);
	}
	Steps.Submit(Geometry, 2, Surface);
	Upper.Submit(Geometry, 3, Surface);
}

void ARetreatHouse::ShowUpper(bool bVisible)
{
	if (Interior.IsEmpty() || bUpperVisible == bVisible) return;
	bUpperVisible = bVisible;
	Geometry->SetMeshSectionVisible(3, bVisible);
}

void ARetreatHouse::SetBuildView(bool bEditing, bool bUpper)
{
	bEditingView = bEditing;
	ShowUpper(!bEditing || bUpper);
	// Only dim the opaque ground floor and its doors. Preserve exact vertex colors across view toggles.
	const auto Tint = [bDim = bEditing && bUpper](UProceduralMeshComponent* Mesh, TArray<FColor>& Saved)
	{
		if (!Mesh || bDim == !Saved.IsEmpty()) return;
		auto* Section = Mesh->GetProcMeshSection(0);
		if (!Section) return;
		auto& Vertices = Section->ProcVertexBuffer;
		if (bDim)
		{
			Saved.Reserve(Vertices.Num());
			for (auto& Vertex : Vertices)
			{
				const FColor C = Vertex.Color;
				Saved.Add(C);
				Vertex.Color = FColor(C.R * .54f, C.G * .65f, C.B * .71f, C.A);
			}
		}
		else
		{
			for (int32 I = 0; I < Vertices.Num(); ++I)
				Vertices[I].Color = Saved[I];
			Saved.Reset();
		}
		Mesh->MarkRenderStateDirty();
	};
	Tint(Geometry, OriginalColors);
	for (auto& Door : Doors)
		Tint(Door.Mesh.Get(), Door.OriginalColors);
}

void ARetreatHouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	const FVector P = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	if (!bEditingView && !Interior.IsEmpty())
	{
		const FIntPoint Cell(FMath::FloorToInt32(P.X / RetreatLayout::Size),
		                     FMath::FloorToInt32(P.Y / RetreatLayout::Size));
		const double Feet = P.Z - Pawn->GetSimpleCollisionHalfHeight();
		ShowUpper(!Interior.Contains(Cell) || Feet >= RetreatLayout::UpperDeck - (bUpperVisible ? 60 : 40));
	}
	for (auto& Door : Doors)
	{
		auto* Box = Door.Leaf.Get();
		if (!Box) continue;
		const double Distance = FVector::Dist2D(P, Door.Center);
		const bool bOpen =
		    !bEditingView && Distance < (Door.Angle > 0 ? 205. : 170.) && FMath::Abs(P.Z - Door.Center.Z) < 180;
		const float Angle = FMath::FInterpConstantTo(Door.Angle, bOpen ? 90.f : 0.f, DeltaSeconds, 290.f);
		if (Door.Angle == Angle) continue;
		Door.Angle = Angle;
		const FRotator Turn(0, Door.ClosedYaw + Angle, 0);
		const FVector Hinge = Door.Center - FRotator(0, Door.ClosedYaw, 0).Vector() * 55;
		Box->SetCollisionEnabled(Angle > 0 ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		Box->SetRelativeLocationAndRotation(Hinge + Turn.Vector() * 55, Turn);
	}
}
