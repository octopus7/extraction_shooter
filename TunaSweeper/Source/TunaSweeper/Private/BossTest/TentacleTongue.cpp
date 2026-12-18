#include "TentacleTongue.h"

#include "Materials/MaterialInterface.h"

namespace TentacleTongue
{
namespace
{
	constexpr int32 Sides = 80;
	constexpr int32 Margin = Sides / 4;
	constexpr int32 Interior = Margin - 6;
	constexpr int32 Spans = 10;
	constexpr int32 Last = 128;
	constexpr int32 Cleft = 114;
	constexpr int32 Cap = (Last + 1) * Sides;
	constexpr float FlinchSeconds = .18f;

	float Bell(float X)
	{
		return FMath::Exp(-X * X);
	}

	// At the cleft the upper and lower lips of the groove meet. Each half of
	// that figure eight then becomes the closed section of a separate prong.
	int32 Around(int32 Ring, int32 Side, int32 Delta)
	{
		const int32 Count = Ring < Cleft ? Sides : Sides / 2;
		return Ring * Sides + Side / Count * Count + (Side + Delta + Count) % Count;
	}

	// T belongs to the tissue. Q belongs to the path, with lips at 2,
	// the broad part of the muscle at 6 and the two trailing tips at 10.
	// Moving the lip over T feeds the same folds out of the throat and back.
	float Path(float T, float Lip)
	{
		return T < Lip ? 2 * T / Lip : 2 + 8 * (T - Lip) / (1 - Lip);
	}

	float RingAt(float Q, float Lip)
	{
		return Last * (Q < 2 ? Lip * Q * .5f : Lip + (Q - 2) * .125f * (1 - Lip));
	}

	FVector Spine(const FVector* Knots, float Q)
	{
		const int32 J = FMath::Min(FMath::FloorToInt(Q), Spans - 1);
		const FVector B = Knots[J], C = Knots[J + 1];
		const FVector A = J ? Knots[J - 1] : B * 2 - C;
		const FVector D = J + 2 <= Spans ? Knots[J + 2] : C * 2 - B;
		return FMath::CubicInterp((A + 4 * B + C) / 6, (C - A) * .5,
			(B + 4 * C + D) / 6, (D - B) * .5, double(Q - J));
	}

	void Bend(FVector* Knots, const FTransform& Head, const FVector& Landing, float Age,
		float Droop, float Windup, float Impact, float Life, float Tuck)
	{
		const float Swim = 2.18f * Age + .48f * FMath::Sin(3.43f * Age);
		const FVector Rest[Spans + 1] = {
			{60, 0, -18}, {97, 0, 23}, {160, 0, 88}, {235, 0, 110},
			{285, 12, 99}, {325, 26, 66}, {349, 13, 19}, {365, -14, -22},
			{389, -30, -47}, {417, -19, -53}, {446, 14, -33}
		};
		// Mouth coordinates: depth along the bite axis, across, vertical.
		// Negative Y is the cheek on the viewer's right. The terminal curl
		// rests over the lower teeth so the centre of the throat stays clear.
		const FVector Curled[Spans + 1] = {
			{-143, -59, 48}, {-68, -77, 41}, {7, -90, 22}, {34, -96, 4},
			{42, -98, -23}, {45, -98, -55}, {46, -83, -76}, {48, -53, -78},
			{51, -39, -50}, {53, -59, -32}, {56, -75, -49}
		};
		const FTransform Mouth(FRotator(50, 0, 0), FVector(125, 0, 117));
		const FVector Forward = Head.GetUnitAxis(EAxis::X).GetSafeNormal2D();
		const FVector Right = FVector::UpVector ^ Forward;
		const double Yaw = FMath::Atan2(Landing | Right, Landing | Forward);
		const double Range = Landing.Size2D();
		const float Heave = FMath::Sin(4.3f * Age);
		const float Drift = FMath::Sin(1.22f * Age - .48f);
		// Distances along, across and above the floor. The tip keeps sliding
		// past the thickest part as the last of the weight settles on the bank.
		const FVector Spilled[Spans + 1] = {
			{}, {}, {}, {286, 0, 154}, {Range - 162, 11, 107},
			{Range - 82, 8 + 4 * Heave, Landing.Z - 6}, {Range, 0, Landing.Z + 2},
			{Range + 82, -8 - 4 * Heave, Landing.Z - 6}, {Range + 154, -25, 52},
			{Range + 218, -23 + 6 * Drift, 24}, {Range + 278, -6 + 17 * Drift, 17}
		};
		for (int32 J = 0; J <= Spans; ++J)
		{
			FVector P = Rest[J];
			if (J >= 3)
			{
				const float U = (J - 3) / 7.f;
				const float Wave = Swim - 6.3f * U;
				P.X += U * (54 * Impact - 8 * Windup + 9 * FMath::Sin(Wave - .8f));
				P.Y = (P.Y + U * (31 * FMath::Sin(Wave) + 22 * FMath::Sin(1.31f * Age)))
					* (1 - .64f * Impact - .18f * Windup);
				P.Z += U * (16 * FMath::Cos(Wave) + 39 * Windup - 20 * Impact)
					+ U * U * U * (21 * FMath::Sin(3.1f * Age) + 26 * Windup);
				P = Head.TransformPosition(P);
				P.Z = FMath::Max(P.Z, 47.);
				const FVector& S = Spilled[J];
				const FVector Limp = Forward * S.X + Right * S.Y + FVector::UpVector * S.Z;
				const double Turn = Yaw * Droop * FMath::SmoothStep(0.f, 1.f, U * 2.3f);
				P = FMath::Lerp(P, Limp, Droop).RotateAngleAxisRad(Turn, FVector::UpVector);
				P.Z += 252 * U * Droop * (1 - Droop);
			}
			else P = Head.TransformPosition(P);
			if (Tuck > 0)
			{
				const float Tail = FMath::SmoothStep(4.f, 10.f, float(J));
				FVector Roll = Curled[J];
				// Keep the tip moving out in front as it turns back on itself.
				Roll.X += (1 - Tuck) * 230 * Tail;
				Roll.Y += Tail * 2.5f * FMath::Sin(Swim - J * .4f);
				P = FMath::Lerp(P, Head.TransformPosition(Mouth.TransformPosition(Roll)), Tuck);
			}
			Knots[J] = J == 0 ? P : FMath::Lerp(Knots[0], P, Life);
		}
	}

	// Positions are transverse coordinates (-1 to 1) and longitudinal
	// material coordinates (0 to 1). Each lobe is part of the same surface.
	struct FLobe
	{
		float X, T, Width, Length, Tilt, Height, Amber;
	};
	constexpr FLobe Lobes[] = {
		{-.16f, .304f, .63f, .064f,  .18f, .68f, .31f},
		{ .44f, .367f, .49f, .066f, -.22f, .81f, .70f},
		{-.38f, .417f, .63f, .078f, -.14f, .91f, .43f},
		{ .08f, .450f, .34f, .042f,  .15f, .72f, .92f},
		{ .51f, .489f, .50f, .072f,  .32f, .93f, .54f},
		{-.68f, .515f, .36f, .051f, -.35f, .74f, .35f},
		{-.12f, .563f, .66f, .086f,  .18f, 1.00f, .88f},
		{ .59f, .608f, .43f, .062f, -.26f, .86f, .33f},
		{-.48f, .659f, .56f, .067f,  .27f, .91f, .56f},
		{ .16f, .685f, .47f, .056f, -.21f, .96f, .81f},
		{ .64f, .735f, .41f, .048f,  .21f, .73f, .65f},
		{-.18f, .771f, .64f, .065f, -.17f, .82f, .40f}
	};

	struct FInterior
	{
		float Bulge = 0;
		float Amber = 0;
		FVector2f Pulse = FVector2f::ZeroVector;
	};

	FInterior SampleInterior(float X, float T)
	{
		FInterior Sample;
		float Sum = 0;
		for (const FLobe& L : Lobes)
		{
			const float V = (T - L.T) / L.Length;
			const float U = (X - L.X) / L.Width + L.Tilt * V;
			const float RadiusSq = U * U + V * V;
			if (RadiusSq >= 1) continue;
			const float Dome = L.Height * FMath::Pow(1 - RadiusSq, 1.36f);
			const float Weight = Dome * Dome * Dome;
			// The crest leads the lower flanks. Adjacent swellings follow
			// a little later as the contraction moves down the tongue.
			const float Delay = 17 * L.T + L.X * .84f + .81f * RadiusSq + .38f * V;
			Sample.Pulse += FVector2f(FMath::Cos(Delay), FMath::Sin(Delay)) * Weight;
			Sample.Amber += L.Amber * Weight;
			Sum += Weight;
		}
		if (Sum > 0)
		{
			Sample.Bulge = FMath::Pow(Sum, 1.f / 3.f);
			Sample.Amber *= Sample.Bulge / Sum;
			Sample.Pulse *= Sample.Bulge / Sum;
		}
		return Sample;
	}

	// A narrow cleft between two pressed lips opens to reveal the same
	// patch of tissue that was tucked into the groove.
	FVector2f Section(float B, float Ridge, const FInterior& Sample, float Open)
	{
		const float Edge = FMath::Lerp(.029f, .83f, Open);
		const float Lip = FMath::Lerp(.615f, .405f, Open);
		if (B <= Interior)
		{
			const float X = B / Interior;
			const float Bed = .625f - .22f * FMath::Square(X * X);
			const float Crown = .515f * Sample.Bulge * (1 - FMath::SmoothStep(.76f, 1.f, X));
			const float Z = FMath::Lerp(.58f + .035f * X * X, Bed + Crown, Open);
			return FVector2f(X * Edge, Z);
		}
		const float U = (B - Interior) / (Margin - Interior);
		const float Y = Edge + (1 - Edge) * FMath::SmoothStep(0.f, 1.f, U);
		const float Z = Lip * FMath::Cos(U * UE_HALF_PI) + (.64f - .22f * Open) * FMath::Sin(U * UE_PI) * Ridge;
		return FVector2f(Y, Z);
	}
}

void FRig::Build(UProceduralMeshComponent* Mesh)
{
	ClearFlinch();
	constexpr int32 VertexCount = Cap + 3;
	Skin.SetNum(Cap);
	Positions.SetNum(VertexCount);
	Normals.SetNum(VertexCount);
	Tangents.SetNum(VertexCount);
	MaterialUV.SetNum(VertexCount);
	Colors.SetNum(VertexCount);
	TArray<FVector2D> UV;
	UV.SetNum(VertexCount);
	TArray<int32> Indices;
	Indices.Reserve(6 * (VertexCount - 2));

	for (int32 I = 0; I <= Last; ++I)
	{
		const float T = float(I) / Last;
		const float Divide = FMath::SmoothStep(.81f, float(Cleft) / Last, T);
		const float Fork = FMath::Max(0.f, float(I - Cleft + 1) / (Last - Cleft + 1));
		const float Muscle = FMath::SmoothStep(.06f, .25f, T) * (1 - FMath::SmoothStep(.79f, .88f, T));
		const float Join = FMath::SmoothStep(.758f, .882f, T);
		const float Seam = .024f * FMath::Sin(21 * T) + .013f * FMath::Sin(43 * T);
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 K = I * Sides + J;
			const int32 Next = Around(I, J, 1);
			if (I == 0) Indices.Append({Next, K, Cap + 2});
			if (I < Last)
			{
				// Stitch the fork to the last undivided ring. The two triangles
				// meet along one shared edge at the bottom of the cleft.
				const bool bSeam = I + 1 == Cleft && (J + 1) % (Sides / 2) == 0;
				const int32 Far = bSeam ? Around(I + 1, J, 1) : Next + Sides;
				Indices.Append({K, Next, K + Sides, Next, Far, K + Sides});
				if (bSeam) Indices.Append({Next, Next + Sides, Far});
			}
			else Indices.Append({K, Next, Cap + J / (Sides / 2)});

			const float Sign = J < Sides / 2 ? 1.f : -1.f;
			const float B = float(FMath::Min(J, Sides - J));
			const float A = UE_TWO_PI * J / Sides;
			const float X = FMath::Sin(A), Z = FMath::Cos(A);
			const float Side = FMath::Abs(X);
			const float Top = FMath::Max(0.f, Z);
			const float R = FMath::Min(B / Interior, 1.f);
			const float Inner = FMath::SmoothStep(.16f, .28f, T) * (1 - FMath::SmoothStep(.77f, .85f, T))
				* (1 - FMath::SmoothStep(float(Interior - 1), float(Interior + 1), B));
			const FInterior Sample = B <= Interior && Muscle > 0 ? SampleInterior(Sign * R, T) : FInterior{};
			const float Furrow = Bell(B * .61f);
			const float Phase = 35 * T + 1.7f * FMath::Sin(13 * T + Sign);
			const float Ridge = 1 + .044f * FMath::Cos(Phase) + .022f * FMath::Sin(51 * T + Sign);
			const float Fringe = Bell((B - Interior - 2) * .64f);
			const float Relief = 1 + .012f * FMath::Sin(Phase) + .082f * Fringe;
			const FVector2f Peel(X * Relief, Z * Relief - .26f * Furrow);
			const float Taper = 1 - .95f * FMath::Pow(Fork, 1.36f);
			const float Spread = .5f + .78f * Fork + .24f * FMath::Sin(Fork * UE_PI);
			const FVector2f Prong(Sign * (Spread - .5f * FMath::Cos(2 * A) * Taper),
				Sign * .65f * FMath::Sin(2 * A) * Taper);
			auto Shape = [&](float Open)
			{
				FVector2f P = Peel;
				if (B <= Margin)
				{
					FVector2f Slice = Section(B, Ridge, Sample, Open);
					Slice.X = Slice.X * Sign + Seam * (1 - FMath::SmoothStep(float(Interior), float(Margin), B));
					// Ease the pressed lips into a rounded tip before it forks.
					const float Fold = T > .758f && Open == 0 ? 1 - Join : Muscle;
					P = FMath::Lerp(P, Slice, Fold);
				}
				return FMath::Lerp(P, Prong, Divide);
			};
			FSkin& V = Skin[K];
			V.Closed = Shape(0);
			V.Open = Shape(1);
			const float Pink = .23f + .47f * Top + .17f * Side + .08f * FMath::Sin(Phase);
			FLinearColor Cover = FMath::Lerp(FLinearColor(.13f,.003f,.04f), FLinearColor(.82f,.046f,.17f), Pink);
			Cover = FMath::Lerp(Cover, FLinearColor(1.f,.21f,.32f), .54f * Fringe + .65f * Fork);
			Cover *= 1 - .64f * (1 - Join) * Bell((B - Interior) * .94f);
			const float RimShade = 1 - .65f * FMath::SmoothStep(.76f, 1.f, R);
			FLinearColor Flesh = FMath::Lerp(FLinearColor(.44f,.033f,.004f), FLinearColor(1.f,.181f,.007f),
				FMath::SmoothStep(.02f, .60f, Sample.Bulge));
			Flesh = FMath::Lerp(Flesh, FLinearColor(1.f,.57f,.041f), Sample.Amber);
			// The closed slit is shadowed by the pink lips, with a faint
			// russet line at its base. No gold is emitted through the cover.
			V.Cover = FMath::Lerp(Cover, FLinearColor(.39f,.023f,.012f), Inner * .90f);
			V.Interior = FMath::Lerp(Cover, Flesh * RimShade, Inner);
			V.Pulse = Sample.Pulse * (Inner * (1 - FMath::SmoothStep(.76f, 1.f, R)));
			V.Inner = Inner;
			V.Flush = .12f + .39f * Fringe + Inner * .33f;
			V.Glow = Inner * (.11f + .16f * Sample.Bulge + .09f * Sample.Amber);
			V.Roughness = .30f - .076f * Top - .032f * Inner - .018f * Fringe;
			// Fixed material coordinates travel with the swelling. Alpha masks
			// the outer lips, the underside, and the tips beyond the split.
			UV[K] = FVector2D(.5 + .5 * Sign * B / Interior, T);
		}
	}
	UV[Cap] = FVector2D(.75, 1);
	UV[Cap + 1] = FVector2D(.25, 1);
	UV[Cap + 2] = FVector2D(.5, 0);
	Pose(nullptr, FTransform(FRotator(0, 180, 0), FVector(0, 0, 220)), FVector::ZeroVector, 0, 0, 0, 0, 1);
	Mesh->CreateMeshSection(0, Positions, Indices, Normals, UV, MaterialUV, {}, {}, Colors, Tangents, false);
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Tentacle/M_LingualTissue.M_LingualTissue")));
}

void FRig::AdvanceFlinch(float DeltaSeconds)
{
	if (WoundRing == INDEX_NONE) return;
	FlinchAge += DeltaSeconds;
	if (FlinchAge >= FlinchSeconds) ClearFlinch();
}

void FRig::ClearFlinch()
{
	WoundRing = INDEX_NONE;
	FlinchAge = 0.f;
}

void FRig::Pose(UProceduralMeshComponent* Mesh, const FTransform& Head, const FVector& Landing,
	float Age, float Droop, float Windup, float Impact, float Life, float Tuck)
{
	FVector Knots[Spans + 1];
	Tuck = FMath::Clamp(Tuck, 0.f, 1.f);
	Bend(Knots, Head, Landing, Age, Droop, Windup, Impact, Life, Tuck);
	Lip = FMath::Lerp(FMath::Lerp(.47f, .16f, Droop), .56f, Tuck);
	FVector Centers[Last + 1];
	for (int32 I = 0; I <= Last; ++I)
	{
		Centers[I] = Spine(Knots, Path(float(I) / Last, Lip));
	}

	// Transport the cross-section through the bends. Using world up as a
	// reference here would flip the entire tip as it passes through vertical.
	const float Throb = 6.7f * Age + .27f * FMath::Sin(4.3f * Age);
	const FVector2f Drive(FMath::Sin(Throb), -FMath::Cos(Throb));
	const FVector2f Recoil(FMath::Cos(Throb), FMath::Sin(Throb));
	const float Pinch = WoundRing == INDEX_NONE ? 0.f : Life * FMath::SmoothStep(0.f,.04f,FlinchAge)
		* (1 - FMath::SmoothStep(.057f,FlinchSeconds,FlinchAge));
	FVector Previous = Head.GetUnitAxis(EAxis::X);
	FVector Across = Head.GetUnitAxis(EAxis::Y);
	for (int32 I = 0; I <= Last; ++I)
	{
		const float T = float(I) / Last;
		const FVector Before = Centers[I] - Centers[FMath::Max(I - 1, 0)];
		const FVector After = Centers[FMath::Min(I + 1, Last)] - Centers[I];
		const FVector Axis = (Before + After).GetSafeNormal(1.e-8, Previous);
		const FVector Curvature = (After.GetSafeNormal(1.e-8, Axis) - Before.GetSafeNormal(1.e-8, Axis))
			* (2 / FMath::Max((Before + After).Size(), .001));
		Across = FQuat::FindBetweenNormals(Previous, Axis).RotateVector(Across);
		Previous = Axis;
		const float Q = Path(T, Lip);
		const float Outside = FMath::SmoothStep(2.63f, 4.52f, Q);
		const float Open = FMath::SmoothStep(.04f, .95f, Droop + (.60f - T) * .42f);
		const float Twist = Outside * (1 - Droop) * (1 - Tuck) * (13 * FMath::Sin(8 * T - Age * 2.4f) + 8 * Windup);
		const FVector Wide = Across.RotateAngleAxis(Twist, Axis);
		const FVector Dorsal = Axis ^ Wide;

		// A travelling contraction lifts the margins before the muscle rolls
		// out. On recovery the folds are pulled back through the same opening.
		const float Wave = FMath::Frac(1.36f * Age - T * .86f + 1);
		const float Beat = Bell((Wave - .36f) * 11) + .55f * Bell((Wave - .57f) * 14);
		const float Pulse = Beat * (.21f + .68f * Windup + .34f * Impact + .18f * Droop);
		const float Squeeze = FMath::Sin(29 * T - 6 * Age) * .032f;
		const float Movement = Outside * (.14f * Pulse + Squeeze);
		const float Swell = Life * (1 + Movement);
		const float Belly = FMath::SmoothStep(2.8f, 5.8f, Q) * (1 - FMath::SmoothStep(6.15f, 9.36f, Q));
		const float Narrow = FMath::SmoothStep(7.44f, 9.35f, Q);
		const float Settled = FMath::SmoothStep(.54f, 1.f, Droop) * FMath::SmoothStep(3.5f, 5.f, Q)
			* (1 - FMath::SmoothStep(7.25f, 8.64f, Q));
		const float CurlTip = FMath::SmoothStep(5.9f, 10.f, Q);
		const float Width = Swell * FMath::Lerp(33 + 16 * Outside + 47 * Belly * Open - 27 * Narrow, 17.f - 13.f * CurlTip, Tuck);
		const float Depth = Swell * FMath::Lerp(26 + 7 * Outside + 53 * Belly * Open - 18 * Narrow, 16.f - 12.f * CurlTip, Tuck);
		// Release the lips from the throat towards the fork. Pressure from
		// a windup can move the jaw but cannot open the seam by itself.
		const float Release = FMath::SmoothStep(.055f, .97f, Droop + (.59f - T) * .74f);
		const float Aperture = Outside * Release * (1 - Tuck);
		const float Bounce = FMath::Sin(UE_PI * Droop) * Release;
		const float Light = .19f + .81f * FMath::SmoothStep(1.1f, 3.1f, Q);
		const float Fork = FMath::SmoothStep(float(Cleft) / Last, 1.f, T) * Life * (1 - Tuck);
		const float Flick = Fork * (1 - Droop);
		const FVector Split = Dorsal * (Flick * (9 + 9 * FMath::Sin(5.8f * Age - T * 6)))
			+ Wide * (Flick * 7 * FMath::Sin(3.1f * Age)) - Axis * (Flick * 5 + Fork * Droop * 7);
		const float AlongWound = float(I - WoundRing);
		const float AlongSq = FMath::Square(AlongWound / 13.f);
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 K = I * Sides + J;
			const FSkin& V = Skin[K];
			FVector2f Profile = FMath::Lerp(V.Closed, V.Open, Aperture);
			const float Lift = Drive | V.Pulse;
			const float Lag = Recoil | V.Pulse;
			Profile.Y += Aperture * (.091f * Lift + .036f * Lag * FMath::Abs(Lag) + .085f * Bounce * Lag);
			Profile.X += Aperture * (.032f * Lag - .025f * Lift * Profile.X);
			// Weight spreads the lower belly across the floor. The same pulse
			// still travels through it, with less vertical lift than at the jaw.
			const float Load = Settled * FMath::Max(-Profile.Y, 0.f);
			const float AcrossSkin = Width * Profile.X * (1 + .14f * Load);
			const float Height = Depth * Profile.Y * (1 + .15f * Load - .45f * Settled * Movement);
			FVector Offset = Wide * AcrossSkin + Dorsal * Height
				+ (J < Sides / 2 ? Split : -Split);
			// Gather the exposed tissue toward the hit and lift a slight rim.
			// Both margins that define Weak stay on their normal pose.
			if (Pinch > 0 && AlongSq < 1 && V.Inner > 0)
			{
				const float AcrossWound = float((J < Sides / 2 ? J : J - Sides) - WoundColumn);
				const float R2 = AlongSq + FMath::Square(AcrossWound / 10.f);
				if (R2 < 1)
				{
					const float Pull = Pinch * Aperture * V.Inner * FMath::Square(1 - R2);
					Offset -= (Dorsal * (.28f * Depth * (1 - 2.8f * R2))
						+ Axis * (7 + 1.2f * AlongWound) + Wide * (1.2f * AcrossWound)) * Pull;
				}
			}
			// Compress the inside of a tight bend before the skin folds back on itself.
			const double Strain = FMath::Max(0., (Curvature | Offset) - .60);
			FVector& Point = Positions[K];
			Point = Centers[I] + Offset / (1 + 2 * Strain * Strain);
			if (Point.Z < 5)
			{
				// Round the contact edge over the last five centimetres.
				const double Floor = FMath::Square(FMath::Max(0., Point.Z + 5)) / 20;
				Point.Z = FMath::Lerp(Point.Z, Floor, Life * Outside);
			}
			const float Blood = V.Flush * (.12f * Windup + .72f * Pulse + .16f * Impact);
			const FLinearColor Pigment = FMath::Lerp(V.Cover, V.Interior, Aperture);
			const FLinearColor Tint = FMath::Lerp(FLinearColor(.86f,.058f,.16f), FLinearColor(1.f,.25f,.023f), Aperture);
			FLinearColor Color = FMath::Lerp(Pigment, Tint, Blood) * Light;
			Colors[K] = Color.ToFColor(false);
			Colors[K].A = uint8(FMath::RoundToInt(255.f * V.Inner * Aperture));
			const float Glow = .055f + Aperture * V.Glow + Blood * (.43f + .53f * Aperture);
			MaterialUV[K] = FVector2D(Life * Light * Glow, V.Roughness);
		}
		if (I == 0)
		{
			Positions[Cap + 2] = Centers[0] - Axis * Life;
			Normals[Cap + 2] = -Axis;
			Tangents[Cap + 2] = FProcMeshTangent(Wide, false);
			Colors[Cap + 2] = Colors[0];
			MaterialUV[Cap + 2] = MaterialUV[0];
		}
		if (I == Last)
		{
			for (int32 J = 0; J < 2; ++J)
			{
				const int32 K = I * Sides + J * Sides / 2;
				Positions[Cap + J] = (Positions[K] + Positions[K + Sides / 4]) * .5 + Axis * Life;
				Normals[Cap + J] = Axis;
				Tangents[Cap + J] = FProcMeshTangent(Wide, false);
				Colors[Cap + J] = Colors[K];
				MaterialUV[Cap + J] = MaterialUV[K];
			}
		}
	}
	for (int32 I = 0; I <= Last; ++I)
	{
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 K = I * Sides + J;
			// Bisect unit directions so a long vertical wall cannot skew the
			// normal of the short, rounded edge beside it.
			const auto Bisect = [&](int32 Prev, int32 Next)
			{
				return (Positions[Next] - Positions[K]).GetSafeNormal() + (Positions[K] - Positions[Prev]).GetSafeNormal();
			};
			const FVector Along = Bisect(I ? K - Sides : K, I < Last ? K + Sides : K);
			const FVector Lateral = Bisect(Around(I, J, -1), Around(I, J, 1));
			Normals[K] = (Along ^ Lateral).GetSafeNormal(1.e-8, FVector::UpVector);
			Tangents[K] = FProcMeshTangent(Lateral.GetSafeNormal(1.e-8, FVector::RightVector), true);
		}
	}
	// Use both margins, interpolating between the rings currently passing
	// the centre of the swollen section. These are different rings on each pose.
	const float Target = RingAt(6.f, Lip);
	const int32 Nearest = FMath::FloorToInt(Target);
	const auto Midpoint = [&](int32 Ring)
	{
		return (Positions[Ring * Sides + Sides / 4] + Positions[Ring * Sides + Sides * 3 / 4]) * .5;
	};
	Weak = FMath::Lerp(Midpoint(Nearest), Midpoint(Nearest + 1), Target - Nearest);
	if (Mesh)
	{
		// M_LingualTissue reads slot 0 in radians. Blood and muscle share the same beat,
		// even when the encounter is paused, played slowly or restarted.
		if (Droop > 0.f) Mesh->SetCustomPrimitiveDataFloat(0, Throb);
		Mesh->UpdateMeshSection(0, Positions, Normals, {}, MaterialUV, {}, {}, Colors, Tangents);
	}
}

FVector FRig::Surface(float PathQ, float Side) const
{
	if (Positions.IsEmpty()) return FVector::ZeroVector;
	const float Q = FMath::Clamp(PathQ, 0.f, float(Spans));
	const int32 I = FMath::Min(FMath::FloorToInt(RingAt(Q, Lip)), Last - 1);
	// The interval containing the lips can straddle two different feed rates.
	const float Q0 = Path(float(I) / Last, Lip);
	const float Q1 = Path(float(I + 1) / Last, Lip);
	const float Along = FMath::Clamp((Q - Q0) / (Q1 - Q0), 0.f, 1.f);
	const float Across = -FMath::Clamp(Side, -1.f, 1.f) * Margin;
	const int32 Column = FMath::FloorToInt(Across);
	const float Lateral = Across - Column;
	const int32 J = (Column + Sides) % Sides;

	// Use the mesh diagonal, including the separate inside edges of the
	// two prongs. Bilinear sampling would float above a folded triangle.
	const FVector& B = Positions[Around(I, J, 1)];
	const FVector& C = Positions[(I + 1) * Sides + J];
	if (Along + Lateral <= 1)
	{
		const FVector& A = Positions[I * Sides + J];
		return A + (B - A) * Lateral + (C - A) * Along;
	}
	const FVector& D = Positions[Around(I + 1, J, 1)];
	return D + (C - D) * (1 - Lateral) + (B - D) * (1 - Along);
}

FVector FRig::Hit(const FVector& LocalHit)
{
	if (Positions.IsEmpty()) return FVector::ZeroVector;
	// Only the exposed upper patch can bleed. Keep the sample just inside
	// the rolled lips, even if a bullet touches the side of the hit capsule.
	const int32 First = FMath::CeilToInt(RingAt(4.f, Lip));
	const int32 End = FMath::Min(Cleft - 1, FMath::FloorToInt(RingAt(8.f, Lip)));
	double BestSq = TNumericLimits<double>::Max();
	FVector Best = Surface(6.f, 0.f);
	FIntVector Face(INDEX_NONE);
	auto Test = [&](int32 A, int32 B, int32 C)
	{
		const FVector Candidate = FMath::ClosestPointOnTriangleToPoint(LocalHit, Positions[A], Positions[B], Positions[C]);
		const double DistSq = FVector::DistSquared(LocalHit, Candidate);
		if (DistSq < BestSq)
		{
			BestSq = DistSq;
			Best = Candidate;
			Face = FIntVector(A,B,C);
		}
	};
	for (int32 I = First; I < End; ++I)
	{
		if (Colors[I * Sides].A == 0) continue;
		for (int32 J = 1 - Interior; J < Interior - 1; ++J)
		{
			const int32 A = I * Sides + (J + Sides) % Sides;
			const int32 B = I * Sides + (J + Sides + 1) % Sides;
			Test(A, B, A + Sides);
			Test(B, B + Sides, A + Sides);
		}
	}
	// Anchor the pinch to the same triangle as the liquid. Later rounds
	// still produce splashes without restarting an unfinished contraction.
	if (WoundRing == INDEX_NONE && Face.X != INDEX_NONE)
	{
		int32 Vertex = Face.X;
		for (int32 Other : {Face.Y,Face.Z})
			if (FVector::DistSquared(Best,Positions[Other]) < FVector::DistSquared(Best,Positions[Vertex]))
				Vertex = Other;
		WoundRing = Vertex / Sides;
		WoundColumn = Vertex % Sides;
		if (WoundColumn >= Sides/2) WoundColumn -= Sides;
	}
	return Best;
}
}
