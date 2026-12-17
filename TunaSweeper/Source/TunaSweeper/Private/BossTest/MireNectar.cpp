#include "MireNectar.h"

#include "ProceduralMeshComponent.h"
#include "TentacleModel.h"
#include "TentacleTongue.h"

namespace MireNectar
{
	constexpr float BurstLife = .56f;

	float Bead(float Distance)
	{
		return FMath::Exp(-Distance * Distance);
	}
}

void FMireNectar::Hit(FVector LocalHit, FVector Direction)
{
	// Keep the newest impacts if several pellets arrive in the same frame.
	if (Bursts.Num() == MaxBursts) Bursts.RemoveAt(0, 1, EAllowShrinking::No);
	const FVector Aim = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	Bursts.Add(FBurst{LocalHit, Aim, ++Sequence});
}

void FMireNectar::Spill(int32 Side, const FTransform& Head, const TentacleTongue::FRig& Tongue, float Alpha)
{
	const FVector Up = FVector::UpVector;
	const FVector Forward = Head.GetUnitAxis(EAxis::X).GetSafeNormal2D();
	const float Sign = Side ? 1.f : -1.f;
	const float Time = FlowTime - (Side ? .28f : .08f);
	const float Fill = Side ? 1.46f : 1.23f;
	const float Front = FMath::SmoothStep(0.f, Fill, Time);
	const float Feed = Alpha * FMath::SmoothStep(0.f, .35f, Time);

	// Follow the concave floor of the throat to a gap in each row of teeth.
	// Stagger the two sides and let thick pulses overtake the wet film.
	FMireFluid::FNode Lip[27];
	constexpr int32 LipEnd = UE_ARRAY_COUNT(Lip) - 1;
	for (int32 I = 0; I <= LipEnd; ++I)
	{
		const float U = float(I) / LipEnd;
		const float T = U * FMath::Max(.035f, Front);
		const float Angle = -UE_HALF_PI - Sign * ((Side ? .49f : .70f) + (Side ? .52f : .39f)
			* FMath::Square(1 - T) + .045f * FMath::Sin(10 * T + Sign)
			+ .017f * FMath::Cos(17 * T - Time * 2.4f));
		const FVector Base = TentacleModel::LipPoint(16.91 - 5.98 * T, Angle);
		const FVector Out = FMath::Lerp(Up, Forward, FMath::SmoothStep(.54f, 1.f, T));
		const float Pulse = FMath::Square(.5f + .5f * FMath::Cos(12 * T - 6.1f * Time));
		const float Size = (Side ? 5.f : 6.f) + 7 * Pulse + 5 * MireNectar::Bead((U - .93f) * 16)
			+ 2 * FMath::Sin(17 * T + Sign - Time * 2.6f);
		const float Round = FMath::SmoothStep(0.f, .13f, U) * (1 - FMath::SmoothStep(.94f, 1.f, U));
		const float Overhang = 4.f + 17.f * FMath::Pow(T, 7.f);
		Lip[I] = {Head.TransformPosition(Base) + Out * Overhang, Size * Round * Feed, Feed};
	}
	Fluid.Tube(Lip, 10, Time * .48f, .14f);

	// A heavy bulb stretches the thread over the lip. At separation, store
	// the actual release point so the free drop no longer follows the jaw.
	const float Period = Side ? 1.15f : .94f;
	const float Wet = FMath::Max(0.f, Time - Fill);
	const int32 Cycle = FMath::FloorToInt(Wet / Period);
	const float Since = FMath::Max(0.f, Wet - Period * Cycle);
	const float Growth = FMath::SmoothStep(0.f, .98f, Since / Period);
	const float Pinch = FMath::SmoothStep(.68f, 1.f, Growth);
	const float Radius = Side ? 8.f : 10.5f;
	const FVector Root = Lip[LipEnd - 1].Point;
	const FVector Reach = Forward * 18 - Up * (2.f * Radius);
	FMireFluid::FNode Thread[12];
	constexpr int32 ThreadEnd = UE_ARRAY_COUNT(Thread) - 1;
	for (int32 I = 0; I <= ThreadEnd; ++I)
	{
		const float U = float(I) / ThreadEnd;
		const FVector P = Root + Forward * (18 * (2 * U - U * U)) - Up * (Radius * U * U * (1 + 2.3f * Growth));
		const float Width = (1 - U) * (1 - .88f * Pinch) + MireNectar::Bead((U - .78f) * 6.f) * Growth;
		const float A = Feed * FMath::SmoothStep(0.f, .28f, Wet);
		Thread[I] = {P, I == ThreadEnd ? .01f : Radius * Width * A, A};
	}
	Fluid.Tube(Thread, 9, Time, .09f);
	FDrip& Drip = Drips[Side];
	if (Cycle != Drip.Cycle) Drip = {Root + Reach, Cycle};
	const float Fall = FMath::Min(.33f, Since);
	const FVector Drop = Drip.Release + Forward * (27 * Fall) - Up * ((68 + 490 * Fall) * Fall);
	const float AboveWater = FMath::SmoothStep(0.f, Radius, float(Drop.Z));
	const float Free = Cycle == 0 ? 0.f : Feed * AboveWater * (1 - FMath::SmoothStep(.23f, .33f, Since));
	Fluid.Drop(Free > 0 ? Drop : Root, Up * Radius * (1.26f + Fall), Radius, Free);

	// A thinner rivulet adheres to each rolled outer margin, leaving the
	// vascular centre of the exposed tongue clear for aiming.
	const float Spread = FMath::SmoothStep(.24f, Side ? 2.93f : 2.31f, Time);
	FMireFluid::FNode Trail[29];
	constexpr int32 TrailEnd = UE_ARRAY_COUNT(Trail) - 1;
	for (int32 I = 0; I <= TrailEnd; ++I)
	{
		const float U = float(I) / TrailEnd;
		const float T = U * FMath::Max(.025f, Spread);
		const float Margin = .82f + .12f * T + .035f * FMath::Sin(13 * T + Sign);
		const FVector P = Tongue.Surface(.84f + T * (Side ? 3.58f : 4.39f), Margin * Sign);
		const float Slug = FMath::Square(.5f + .5f * FMath::Sin(15 * T - 5.25f * Time));
		const float Size = 3.4f + 3.1f * Slug + 4.f * MireNectar::Bead((U - .94f) * 18);
		const float Taper = FMath::SmoothStep(0.f, .14f, U) * (1 - FMath::SmoothStep(.94f, 1.f, U));
		const float A = Feed * FMath::SmoothStep(0.f, .14f, Spread);
		Trail[I] = {P + Up * 1.6, Size * A * Taper, A};
	}
	Fluid.Tube(Trail, 8, Time * .35f, .15f);
}

void FMireNectar::Spray(const FBurst& Impact)
{
	const float Age = Impact.Age;
	const FVector Up = FVector::UpVector;
	FRandomStream Random(Impact.Seed);
	const float Fade = 1 - FMath::SmoothStep(.34f, MireNectar::BurstLife, Age);
	// Two thick lateral arcs and a smaller back-spurt. All knots on an arc
	// sample the same trajectory. The tail sticks briefly, then accelerates
	// away from the wound and contracts into a round falling drop.
	for (int32 I = 0; I < 3; ++I)
	{
		const float Angle = I == 0 ? 76.f : I == 1 ? -81.f : (Impact.Seed & 1 ? 142.f : -142.f);
		const FVector Dir = Impact.Direction.RotateAngleAxis(Angle + Random.FRandRange(-19.f, 19.f), Up);
		const float Speed = Random.FRandRange(482.f, 644.f) * (I == 2 ? .58f : 1.f);
		const float Lift = Random.FRandRange(307.f, 482.f);
		const float Width = Random.FRandRange(15.f, 21.f) * (I == 2 ? .78f : 1.f);
		const float Release = Random.FRandRange(.084f, .126f);
		const float Tear = FMath::SmoothStep(Release, Release + .118f, Age);
		const float Tail = Tear * FMath::Max(0.f, Age - .048f);
		constexpr float Profile[] = {0, .93f, .70f, .52f, .32f, .29f, .38f, .64f, 1, .81f, 0};
		FMireFluid::FNode Filament[UE_ARRAY_COUNT(Profile)];
		constexpr int32 FilamentEnd = UE_ARRAY_COUNT(Profile) - 1;
		for (int32 J = 0; J <= FilamentEnd; ++J)
		{
			const float U = float(J) / FilamentEnd;
			const float T = FMath::Lerp(Tail, Age + .018f, U);
			const float Run = Speed * T * (1 - .67f * T) + 35 * (1 - FMath::Exp(-27 * T));
			const float Height = T * (Lift - 1240 * T) + 15 * FMath::Sin(UE_PI * U) * (1 - Tear);
			const FVector P = Impact.Origin + Dir * Run + Up * Height;
			const float Shape = FMath::Lerp(Profile[J], FMath::Sqrt(4 * U * (1 - U)), Tear);
			const float A = Fade * FMath::SmoothStep(0.f, 12.f, float(P.Z));
			Filament[J] = {P, Width * Shape * (1 - .37f * Tear) * A, A};
		}
		Fluid.Tube(Filament, 9, Age * 2, .15f * (1 - Tear));
	}

	for (int32 I = 0; I < 5; ++I)
	{
		const FVector Dir = Impact.Direction.RotateAngleAxis(I * 137.5f + Random.FRandRange(-38.f, 38.f), Up);
		const FVector Speed = Dir * Random.FRandRange(327.f, 647.f) + Up * Random.FRandRange(176.f, 558.f);
		const float Radius = Random.FRandRange(4.9f, 8.3f);
		const FVector P = Impact.Origin + (Speed - Up * (1060 * Age)) * Age;
		const FVector Axis = (Speed - Up * (2120 * Age)).GetSafeNormal();
		const float A = Fade * FMath::SmoothStep(0.f, 12.f, float(P.Z));
		Fluid.Drop(P, Axis * Radius * (1.82f - Age), Radius, A);
	}
}

void FMireNectar::Advance(UProceduralMeshComponent* Mesh, const FTransform& Head, const TentacleTongue::FRig& Tongue,
	float Droop, float DeltaSeconds)
{
	if (Droop <= 0 && FlowTime == 0 && Bursts.IsEmpty()) return;
	Fluid.Begin();
	FlowTime = Droop > 0 ? FlowTime + DeltaSeconds : 0.f;
	const float Alpha = FMath::SmoothStep(.06f, .55f, Droop);
	if (Alpha > 0)
	{
		Spill(0, Head, Tongue, Alpha);
		Spill(1, Head, Tongue, Alpha);
	}
	for (int32 I = Bursts.Num() - 1; I >= 0; --I)
	{
		FBurst& Burst = Bursts[I];
		Burst.Age += DeltaSeconds;
		if (Burst.Age >= MireNectar::BurstLife) Bursts.RemoveAt(I, 1, EAllowShrinking::No);
		else Spray(Burst);
	}
	Fluid.Finish(Mesh);
}

void FMireNectar::Reset(UProceduralMeshComponent* Mesh)
{
	Bursts.Reset();
	Drips[0] = Drips[1] = FDrip{};
	Sequence = 0;
	FlowTime = 0;
	Mesh->SetVisibility(false);
}
