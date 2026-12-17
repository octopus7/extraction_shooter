#include "MireRunoff.h"

#include "MireFluid.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"

void FMirePillar::Sample(UStaticMeshComponent& Art, FVector Pivot)
{
	const FTransform& Frame = Art.GetComponentTransform();
	Center = (Frame.GetLocation()-Pivot)*FVector(1,1,0);
	Front = -Center.GetSafeNormal2D();
	Across = FVector::UpVector ^ Front;
	Lip = (Art.Bounds.GetBox().Max.Z-Pivot.Z)*.92f;
	UBodySetup* Body = Art.GetStaticMesh()->GetBodySetup();
	if (Body) Body->CreatePhysicsMeshes();

	// One radial height field per rock. Sample in mesh space once, never
	// in the frame loop. Thin roots can protrude beyond the main surface.
	for (int32 I=0; I<=Rows; ++I)
	{
		const FVector Core = Center+Pivot+FVector(0,0,5+(Lip-5)*I/Rows);
		for (int32 J=0; J<=Sectors; ++J)
		{
			const FVector Normal = Front.RotateAngleAxis(240.*J/Sectors-120.,FVector::UpVector);
			const FVector Start = Frame.InverseTransformPosition(Core+Normal*175);
			const FVector Ray = Frame.InverseTransformPosition(Core)-Start;
			float Radius = I ? Profile[I-1][J] : 94.f;
			if (Body)
			{
				for (const auto& Triangles : Body->TriMeshGeometries)
				{
					Chaos::FReal Distance;
					Chaos::FVec3 Hit, N;
					int32 Face;
					if (Triangles && Triangles->Raycast(Start,Ray.GetSafeNormal(),Ray.Length(),0,Distance,Hit,N,Face))
					{
						Radius = FVector::Dist2D(Frame.TransformPosition(Hit),Core);
						break;
					}
				}
			}
			Profile[I][J] = Radius;
		}
	}
}

FVector FMirePillar::Point(float Angle, float Height) const
{
	const float Row = Rows*FMath::Clamp((Height-5)/(Lip-5),0.f,1.f);
	const float Column = Sectors*FMath::Clamp((Angle+120)/240.f,0.f,1.f);
	const int32 I = FMath::Min(FMath::FloorToInt(Row),Rows-1);
	const int32 J = FMath::Min(FMath::FloorToInt(Column),Sectors-1);
	auto Radius = [&](int32 K) { return FMath::Lerp(Profile[K][J],Profile[K][J+1],Column-J); };
	const FVector Normal = Front.RotateAngleAxis(Angle,FVector::UpVector);
	return Center + Normal*(4+FMath::Lerp(Radius(I),Radius(I+1),Row-I)) + FVector(0,0,Height);
}

void FMireRunoff::Strike(FVector Point, float Time)
{
	if (Fans.IsEmpty() || Time >= Fans.Last().Birth+.105f)
		Fans.Add({Point,Time});
}

void FMireRunoff::Draw(FMireFluid& Fluid, const FMirePillar& Rock, float First, float Last, float Time) const
{
	using ESurface = FMireFluid::ESurface;
	using FNode = FMireFluid::FNode;
	const FVector Z = FVector::UpVector;
	const float Age = Time-First;
	const float Release = FMath::Max(Time-Last,0.f);
	if (Release >= Lifetime || Fans.IsEmpty()) return;
	const float Head = FMath::Clamp(float(Fans[0].Start.Z),32.f,Rock.Lip);
	const float Fade = 1-FMath::SmoothStep(.74f,Lifetime,Release);

	// A falling sheet tears into a handful of irregular rivulets. Both edges
	// curl around the stone and run a little farther than the middle threads.
	for (int32 I=-2; I<=2; ++I)
	{
		const float Offset = .031f*FMath::Abs(I)+.013f*(I+2);
		const float Travel = .48f+.074f*FMath::Abs(I)+.05f*FMath::Cos(5*I+1.f);
		const float T = FMath::Clamp((Age-Offset)/Travel,0.f,1.f);
		const float Start = FMath::Clamp((Release-Offset-.31f)/Travel,0.f,1.f);
		if (T <= Start) continue;
		const float Top = Start*(.28f+.72f*Start);
		const float Bottom = T*(.28f+.72f*T);
		const float Amount = Fade*FMath::SmoothStep(0.f,.18f,T)*(1-FMath::SmoothStep(.72f,1.f,Start));
		const float Phase = FMath::Frac(Age*1.44f+.17f*I);
		auto Trace = [&](float A, float U)
		{
			const float Along = FMath::Lerp(Top,Bottom,U);
			const float Height = FMath::Lerp(Head,6.f,Along);
			const float Beat = .68f+.23f*FMath::Sin(14*Along-9*Age+I)+.16f*FMath::Cos(19*Along+3*I);
			const float Width = (I%2 == 0 ? 19.f : 9.f)*Beat*Amount*
				FMath::SmoothStep(-.04f,.16f,U)*(1-FMath::SmoothStep(.82f,1.f,U));
			const float Arc = I*(9+35*FMath::SmoothStep(-.1f,.50f,Along))+5*FMath::Sin(8*Along+I);
			const FVector P = Rock.Point(Arc+Width*FMath::Sin(A),Height);
			return P+(P-Rock.Center).GetSafeNormal2D()*(Width*.58f*FMath::Cos(A));
		};
		Fluid.Sheet(23,10,ESurface::Stream,Phase,Amount,Trace);
		const FVector Bead = Trace(0.f,1.f);
		const float Size = (I%2 ? 7.5f : 13.f)*Amount;
		Fluid.Drop(Bead,Z*Size*1.52f,Size,Amount);
		if (T >= 1.f)
		{
			const float U = FMath::Clamp((Age-Offset-Travel)*3.1f,0.f,1.f);
			Fluid.Sheet(5,22,ESurface::Film,Phase,.74f*Fade,[&](float A,float V)
			{
				const float R = (15+41*U)*V*(1+.19f*FMath::Sin(5*A+I));
				return Bead+FVector(R*FMath::Cos(A),R*FMath::Sin(A),6*FMath::Sin(V*6-Phase*UE_TWO_PI)+4);
			});
		}
	}

	// The ricochet is a short expanding fan on either side, not a second
	// damaging jet. Broken tips follow their own falling arcs to the water.
	for (int32 I=0; I<Fans.Num(); ++I)
	{
		const FFan& Fan = Fans[I];
		for (int32 Side : {-1,1})
		{
			const float Rand = .5f+.5f*FMath::Sin(17.f*I+Side*2.2f);
			const float Life = .46f+Rand*.16f;
			const float T = (Time-Fan.Birth)/Life;
			if (T <= 0.f || T >= 1.f) continue;
			const FVector Launch = Fan.Start+Rock.Front*16;
			const FVector Lateral = Rock.Across*Side;
			const float Reach = 212+Rand*98;
			const float Lift = 77+Rand*59;
			const float Alpha = FMath::SmoothStep(0.f,.08f,T)*(1-FMath::SmoothStep(.63f,1.f,T));
			auto Arc = [&](float U, float Spread)
			{
				const float H = (Launch.Z-6)*(1-U) + 4*Lift*U*(1-U);
				return Launch+Lateral*(Reach*U) + Rock.Front*(U*(39+Spread)-57*U*U) + Z*(H+6-Launch.Z);
			};
			const float Tail = FMath::Max(0.f,T-.59f*(1-T));
			FNode Lip[13];
			for (int32 J=0; J<13; ++J)
			{
				const float V = J/12.f;
				const float U = FMath::Lerp(Tail,T,V);
				const float Size = (3+14*FMath::Square(1-U)+4*FMath::Sin(UE_PI*V))*Alpha;
				Lip[J] = {Arc(U,0), (J==0 || J==12) ? .01f : Size,Alpha};
			}
			Fluid.Tube(Lip,10,T,.28f);
			for (int32 J=0; J<3; ++J)
			{
				const float U = T*(.87f+.14f*J);
				const float Spread = 69*FMath::Sin(3.84f*J+I);
				const float Size = 4.f+((J*11+I*5)%7);
				const FVector Axis = (Arc(U+.01f,Spread)-Arc(U-.01f,Spread)).GetSafeNormal();
				Fluid.Drop(Arc(U,Spread)+Z*(Spread*.51f*U),Axis*(Size*1.91f),Size,Alpha*FMath::SmoothStep(.13f,.39f,T));
			}
		}
	}
}
