#include "MireSpill.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace MireSpill
{
	constexpr float SpreadTime = 4.2f;
	constexpr float Period = 7.2f;

	// The long lobes stay attached to the same places. Only the shorter
	// scallops travel, so a resting slick doesn't rotate like a wheel.
	float Edge(float Angle, float Clock)
	{
		return 1.f + .054f*FMath::Cos(3*Angle-.45f) + .063f*FMath::Sin(5*Angle+1.25f)
			+ .041f*FMath::Cos(8*Angle+.58f*FMath::Sin(Clock))
			+ .028f*FMath::Sin(13*Angle-Clock+.71f*FMath::Cos(5*Angle+Clock))
			+ .014f*FMath::Cos(21*Angle+2*Clock);
	}
}

void FMireSpill::Initialize(UProceduralMeshComponent* InMesh)
{
	Surface = InMesh;
	Reset();
	if (!InMesh) return;
	InMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InMesh->SetGenerateOverlapEvents(false);
	InMesh->SetCanEverAffectNavigation(false);
	InMesh->SetCastShadow(false);
	InMesh->SetHiddenInSceneCapture(true);
	InMesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_MireSpill.M_MireSpill")));
}

void FMireSpill::Reset()
{
	Age = -1.f;
	Cycle = 0.f;
	if (auto* Mesh = Surface.Get()) Mesh->SetVisibility(false);
}

void FMireSpill::Start(FVector Center, FVector DrainDirection)
{
	Source = FVector(Center.X,Center.Y,8.);
	Forward = DrainDirection.GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
	Side = FVector::UpVector ^ Forward;
	Age = Cycle = 0.f;
	Tick(0.f);
}

void FMireSpill::Tick(float DeltaSeconds)
{
	auto* Mesh = Surface.Get();
	if (Age < 0.f || !Mesh) return;
	Age = FMath::Min(Age+DeltaSeconds,MireSpill::SpreadTime);
	Cycle = FMath::Frac(Cycle+DeltaSeconds/MireSpill::Period);

	// Ease the covered area, then take its square root for radial motion.
	// Fast discharge followed by a much slower, thin capillary front.
	const float Rush = FMath::Max(0.f,1.f-Age/1.34f);
	const float Seep = 1.f-Age/MireSpill::SpreadTime;
	const float Area = 1.f-.57f*FMath::Square(FMath::Square(Rush))-.41f*Seep*Seep*Seep;
	const float Radius = 444.4f*FMath::Sqrt(Area);
	// Bias the smaller spill toward the jaw so the brightest plumes can
	// escape between the front limbs even as the mantle comes to rest.
	const FVector Origin = Source + Forward*(108+38*Rush);
	Liquid.Begin();
	DrawSlick(Origin,Radius);
	if (Age < 1.29f) Pour(Origin,Radius);
	Liquid.Finish(Mesh);
}

void FMireSpill::DrawSlick(FVector Origin, float Radius)
{
	using ESurface = FMireFluid::ESurface;
	const FVector Z = FVector::UpVector;
	const float Clock = Cycle*UE_TWO_PI;
	const float Opacity = FMath::SmoothStep(0.f,.085f,Age);
	const auto Radial = [&](float A) { return Forward*FMath::Cos(A)+Side*FMath::Sin(A); };

	// The surface follows the shallows with no raised lip. The shader
	// advects pigment into transparent channels inside the final spokes.
	constexpr int32 Sides = 144;
	struct FSpoke { FVector Offset; float Bend; };
	FSpoke Spokes[Sides+1];
	for (int32 I=0; I<Sides; ++I)
	{
		const float A = I*UE_TWO_PI/Sides;
		Spokes[I] = {Radial(A)*(Radius*MireSpill::Edge(A,Clock)),
			1.1f*FMath::Sin(A*5+Clock)+.56f*FMath::Sin(A*14-Clock*2)};
	}
	Spokes[Sides] = Spokes[0];
	Liquid.Sheet(19,Sides,ESurface::Film,Cycle,Opacity,[&](float A,float V)
	{
		const FSpoke& Spoke = Spokes[FMath::RoundToInt(A*(Sides/UE_TWO_PI))];
		const float Wave = 2.3f*FMath::Sin(17*V-3*Clock+Spoke.Bend)+1.4f*FMath::Cos(29*V+2*Clock-A*5);
		return Origin+Spoke.Offset*FMath::Max(V,.001f)+Z*(V*Wave);
	});
}

void FMireSpill::Pour(FVector Origin, float Radius)
{
	using ESurface = FMireFluid::ESurface;
	const FVector Z = FVector::UpVector;
	const float Rise = FMath::SmoothStep(0.f,.225f,Age);
	const float Curl = Rise*(1-FMath::SmoothStep(.31f,.92f,Age));

	// The rim initially rolls up into a fluted curtain. Its tallest folds
	// tear away as separate ropes of fluid, then fall back on the surface.
	if (Age < .92f)
	{
		Liquid.Sheet(10,120,ESurface::Stream,0.f,Curl*.88f,[&](float A,float V)
		{
			const float Peak = FMath::Square(.5f+.5f*FMath::Sin(9*A+1.36f*FMath::Cos(5*A)+Age*3));
			const float Width = Radius*MireSpill::Edge(A,Cycle*UE_TWO_PI);
			const float R = Width*(.68f+.28f*V+.11f*Peak*V*V);
			const float Height = Curl*(36*FMath::Sin(V*UE_HALF_PI)+V*V*(12+144*Peak));
			return Origin+(Forward*FMath::Cos(A)+Side*FMath::Sin(A))*R+Z*Height;
		});
	}
	for (int32 I=0; I<32; ++I)
	{
		const float A = I*2.4f+.32f;
		const FVector Dir = Forward*FMath::Cos(A)+Side*FMath::Sin(A);
		const FVector Across = Z ^ Dir;
		const float Delay = .02f+.026f*(I%7);
		const float Duration = .68f+.061f*(I%8);
		const float T = FMath::Clamp((Age-Delay)/Duration,0.f,1.f);
		const float Peak = 172.f+I*37%154;
		const float Distance = 267.f+I*83%156;
		const float Bias = 62.f*FMath::Sin(I*3.81f);
		const float Weight = FMath::SmoothStep(0.f,.13f,T)*(1-FMath::SmoothStep(.78f,1.f,T));
		auto Point = [&](float U)
		{
			return Source+Forward*116+Dir*(148+Distance*U)+Across*(Bias*U*(2-U))+Z*((42+4*Peak*U)*(1-U));
		};
		if (I<11)
		{
			FMireFluid::FNode Strand[13];
			const float Tail = FMath::Max(0.f,T-.35f)*1.47f;
			for (int32 J=0; J<13; ++J)
			{
				const float U = J/12.f;
				const float Head = FMath::Exp(-FMath::Square((U-.91f)*13));
				const float W = 5+19*FMath::Square(1-U)+13*Head;
				Strand[J] = {Point(FMath::Lerp(Tail,T,U)),J==12 ? .01f : Weight*W,Weight};
			}
			Liquid.Tube(Strand,9,Age*1.41f,.23f);
		}
		const FVector Travel = (Point(T+.01f)-Point(T-.01f)).GetSafeNormal();
		const float Size = 8.f+I*13%15;
		Liquid.Drop(Point(T)+Travel*(I<11 ? Size*1.8f : 0.f),Travel*(1.57f*Size),Size,Weight);
	}
}
