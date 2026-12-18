#include "MireCover.h"

#include "Chaos/TriangleMeshImplicitObject.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"

namespace MireCracks
{
	// XY is distance along the dome in centimetres. Z is the chipped half-width.
	// All stages use the same fault. A later hit opens the old seam and takes
	// its ends over the shoulder instead of replacing it with a different scar.
	const FVector Fault[] = {
		{-153,-27,0}, {-125,-6,2.7}, {-102,-11,3.3}, {-81,7,3.9}, {-56,-8,4.2},
		{-39,-29,5.1}, {-14,-15,4.3}, {2,-19,6.9}, {17,-3,6.2}, {46,1,5.3},
		{55,19,6.2}, {79,12,4.8}, {91,15,5.4}, {105,34,4.8}, {120,28,5.1},
		{148,42,3.9}, {161,36,2.8}, {188,47,0}
	};
	const FVector Split[] = {
		Fault[8], {20,-26,4.3}, {37,-38,3.5}, {34,-55,3.9}, {58,-72,2.6},
		{62,-89,3.4}, {81,-108,2.1}, {85,-137,0}
	};
	const FVector Fork[] = {
		Fault[6], {-26,17,4.7}, {-11,35,3.6}, {-14,62,4.1}, {-4,69,2.7},
		{-8,82,2.2}, {9,96,1.6}, {15,129,0}
	};
	const FVector Chip[] = {Fault[12], {98,-12,3.1}, {123,-25,2.6}, {142,-57,0}};
	const FVector Spur[] = {Fork[3], {-33,66,2.1}, {-41,84,1.6}, {-61,91,0}};

	struct FVeins
	{
		const UBodySetup& Body;
		FVector Center;
		FQuat Frame;
		double Seed;
		TArray<FVector> Points, Normals;
		TArray<FColor> Colors;
		TArray<int32> Indices;

		// Sample the ornamental mesh in its own space. The gameplay blocker
		// is cylindrical and does not match the displaced, lopsided crown.
		bool Project(const FVector2D& P, double Lift)
		{
			const double R = P.Size();
			const double Angle = R / 97.;
			const FVector Ray = Frame.RotateVector(FVector(P * (FMath::Sin(Angle)/FMath::Max(R,.001)), FMath::Cos(Angle)));
			for (const auto& Triangles : Body.TriMeshGeometries)
			{
				if (!Triangles) continue;
				// The first outward hit is stone, before any attached leaves
				// or vines. For one-sided cooks take the innermost front face.
				const bool bInward = Triangles->GetCullsBackFaceRaycast();
				const FVector Dir = bInward ? -Ray : Ray;
				double Range = 320.;
				int32 Face;
				Chaos::FReal Travel;
				Chaos::FVec3 Hit, Normal;
				if (!Triangles->Raycast(bInward ? Center + Ray*Range : Center,Dir,Range,0,Travel,Hit,Normal,Face))
					continue;
				if (bInward)
				{
					for (int32 Pass=0; Pass<5; ++Pass)
					{
						Range -= Travel+.1;
						Chaos::FVec3 Deeper, N;
						if (Range<=0 || !Triangles->Raycast(Center + Ray*Range,Dir,Range,0,Travel,Deeper,N,Face)) break;
						Hit = Deeper;
						Normal = N;
					}
				}
				Points.Add(Hit + Ray*Lift);
				Normals.Add((Ray | Normal) < 0 ? -Normal : Normal);
				return true;
			}
			return false;
		}

		FVector2D Warp(const FVector& Key) const
		{
			return FVector2D(Key.X + 5.*FMath::Sin(Seed + .079*Key.Y),
				Key.Y + 8.*FMath::Sin(Seed*3. + .069*Key.X));
		}

		void Trace(TConstArrayView<FVector> Line, double Width, bool bBranch)
		{
			// A dark recess and an uneven rim of newly exposed stone. Close
			// the ends and leave the roots of smaller fractures open.
			constexpr double Across[] = {-1.,-.52,.37,1.};
			constexpr int32 Columns = UE_ARRAY_COUNT(Across);
			bool bPrevious = false;
			for (int32 I=1; I<Line.Num(); ++I)
			{
				const FVector2D A = Warp(Line[I-1]), B = Warp(Line[I]);
				const int32 Steps = FMath::Max(1,FMath::CeilToInt((B-A).Size()/3.5));
				const FVector2D Dir = (B-A).GetSafeNormal();
				const FVector2D Enter = I>1 ? (Dir+(A-Warp(Line[I-2])).GetSafeNormal()).GetSafeNormal() : Dir;
				const FVector2D Exit = I+1<Line.Num() ? (Dir+(Warp(Line[I+1])-B).GetSafeNormal()).GetSafeNormal() : Dir;
				for (int32 K=I==1 ? 0 : 1; K<=Steps; ++K)
				{
					const double T = double(K)/Steps;
					const FVector2D P = FMath::Lerp(A,B,T);
					const double Jag = FMath::Sin(P.X*.59 + P.Y*.33 + Seed);
					const double From = !bBranch && I==1 ? .1 : Line[I-1].Z;
					const double To = I==Line.Num()-1 ? .1 : Line[I].Z;
					const double W = Width * FMath::Lerp(From,To,T) * (1.+.14*Jag);
					const FVector2D D = FMath::Lerp(Enter,Exit,T).GetSafeNormal();
					const FVector2D Side(-D.Y,D.X);
					const int32 Row = Points.Num();
					for (double Edge : Across)
					{
						if (!Project(P + Side*(W*Edge + .72*Jag), bBranch ? 1.23 : .95)) break;
					}
					if (Points.Num() != Row+Columns)
					{
						Points.SetNum(Row,EAllowShrinking::No);
						Normals.SetNum(Row,EAllowShrinking::No);
						bPrevious = false;
						continue;
					}
					const uint8 Flake = uint8(142. + 34.*Jag);
					Colors.Append({FColor(Flake,Flake-5,Flake-25), FColor(13,18,24),
						FColor(8,12,18), FColor(55,66,69)});
					if (bPrevious)
						for (int32 J=Row; J<Row+Columns-1; ++J)
							Indices.Append({J-Columns,J-Columns+1,J, J,J-Columns+1,J+1});
					bPrevious = true;
				}
			}
		}
	};
}

void FMireCover::FRock::BuildCracks()
{
	using namespace MireCracks;
	auto* Art = Stone.Get();
	UStaticMesh* Asset = Art ? Art->GetStaticMesh() : nullptr;
	auto* Body = Asset ? Asset->GetBodySetup() : nullptr;
	if (!Body) return;
	Body->CreatePhysicsMeshes();
	if (Body->TriMeshGeometries.IsEmpty()) return;

	auto* Mesh = NewObject<UProceduralMeshComponent>(Art->GetOwner(),TEXT("MireCracks"),RF_Transient);
	Mesh->SetupAttachment(Art);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetVisibility(false);
	const FVector Origin = Rest.GetLocation();
	const double Seed = Origin.X*.037 + Origin.Y*.013;
	const FVector TowardCamera = Rest.InverseTransformVectorNoScale(-FVector::ForwardVector);
	const FQuat Frame(FVector::UpVector,FMath::Atan2(TowardCamera.Y,TowardCamera.X) + .83*FMath::Sin(Seed));

	// Build once. A hit or a reset only changes which section is visible.
	for (int32 I=0; I<3; ++I)
	{
		FVeins Shape{*Body, Asset->GetBounds().Origin, Frame, Seed};
		const double Width = .53 + .265*I;
		Shape.Trace(MakeArrayView(Fault).Slice(4-2*I,8+5*I),Width,false);
		Shape.Trace(MakeArrayView(Split).Left(4+2*I),Width,true);
		if (I>=1) Shape.Trace(MakeArrayView(Fork).Left(2+3*I),Width,true);
		if (I==2)
		{
			Shape.Trace(Chip,Width,true);
			Shape.Trace(Spur,Width,true);
		}
		Mesh->CreateMeshSection(I,Shape.Points,Shape.Indices,Shape.Normals,{},Shape.Colors,{},false);
		Mesh->SetMeshSectionVisible(I,false);
		Mesh->SetMaterial(I,Asset->GetMaterial(0));
	}
	Mesh->RegisterComponent();
	Cracks = Mesh;
}

void FMireCover::FRock::ShowWear() const
{
	auto* Mesh = Cracks.Get();
	if (!Mesh) return;
	const int32 Stage = Health<=0.f || Health>MaxHealth*.8f ? INDEX_NONE :
		Health>MaxHealth*.5f ? 0 : Health>MaxHealth*.3f ? 1 : 2;
	if (Stage==INDEX_NONE || !Mesh->IsMeshSectionVisible(Stage))
	{
		for (int32 I=0; I<3; ++I)
			if (Mesh->IsMeshSectionVisible(I) != (Stage == I)) Mesh->SetMeshSectionVisible(I,Stage == I);
		Mesh->SetVisibility(Stage!=INDEX_NONE);
	}
}
