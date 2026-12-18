#include "TentacleMovement.h"

namespace TentacleMovement
{
	// Uniform cubic spline through the shoulder, elbow and a curled wrist.
	// Continue each end tangent beyond the samples to keep both ends fixed.
	FVector Sample(const FVector (&Knots)[7], int32 Frame)
	{
		constexpr int32 Step = (TentacleArm::FrameCount-1)/6;
		if (Frame == TentacleArm::FrameCount-1) return Knots[6];
		const int32 K = Frame / Step;
		const FVector& B = Knots[K];
		const FVector& C = Knots[K+1];
		const FVector A = K ? Knots[K-1] : B*2-C;
		const FVector D = K < 5 ? Knots[K+2] : C*2-B;
		return FMath::CubicInterp((A+4*B+C)/6, (C-A)*.5, (B+4*C+D)/6, (D-B)*.5, double(Frame%Step)/Step);
	}
}

float FTentacleStance::FFoot::Angle() const
{
	// Lift clear before travelling, stop moving sideways before touchdown.
	return Bearing + Turn * FMath::SmoothStep(.14f,.86f,Progress);
}

float FTentacleStance::FFoot::Arch(float Lead) const
{
	const float T = Progress + Lead;
	const float Size = FMath::SmoothStep(3.f,30.f,FMath::Abs(Turn));
	return (.56f + .44f*Size) * FMath::SmoothStep(0.f,.43f,T) * (1.f-FMath::SmoothStep(.43f,1.f,T));
}

void FTentacleStance::Reset(float Heading)
{
	*this = FTentacleStance();
	ShoulderYaw = FRotator::NormalizeAxis(Heading);
	for (auto& Foot : Feet) Foot.Bearing = ShoulderYaw;
}

uint8 FTentacleStance::Advance(float DeltaSeconds, float Heading, bool bCanStep, uint8 Occupied)
{
	// Each tripod spans the front, opposite flank and rear. Peel the tips
	// off one by one and wait for the last to land before shifting support.
	constexpr int32 Tripods[2][3] = {{0,3,4}, {1,2,5}};
	uint8 Landed = 0;
	const float Aim = FRotator::NormalizeAxis(Heading);
	float Remaining = DeltaSeconds;
	// Keep the same cadence across frame rates. Substep six scalar tracks,
	// not the skinning or the water simulation.
	while (Remaining > UE_SMALL_NUMBER)
	{
		const float Dt = FMath::Min(Remaining, 1.f/60.f);
		Remaining -= Dt;
		const float Delta = bCanStep ? FMath::Clamp(FMath::FindDeltaAngleDegrees(ShoulderYaw,Aim),-62.f*Dt,62.f*Dt) : 0.f;
		ShoulderYaw = FRotator::NormalizeAxis(ShoulderYaw + Delta);
		Speed = FMath::Lerp(Speed, Delta/Dt, 1.f-FMath::Exp(-16.f*Dt));
		bool bSwing = false;
		for (int32 i=0; i<6; ++i)
		{
			auto& Foot = Feet[i];
			if (Foot.Progress >= 1.f) continue;
			Foot.Progress = FMath::Min(1.f,Foot.Progress+Dt/Foot.Duration);
			if (Foot.Progress < 1.f)
			{
				bSwing = true;
				continue;
			}
			Foot.Bearing = FRotator::NormalizeAxis(Foot.Bearing+Foot.Turn);
			Foot.Turn = 0;
			Landed |= 1 << i;
		}

		if (!bCanStep || bSwing) continue;
		const float Pace = FMath::Min(1.f,FMath::Abs(Speed)/62.f);
		const float Duration = FMath::Lerp(.355f,.232f,Pace);
		const float Delay = FMath::Lerp(.047f,.026f,Pace);
		for (int32 n=0; n<2; ++n)
		{
			const int32 Group = NextTripod ^ n;
			bool bBegan = false;
			for (int32 j=0; j<3; ++j)
			{
				const int32 Index = Tripods[Group][j];
				if (Occupied & (1<<Index)) continue;
				auto& Foot = Feet[Index];
				const float Error = FMath::FindDeltaAngleDegrees(Foot.Bearing,ShoulderYaw);
				// Absorb small aim corrections in the elbow. Anticipate a
				// continuing turn, but never reach through a neighbouring arm.
				if (FMath::Abs(Error) < 7.f) continue;
				const float Lead = Speed*Error > 0 ? Speed*Duration : 0.f;
				Foot.Turn = FMath::Clamp(Error+Lead,-39.f,39.f);
				Foot.Duration = Duration;
				Foot.Progress = -(Error < 0 ? j : 2-j)*Delay/Duration;
				bBegan = true;
			}
			if (bBegan)
			{
				NextTripod = 1-Group;
				break;
			}
		}
	}
	Heave = Shift = 0;
	for (int32 i=0; i<6; ++i)
	{
		if (Occupied & (1<<i)) continue;
		const float Lift = Feet[i].Arch(.045f);
		Shift += (i%2 ? -1.f : 1.f) * Lift;
		Heave += Lift / 3.f;
	}
	return Landed & ~Occupied;
}

void FTentacleDive::Pose(FVector (&Knots)[7]) const
{
	const float T = Time;
	// Submerge the resting wrist completely before advancing it under the rock.
	// The hook retreats into the same hole before the elbow unwinds at home.
	const float Dive = FMath::SmoothStep(.02f,.42f,T)*(1-FMath::SmoothStep(2.57f,Duration,T));
	const float Travel = FMath::SmoothStep(.42f,.98f,T)*(1-FMath::SmoothStep(2.27f,2.57f,T));
	const float Hit = T-Warning;
	const float Rise = FMath::SmoothStep(-.09f,.20f,Hit)*(1-FMath::SmoothStep(.50f,.89f,Hit));
	const float Curl = FMath::SmoothStep(.12f,.44f,Hit);
	const FVector Out = Target.GetSafeNormal2D();
	const FVector Across = (FVector::UpVector ^ Out)*(Arm ? 1 : -1);
	const FVector Up = FVector::UpVector;
	const float Snap = FMath::Sin(UE_PI*FMath::SmoothStep(.10f,.67f,Hit));
	FVector Buried[7] = {
		Knots[0],
		Knots[0]+Out*146+Across*84-Up*253,
		Target-Out*143+Across*34-Up*241,
		// Carry the thick part of the wrist through the surface. Leave the
		// tip high enough to read the hook above the smaller impact spray.
		Target+Out*13+Up*(68*Rise-141*(1-Rise)),
		Target+Across*63+Out*8+Up*(257*Rise-134*(1-Rise)),
		Target+Across*(38-90*Curl)+Out*91+Up*((398+86*Snap)*Rise-146*(1-Rise)),
		Target+Across*(115-259*Curl)-Out*(24+69*Curl)+Up*((496-169*Curl+62*Snap)*Rise-133*(1-Rise))
	};
	for (int32 K=1; K<7; ++K)
	{
		FVector Submerged = Knots[K];
		Submerged.Z = FMath::Lerp(Submerged.Z, -151., Dive);
		FVector P = FMath::Lerp(Submerged,Buried[K],Travel);
		// On stagger fold back below the water before handing the foot to the
		// normal pose. It can no longer deal damage from the first interrupted frame.
		P.Z = FMath::Lerp(P.Z,-175.,FMath::SmoothStep(0.f,.29f,Interrupted));
		Knots[K] = FMath::Lerp(P,Knots[K],FMath::SmoothStep(.32f,.75f,Interrupted));
	}
}

void FTentacleWatch::Advance(float Dt, bool bWatching, float Target)
{
	Blend = FMath::FInterpConstantTo(Blend,bWatching ? 1.f : 0.f,Dt,bWatching ? 6.f : 8.f);
	if (bWatching) Cycle = FMath::Fmod(Cycle+Dt,6.24f);
	const float T = FMath::Fmod(Cycle,3.12f);
	const float Side = Cycle<3.12f ? 1.f : -1.f;
	auto Pulse = [T](float Start, float Peak, float End, float Off)
	{
		return FMath::SmoothStep(Start,Peak,T)*(1.f-FMath::SmoothStep(End,Off,T));
	};
	// The eyes lock first, then one cheek tugs and the throat closes. Hold
	// the muscle clock briefly while the gaze and supporting feet stay live.
	Lock = Blend*Pulse(.015f,.16f,.89f,1.36f);
	Hold = Blend*Pulse(.38f,.49f,.77f,.91f);
	Clock += Dt*(1.f-Hold);
	Twitch = Side*Blend*(Pulse(.11f,.19f,.23f,.4f)-.59f*Pulse(.27f,.37f,.76f,1.14f)
		+.63f*Pulse(1.83f,1.95f,2.03f,2.28f));
	Draw = Blend*(Pulse(.19f,.45f,.79f,1.36f)+.48f*Pulse(1.91f,2.06f,2.09f,2.48f));
	Swallow = Blend*(Pulse(.235f,.48f,.79f,1.29f)+.28f*Pulse(1.95f,2.16f,2.2f,2.45f));
	const float Scan = (1.f-Lock)*(.23f*FMath::Sin(2.5f*Clock)+.16f*FMath::Sin(4.3f*Clock));
	Gaze = FMath::FInterpTo(Gaze,Target+Scan,Dt,31.f);
	Follow = FMath::FInterpTo(Follow,Gaze,Dt,7.4f);
}

float FTentacleWatch::Tension(int32 Arm, float Along) const
{
	// A contraction travels out from the shoulder and dies before the wrist.
	const float Delay = .046f*(Arm/2) + .038f*(Arm%2) + Along*.35f;
	const float T = FMath::Lerp(FMath::Fmod(Cycle,3.12f),.49f,Hold)-Delay;
	return Blend*(FMath::SmoothStep(.01f,.16f,T)*(1-FMath::SmoothStep(.29f,.58f,T))
		+.62f*FMath::SmoothStep(1.73f,1.92f,T)*(1-FMath::SmoothStep(1.94f,2.28f,T)));
}

void FTentacleFlinch::Hit(const FTransform& Head, const FVector& Point, const FVector& Direction, float Damage)
{
	// Consecutive bullets still tear the skin individually. Don't restart
	// the recoil before the shoulders have had a chance to come back down.
	if (Age < .31f) return;
	Age = 0.f;
	Side = FMath::Clamp(float(Head.InverseTransformPosition(Point).Y / 128.),-1.f,1.f);
	const FVector Inward = -Point.GetSafeNormal2D();
	Push = (Direction.GetSafeNormal2D()+.42*Inward).GetSafeNormal2D(UE_SMALL_NUMBER,Inward);
	Force = FMath::Clamp(.76f+Damage*.02f,.8f,1.28f);
}

float FTentacleFlinch::Weight(float Delay) const
{
	const float T = Age - Delay;
	if (T <= 0.f || T >= .29f) return 0.f;
	return Force * FMath::SmoothStep(0.f,.056f,T) * (1.f-FMath::SmoothStep(.079f,.29f,T));
}

FTentacleRetort FTentacleRetort::At(float Elapsed)
{
	// A sharp toss across the body, then a shorter counterturn. The tongue
	// is already curled out of the way when the pressure front leaves the jaw.
	auto Pulse = [Elapsed](float A, float B, float C, float D)
	{
		return FMath::SmoothStep(A,B,Elapsed)*(1.f-FMath::SmoothStep(C,D,Elapsed));
	};
	FTentacleRetort Pose;
	Pose.Gather = Pulse(0,.16f,.20f,.35f);
	Pose.Open = Pulse(.205f,.37f,.51f,.85f);
	Pose.Turn = -.83f*Pulse(.085f,.22f,.238f,.362f) + Pulse(.268f,.404f,.413f,.57f)
		- .56f*Pulse(.488f,.58f,.59f,.735f) + .17f*Pulse(.638f,.728f,.74f,.86f);
	Pose.Tuck = Pulse(.012f,.28f,.51f,.835f);
	return Pose;
}

double FTentacleWhip::Coil(double U, double SecondsFromImpact)
{
	// The shoulder is braking as the wrist starts to move. At the tip the
	// easing is purely quadratic so it is fastest on the contact frame.
	const double Lead = .48 - .34*U;
	const double Finish = .10*FMath::Square(1.-U);
	const double T = FMath::Clamp((SecondsFromImpact + Lead)/(Lead - Finish), 0., 1.);
	return 1. - FMath::Lerp(FMath::SmoothStep(0.,1.,T), T*T, U*U*U);
}

FVector FTentacleWhip::Knot(int32 Joint, double SecondsFromImpact) const
{
	const double U = Joint/6.;
	const double Bow = FMath::Sin(UE_DOUBLE_PI*U);
	const double Lift = Coil(U, SecondsFromImpact);
	FVector Low = FMath::Lerp(Shoulder,Target,U) + Across*(124.*Bow);
	Low.Z += 46.*Bow;
	FVector High = Low + Across*(130.*Bow) + FVector::UpVector*(327.*Bow + 206.*U);
	if (Joint == 5)
	{
		Low = Target - Along*(.13*Reach) + Across*46. + FVector::UpVector*39.;
		High = Target - Along*(.23*Reach) + Across*238. + FVector::UpVector*548.;
	}
	else if (Joint == 6)
	{
		Low = Target;
		High = Target - Along*(.39*Reach) + Across*105. + FVector::UpVector*432.;
	}
	// The bent section rolls outward, leaving the hook behind it. Limit
	// the draw-back at close range so the tip stays in front of the mouth.
	FVector P = FMath::Lerp(Low,High,Lift);
	const double Unfurl = 4.*Lift*(1.-Lift);
	P += (Along*(.054*Reach*Bow) + Across*(62.*U) + FVector::UpVector*(96.*U*U))*Unfurl;

	// Bury the end, then let a single low crease travel back up the arm.
	const double After = SecondsFromImpact - .18*(1.-U);
	if (After > 0.)
	{
		const double Press = FMath::Min(After/.042,1.) * (1.-FMath::SmoothStep(.09,.23,After));
		const double Peel = FMath::SmoothStep(.11,.28,After) * (1.-FMath::SmoothStep(.28,.53,After));
		P += Along*(39.*U*Press) + FVector::UpVector*(U*(64.*Peel - 36.*Press));
	}
	return P;
}

FVector FTentacleRig::PoseArm(UProceduralMeshComponent* Mesh, int32 Index, const FTransform& Head,
	float Age, bool bEntering, float Droop, float Life, float Attack, float SecondsFromImpact, const FVector& Target)
{
	using namespace TentacleArm;
	const int32 Pair = Index / 2;
	const int32 Sign = Index%2 ? 1 : -1;
	const double Cycle = Age*(1.24 + .17*Pair) + Index*1.75;
	const double Whip = FMath::Sin(Cycle * 1.37 - 2.2);
	const double Breath = FMath::Sin(Cycle-.8);
	const double Strain = 1 - Droop;
	// In local head coordinates the three pairs reach forward, out and back.
	// Each limb braces with a high shoulder before tapering into a loose hook.
	const FVector Rest[][7] = {
		{{58,125,129}, {121,256,158}, {210,342,126}, {357,348,86}, {488,279,99}, {592,291,162}, {624,392,211}},
		{{-20,155,145}, {-10,297,252}, {88,451,293}, {187,527,228}, {187,633,111}, {96,714,78}, {-1,684,137}},
		{{-107,108,172}, {-201,219,211}, {-279,349,258}, {-389,415,168}, {-515,425,82}, {-592,367,99}, {-651,263,175}}
	};
	const auto& Foot = Stance.Feet[Index];
	const double Curl = Foot.Arch();
	const double Wrist = Foot.Arch(.085f);
	const double Elbow = Foot.Arch(.15f);
	const float Separation = FMath::FindDeltaAngleDegrees(Stance.ShoulderYaw, FRotator::NormalizeAxis(Foot.Angle()));
	const FQuat Base(FVector::UpVector, FMath::DegreesToRadians(Stance.ShoulderYaw));
	const FVector Origin = Head.GetTranslation();
	const FVector Shoulder = Origin + Base.RotateVector(FVector(Rest[Pair][0].X, Sign*Rest[Pair][0].Y, -86+Pair*20));
	const FVector Along = Target.GetSafeNormal2D();
	const FVector Across = (FVector::UpVector ^ Along)*Sign;
	const FTentacleWhip Strike{Shoulder,Target,Along,Across,FMath::Min(1000.,Target.Size2D())};
	FVector Knots[7];
	for (int32 J=0; J<=6; ++J)
	{
		const double U = J/6.;
		FVector P = Rest[Pair][J];
		// Shoulder and elbow carry the breathing motion. On a planted
		// limb the last two knots have neither heading drift nor idle sway.
		const double Grip = FMath::SmoothStep(.18,.82,U);
		P.X += U * (24*Sign + (1-Grip)*43*FMath::Sin(Cycle - U*5));
		P.Y += U * (1-Grip)*(31*FMath::Sin(Cycle*.87-U*7) + U*Whip*24);
		P.Z += (27*U + 48*U*U)*FMath::Sin(Cycle*1.42 - U*6) + 17*Breath;
		P.Z = FMath::Lerp(100.-U*72., FMath::Max(33., P.Z), Strain);
		// The elbow folds first. The thinner hook peels up, tucks in
		// behind it and stretches out again over the next contact point.
		if (J == 6)
		{
			// Peel vertically through the surface before drawing the tip in.
			P *= 1.-.135*FMath::SmoothStep(.075,1.,Curl);
			P.Z = -4. + Curl*(182.-15.*Pair+12.*Sign);
		}
		else if (J == 5)
		{
			P *= 1.-.108*Wrist;
			P.Z = 12. + Wrist*(156.+14.*Pair);
		}
		else
		{
			const double Bow = FMath::Sin(UE_DOUBLE_PI*U);
			P.Z += Strain*Bow*(83.*Elbow + 24.*Stance.Heave + 22.*FMath::Abs(Separation)/32.);
			const double Pull = Watch.Tension(Index,U)*Bow*(1.-Elbow)*Strain;
			P.Z += Pull*(Pair==0 ? 50. : 34.);
			P.Y -= 37.*Pull;
			P.X -= 21.*Pull;
			const double Brace = Flinch.Weight(.018f+.065f*U) * Strain * (1.-Elbow) * (1.-Grip)
				* (.68-.32*Sign*Flinch.Side) * FMath::Sin(UE_DOUBLE_PI*.5*U);
			P.Z -= 48.*Brace;
			P.Y += 30.*Brace;
			P.X -= 21.*Brace;
		}
		P.Y *= Sign;
		const double Bearing = J>=5 ? Foot.Angle() : Stance.ShoulderYaw+Grip*Separation;
		P = P.RotateAngleAxis(Bearing,FVector::UpVector);
		if (J<5)
			P += (Shoulder - Base.RotateVector(FVector(Rest[Pair][0].X, Sign*Rest[Pair][0].Y, Rest[Pair][0].Z))) * FMath::Square(1-U);
		if (J == 0) P = Shoulder;
		if (Attack > 0 && J > 0)
			P = FMath::Lerp(P, Strike.Knot(J,SecondsFromImpact), Attack);
		Knots[J] = P - FVector(0,0,(1-Life)*455*U);
	}
	if (bEntering) Breach.Brace(Index,Knots);
	if (Dive.Arm == Index) Dive.Pose(Knots);
	FVector Positions[FrameCount];
	FTransform Frames[FrameCount];
	for (int32 I=0; I<FrameCount; ++I) Positions[I] = TentacleMovement::Sample(Knots,I);
	// Parallel transport keeps a curled tip from flipping its ventral surface
	// as its tangent crosses the vertical or reverses in a hook.
	FVector Previous = (Positions[1]-Positions[0]).GetSafeNormal();
	FVector Side = (FVector::UpVector ^ Previous).GetSafeNormal(1.e-8, FVector::RightVector);
	for (int32 I=0; I<FrameCount; ++I)
	{
		const double U = double(I)/(FrameCount-1);
		const FVector Tangent = (Positions[FMath::Min(I+1,FrameCount-1)] - Positions[FMath::Max(I-1,0)]).GetSafeNormal(1.e-8,Previous);
		Side = FQuat::FindBetweenNormals(Previous,Tangent).RotateVector(Side);
		Previous = Tangent;
		// Roll the suction cups along with the bend, not all at once.
		const double Lift = Attack > 0 ? FTentacleWhip::Coil(U,SecondsFromImpact) : 0.;
		const double Twist = Sign * (18 + 92*FMath::Sin(3.86*U-.52+Pair*.77) + 32*U*FMath::Sin(Cycle-4*U) + 46*Lift*Attack*U);
		Frames[I] = FTransform(FRotationMatrix::MakeFromXY(Tangent,Side.RotateAngleAxis(Twist,Tangent)).ToQuat(),Positions[I]);
	}
	Arms[Index].Pose(Mesh, MakeArrayView(Frames));
	return Knots[6];
}
