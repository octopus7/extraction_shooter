#include "TentacleModel.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace TentacleModel
{
namespace
{
	// The throat, lip, cheek and dorsal ridges share a single continuous surface.
	const FVector Mouth(125, 0, 117);
	const FVector Out(.6427876097, 0, .7660444431);
	const FVector Right(0, 1, 0);
	const FVector Up(-.7660444431, 0, .6427876097);
	const FVector Shadow(10, 6, 28);
	const FVector Hide(4, 38, 49);
	const FVector Jade(12, 111, 116);
	const FVector Mint(69, 224, 176);
	const FVector Flesh(112, 19, 37);

	// A small patch of the mantle grid can move without streaming the mouth or fangs.
	// Its perimeter shares the exact resting positions and normals of the adjacent skin.
	constexpr int32 MantleSides = 160;
	constexpr int32 JawStart = 93;
	constexpr int32 JawRows = 181-JawStart;
	constexpr int32 JawSlot = 3;
	constexpr int32 CrestSlot = 2;
	constexpr int32 FirstRow = 49, LastRow = 89;
	constexpr int32 FirstSide = 20, LastSide = 59;
	constexpr int32 Stride = LastSide - FirstSide + 1;
	constexpr int32 PodRow = 69;
	constexpr int32 PodSides[] = {27, 41, 52};
	const FVector PodLift(15, 0, 52);

	double Saturate(double X)
	{
		return FMath::Clamp(X, 0., 1.);
	}

	double Bell(double X)
	{
		return FMath::Exp(-X * X);
	}

	double Smooth(double X)
	{
		X = Saturate(X);
		return X * X * (3 - 2 * X);
	}

	FColor PigmentColor(const FVector& RGB)
	{
		return FColor(uint8(FMath::Clamp(RGB.X, 0., 255.)), uint8(FMath::Clamp(RGB.Y, 0., 255.)),
			uint8(FMath::Clamp(RGB.Z, 0., 255.)), 255);
	}

	FProcMeshVertex Vertex(FVector P, FVector RGB, double Glow = 0., double Roughness = .32)
	{
		FProcMeshVertex V;
		V.Position = P;
		V.Color = PigmentColor(RGB);
		V.UV1 = FVector2D(Glow, Roughness);
		return V;
	}

	// Each row is a closed loop. Weld the seam and use centred differences for the wet highlights.
	template<class FSample>
	void Sweep(FProcMeshSection& Section, int32 Rows, int32 Sides, FSample Sample, bool bCloseEnds = false,
		FProcMeshSection* Crest = nullptr)
	{
		auto& Vertices = Section.ProcVertexBuffer;
		const int32 Start = Vertices.Num();
		Vertices.AddUninitialized(Rows * Sides);
		for (int32 I = 0; I < Rows; ++I)
		{
			for (int32 J = 0; J < Sides; ++J)
			{
				FProcMeshVertex& V = Vertices[Start + I * Sides + J];
				V = Sample(I, UE_DOUBLE_TWO_PI * J / Sides);
				Section.SectionLocalBox += V.Position;
			}
		}
		for (int32 I = 0; I < Rows; ++I)
		{
			for (int32 J = 0; J < Sides; ++J)
			{
				const uint32 A = Start + I * Sides + J;
				const uint32 B = Start + I * Sides + (J + 1) % Sides;
				const int32 Prev = Start + I * Sides + (J + Sides - 1) % Sides;
				const FVector Tangent = (Vertices[B].Position - Vertices[Prev].Position).GetSafeNormal();
				const FVector Along = Vertices[I + 1 == Rows ? A : A + Sides].Position - Vertices[I == 0 ? A : A - Sides].Position;
				Vertices[A].Normal = (Tangent ^ Along).GetSafeNormal();
				Vertices[A].Tangent = FProcMeshTangent(Tangent, false);
				if (Crest && I >= FirstRow && I <= LastRow && J >= FirstSide && J <= LastSide)
				{
					const uint32 K = Crest->ProcVertexBuffer.Add(Vertices[A]);
					Crest->SectionLocalBox += Vertices[A].Position;
					if (I < LastRow && J < LastSide)
					{
						Crest->ProcIndexBuffer.Append({K, K + Stride, K + 1, K + 1, K + Stride, K + Stride + 1});
						continue;
					}
				}
				if (I + 1 < Rows)
				{
					Section.ProcIndexBuffer.Append({A, A + Sides, B, B, A + Sides, B + Sides});
				}
				if (bCloseEnds && J > 0 && J + 1 < Sides)
				{
					const uint32 First = Start + I * Sides;
					if (I == 0) Section.ProcIndexBuffer.Append({First, A, B});
					if (I + 1 == Rows) Section.ProcIndexBuffer.Append({First, B, A});
				}
			}
		}
	}

	void Submit(UProceduralMeshComponent* Mesh, int32 Slot, const FProcMeshSection& Section)
	{
		Mesh->SetProcMeshSection(Slot, Section);
		Mesh->SetMaterial(Slot, LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Environment/Tentacle/M_AbyssSkin.M_AbyssSkin")));
	}

	// Depth along the bite axis, half width, half height. Rows progress from nape to pharynx.
	const FVector Profile[] = {
		{-345, .2, .2}, {-328, 98, 79}, {-278, 166, 151}, {-230, 203, 207},
		{-179, 219, 251}, {-117, 223, 266}, {-72, 220, 263}, {-41, 213, 250},
		{-20, 193, 235}, {-12, 172, 221}, {-7, 155, 205}, {4, 142, 194},
		{2, 128, 183}, {-10, 116, 171}, {-32, 109, 159}, {-69, 100, 142},
		{-108, 83, 117}, {-142, 56, 81}, {-166, .2, .2}
	};

	FVector SectionAt(double T)
	{
		constexpr int32 Last = UE_ARRAY_COUNT(Profile) - 1;
		const int32 I = FMath::Min(Last - 1, FMath::FloorToInt(T));
		const double U = T - I;
		const FVector A = Profile[I], B = Profile[I + 1];
		const FVector TA = (B - Profile[FMath::Max(0, I - 1)]) * .5;
		const FVector TB = (Profile[FMath::Min(Last, I + 2)] - A) * .5;
		return A + U * (TA + U * (3 * (B - A) - 2 * TA - TB + U * (TA + TB - 2 * (B - A))));
	}

	struct FSkin
	{
		FVector P;
		FVector Color;
		double Glow;
	};

	FSkin Mantle(double T, double Angle)
	{
		const double Y = FMath::Cos(Angle), Z = FMath::Sin(Angle);
		const double Azimuth = FMath::Atan2(Y, Z);
		const double A = FMath::Abs(Azimuth);
		const double Phase = T * .57 + 2.3 * Z;
		const FVector Shape = SectionAt(T);
		const double Hood = Bell((T - 5.98) / 1.92);
		const double Crest = Bell((Azimuth + .06) / .17) + .86 * Bell((A - .51 - .045 * Y) / .158)
			+ .47 * Bell((A - .94 + .04 * Y) / .16);
		const double Flute = FMath::Cos(12 * Azimuth + .55 * FMath::Sin(Phase) + .16 * T);
		const double Fold = FMath::Sin(6.5 * T + 6 * Z + .42 * FMath::Sin(10 * Angle));
		const double Gills = Bell((T - 5.2) / 2.1) * Bell((A - 1.8) / .66);
		const double Corrugation = Gills * (11 * Fold + 5 * Fold * Fold);
		const double Rim = Bell((T - 11.5) / 2.4);
		const double Scallop = 7 * FMath::Sin(5 * Angle + .4) + 4 * FMath::Sin(9 * Angle + .8);
		const double Muscle = Bell((T - 9.7) / 2.2) * (5 * FMath::Sin(4.6 * T + 3.5 * Z + Scallop * .17));
		const double Gums = Bell((T - 12.1) / 1.42) * FMath::Cos(32 * Angle + .7 * FMath::Sin(Angle * 5));
		const double Envelope = Smooth(T) * Smooth(18 - T);
		const double Offset = Envelope * (Corrugation + Hood * (9 * Flute + 7 * Crest)
			+ Rim * Scallop + Muscle + 2.6 * Gums);
		const double Lip = 12 * Bell((A - .29) / .18) - 15 * Bell(A / .15);
		const double Depth = Shape.X + Envelope * (Rim * (Scallop + Lip) + 4 * Gums + 8 * Hood * Crest);
		const double Width = (Shape.Y + Offset) * Y + 4 * Rim * FMath::Sin(4 * Angle);
		const double Height = (Shape.Z + Offset) * Z + 88 * Hood * Crest + Rim * (Lip + 4 * Y);
		FVector P = Mouth + Out * Depth + Right * Width + Up * Height;

		const double Ridge = Saturate(.23 + .23 * Z + .34 * Crest + .16 * Flute);
		FVector Color = FMath::Lerp(Shadow, Hide, Smooth((T - 1) / 3.));
		Color = FMath::Lerp(Color, Jade, Hood * Ridge);
		Color *= 1 + .56 * Fold * Gills + .13 * Muscle / 5;
		Color = FMath::Lerp(Color, Shadow, Smooth((T - 8) / 2.8));
		Color = FMath::Lerp(Color, Flesh * (1 + .23 * Gums), Smooth((T - 10.15) / 2));
		Color = FMath::Lerp(Color, FVector(2, 1, 5), Smooth((T - 12.2) / 2.95));
		const double Tract = A - (.77 + .046 * FMath::Sin(Phase + T) + .09 * (T - 5));
		const double Spots = Bell(Tract / .052) * Bell((T - 5.3) / 2.1)
			* Smooth((FMath::Cos(7.3 * T + 3 * Y) + .42) / 1.2);
		const double Freckles = Gills * Bell((Fold - .81) / .24) * Bell((A - 1.71) / .34);
		const double CrestLights = Bell((A - .37 - .085 * (T - 6) - .03 * Y) / .044) * Bell((T - 7.2) / 1.75)
			* Smooth((FMath::Cos(6.1 * T + 4 * Y) + .55) / 1.1);
		const double GillLights = Bell((A - 1.88 - .057 * FMath::Sin(4 * T)) / .061) * Bell((T - 8.1) / 1.55)
			* Smooth((FMath::Cos(7.5 * T + 4 * Y) + .45) / 1.1);
		const double Mark = Saturate(Spots + Freckles * .86 + .88 * CrestLights + .77 * GillLights);
		Color = FMath::Lerp(Color, Mint, Mark);
		return {P, Color, Mark * .85};
	}

	struct FEye
	{
		FVector Center, N, U, V;
		double Radius;

		FEye(double Side, double Angle, double T, double Size)
		{
			Center = Mantle(T, Side > 0 ? Angle : UE_DOUBLE_PI - Angle).P;
			N = (Out + Right * (.56 * Side) + Up * (.29 * FMath::Sin(Angle))).GetSafeNormal();
			U = ((Up ^ N).GetSafeNormal()).RotateAngleAxis(25 * Side, N);
			V = N ^ U;
			Radius = Size;
		}

		void Sculpt(FSkin& Skin) const
		{
			const FVector Local = (Skin.P - Center) / Radius;
			const double D = Local | N;
			if (FMath::Abs(D) > 1.65) return;
			const double X = Local | U, Y = (Local | V) / .68;
			const double R = FMath::Sqrt(X * X + Y * Y);
			if (R >= 2.08) return;
			const double Lid = Bell((R - 1.21) / .26);
			const double Wrinkle = Bell((R - 1.66) / .19);
			const double H = -.07 * R * R + (.30 + .07 * Y) * Lid - .052 * Wrinkle;
			const double Weight = Smooth((2.08 - R) / .8) * Smooth((1.65 - FMath::Abs(D)) / .7);
			Skin.P += N * ((H - D) * Radius * Weight);
			const FVector Brow = FMath::Lerp(Shadow, Hide + Jade * .21, Saturate(Lid * (.85 + .22 * Y)));
			Skin.Color = FMath::Lerp(Skin.Color, Brow, Weight);
			Skin.Glow *= 1 - Weight;
		}
	};

	const FEye& Eye(int32 Index)
	{
		static const FEye Eyes[] = {
			{1, .47, 8.04, 39}, {-1, .47, 8.04, 39},
			{1, .87, 7.72, 23}, {-1, .87, 7.72, 23}
		};
		return Eyes[Index];
	}

	// Keep the rest coordinates and deformation weights with the iris so the
	// fibre pattern and capillaries move with the pupil.
	double Cornea(double X, double Y)
	{
		return .47 - .35 * X * X - .22 * Y * Y;
	}

	void AddEye(FProcMeshSection& Section, FEyeState& State, int32 Index)
	{
		const FEye& E = Eye(Index);
		const int32 Sides = Index < 2 ? 88 : 56;
		auto Sample = [&](double X, double Y, double Height, FVector Color, double Emission,
			double Roughness, double Gaze, double Blink)
		{
			FProcMeshVertex V = Vertex(E.Center + E.Radius * (E.U * X + E.V * (.68 * Y) + E.N * Height),
				Color, Emission, Roughness);
			V.UV0 = FVector2D(X, Y);
			V.UV2 = FVector2D(Gaze, Blink);
			V.UV3 = FVector2D(Index, Height - Cornea(X, Y));
			State.Pigments.Add({V.Color,V.Color,0.f});
			return V;
		};
		// The oval iris narrows to a black blade. Offset the rings with a fixed angular
		// pattern so the gold fibres travel with the pupil rather than flickering.
		Sweep(Section, 23, Sides, [&](int32 I, double Angle)
		{
			const double T = I / 22.;
			const double Fiber = .56 * FMath::Sin(27 * Angle + .5 * T) + .3 * FMath::Cos(19 * Angle - T)
				+ .14 * FMath::Cos(9 * Angle + T);
			const double R = 1.08 - 1.077 * T;
			const double Slit = Smooth((T - .34) / .53);
			const double X = FMath::Cos(Angle) * R * (1 - .52 * Slit);
			const double Y = FMath::Sin(Angle) * (R + .32 * Slit * Smooth((1 - T) / .14));
			const double Iris = Smooth((T - .06) / .19) * Smooth((.814 - T) / .084);
			const double Ring = Bell((T - .28) / .051) + .9 * Bell((T - .72) / .047);
			const double Value = Saturate(.44 + .34 * Fiber + .4 * Ring - .17 * Y);
			const FVector Gold = FMath::Lerp(FVector(77, 18, 2), FVector(244, 148, 33), Value);
			FProcMeshVertex V = Sample(X, Y, Cornea(X, Y), FMath::Lerp(FVector(1, 2, 5), Gold, Iris),
				Iris * (.21 + .2 * Ring), .14, Smooth(T / .48), 0.);
			// Irregular forks lead the red wash from the outer rim inward.
			// The slit, eyelids and white reflections keep their original colours.
			const double A = Angle + 1.41 * Index;
			const double Path = 6. * A + 1.23 * FMath::Sin(3. * A + 3. * T) + .46 * FMath::Sin(11. * T + A);
			const double Fork = FMath::Max(0., T - .33) * 6.4;
			const double Vein = FMath::Max(Bell((1. - FMath::Cos(Path)) * 7.),
				.74 * Bell((1. - FMath::Cos(Path + Fork)) * 14.)) * Smooth((.75 - T) / .30);
			const FVector Ruby = FMath::Lerp(FVector(132,1,9),FVector(255,18,24),Value) * (1. - .61 * Vein);
			auto& Pigment = State.Pigments.Last();
			Pigment.Red = PigmentColor(FMath::Lerp(FVector(1,2,5),Ruby,Iris));
			Pigment.Threshold = float(FMath::Clamp(1.08*(T-.16) - .23*Vein + .047*FMath::Sin(3.*A),0.,.7));
			return V;
		}, false);
		// Eyelids close over the convex lens. The outer loops tuck into the sculpted brow.
		Sweep(Section, 9, Sides, [&](int32 I, double Angle)
		{
			const double T = I / 8., C = FMath::Cos(Angle), S = FMath::Sin(Angle);
			const double X = C * (1.38 - .44 * T);
			const double Y = S * (1.38 - (.57 + .18 * C * C) * T) - .07 * T;
			const double Height = FMath::Lerp(-.04, Cornea(X, Y) + .042, Smooth(T * 1.5))
				+ (.19 + .09 * S) * Bell((T - .49) / .26);
			const FVector Color = FMath::Lerp(Hide + Jade * .16, FVector(2, 3, 9), Smooth((T - .36) / .54));
			return Sample(X, Y, Height, Color, 0., .29, 0., 1.008 * Smooth((T - .18) / .81));
		});
		for (int32 Glint = 0; Glint < 2; ++Glint)
		{
			Sweep(Section, 3, 12, [&](int32 I, double Angle)
			{
				const double R = (.101 - Glint * .057) * (1 - .49 * I);
				const double X = -.25 + .22 * Glint + R * FMath::Cos(Angle);
				const double Y = .35 + .086 * Glint + R * FMath::Sin(Angle) * 1.3;
				return Sample(X, Y, Cornea(X, Y) + .014, FVector(235, 255, 243), 1.6, .12, .23, 0.);
			});
		}
	}

	FMaw::FPoint BiteWeights(const FVector& Rest, double Row, double Angle)
	{
		const double Y = FMath::Cos(Angle), Z = FMath::Sin(Angle);
		const double Mask = Smooth((Row-JawStart)*.035)*Smooth((180.-Row)/28.);
		const double Lower = .5-.5*Z;
		return {Rest,
			(Up*(-Z*(10.+41.*Lower)) - Right*(24.*Y) - Out*(9.+7.*Lower))*Mask,
			(Out*(22.*Y)-Up*(23.*Y)-Right*(12.*Y*Y))*Mask,Y};
	}

	void AddFangs(FProcMeshSection& Section, FMaw& Jaw, int32 Count, bool bInner)
	{
		for (int32 Tooth = 0; Tooth < Count; ++Tooth)
		{
			const double Angle = (Tooth + (bInner ? .58 : .1) + .095 * FMath::Sin(7.4 * Tooth)) * UE_DOUBLE_TWO_PI / Count;
			const double Y = FMath::Cos(Angle), Z = FMath::Sin(Angle);
			const FVector Radial = (Right * Y + Up * (.82 * Z)).GetSafeNormal();
			const FVector Tangent = Out ^ Radial;
			const FVector Lip = Mantle(bInner ? 13.95 : 12.15, Angle).P;
			// Every vertex of a tooth follows the same root. Enamel stays rigid.
			const auto Root = BiteWeights(Lip,bInner ? 139.5 : 121.5,Angle);
			const double Long = Tooth % 4 == 1 ? 1.22 : .84 + .13 * FMath::Sin(4.71 * Tooth);
			const double Length = (bInner ? 25 : 44) * Long * (1 + .4 * FMath::Abs(Z));
			const double Width = (bInner ? 5.8 : 10.1) * FMath::Sqrt(Long);
			const FVector A = Lip + Radial * 11 - Out * 14;
			const FVector B = Lip + Out * (bInner ? 19 : 49) - Radial * 6;
			const FVector C = Lip + Out * (bInner ? 3 : 21) - Radial * Length + Tangent * (7 * FMath::Sin(Tooth * 2.7));
			Sweep(Section, 13, 10, [&](int32 I, double Around)
			{
				const double T = I / 12.;
				const FVector P = FMath::Lerp(FMath::Lerp(A, B, T), FMath::Lerp(B, C, T), T);
				const FVector Axis = FMath::Lerp(B - A, C - B, T).GetSafeNormal();
				const FVector Across = (Axis ^ Tangent).GetSafeNormal();
				const double Radius = Width * FMath::Pow(1.001 - T, .72) * (1 + .23 * Bell((T - .18) / .12));
				const FVector Enamel = FMath::Lerp(FVector(102, 52, 35), FVector(245, 219, 158), Smooth((T - .14) / .76));
				const FVector RGB = FMath::Lerp(Flesh, Enamel, Smooth((T - .12) / .22));
				const FVector Point = P + Radius * (Tangent * FMath::Cos(Around) + Across * (.81 * FMath::Sin(Around)));
				Jaw.Bind.Add({Point,Root.Draw,Root.Crook,Root.Side});
				return Vertex(Point,bInner ? RGB * .5 : RGB, 0., .24);
			}, true);
		}
	}

	// The front of each ridge fills first. A final tightening brightens its tip,
	// then the emptied sac pulls briefly below its resting contour.
	void Ripen(FProcMeshVertex& V, int32 Row, int32 Side, double Time, const int32 (&Shots)[3])
	{
		const int32 Index = Side < 34 ? 0 : Side < 47 ? 1 : 2;
		const double U = (PodSides[Index] - Side) / 5.35;
		const double W = (PodRow - Row) / 17.;
		const double R2 = U * U + W * W;
		if (R2 >= 1.) return;

		const int32 Shot = Shots[Index];
		const double SinceShot = Time - SeedLaunchTime(Shot);
		const double Front = Smooth((88 - Row) / 31.);
		// A spent outer sac refills faster than the initial full-back windup.
		const double Age = Shot < 3 ? Time - .034 * Index - .31 * Front :
			(SinceShot + .15 - .04 * Front) * 2.5;
		if (Age <= 0 || SinceShot >= .25) return;

		// Protect the smaller eyelids where the lateral ridges meet the brow.
		double Mask = 1.;
		if (Index != 1)
		{
			const FEye& E = Eye(Index == 0 ? 2 : 3);
			const FVector Delta = (V.Position - E.Center) / E.Radius;
			const double DistanceSq = FMath::Square(Delta | E.U) + FMath::Square((Delta | E.V) / .68)
				+ FMath::Square(Delta | E.N);
			Mask = Smooth((DistanceSq - 2.05) / 2.9);
		}
		const double Pressure = Smooth(Age / .25) * (1 - Smooth(SinceShot / .112));
		const double Ripe = Smooth(1 + SinceShot / .15);
		const double Recoil = Smooth(SinceShot / .068) * (1 - Smooth((SinceShot - .08) / .17));
		const double Shape = FMath::Square(1 - R2);
		const double Swell = Shape * Mask * (Pressure * (.76 + .24 * Ripe) - .12 * Recoil);
		const double Width = 26 + 12 * Smooth(2 * W);
		V.Position += (PodLift + FVector(-25 * W, Width * U, 16 * W)) * Swell;

		const double Blend = Mask * Smooth((1 - R2) * 2.2) * Pressure;
		const double Core = Smooth(1 - R2 * 2.45);
		const double Pulse = Bell((Age - .145) / .085);
		const double Veins = Bell((FMath::Abs(U) - .49 - .12 * FMath::Sin(5 * W - 3 * U)) / .125);
		const FVector Purple = FMath::Lerp(FVector(18, 2, 46), FVector(92, 6, 137), 1 - R2) * (1 - .51 * Veins)
			+ FVector(119, 51, 44) * (Core * Ripe + .44 * Pulse + .28 * Bell((R2 - .45) / .15));
		const FVector Color(V.Color.R, V.Color.G, V.Color.B);
		const double Glow = FMath::Lerp(V.UV1.X, .08 + .22 * Pulse + .45 * Core * Ripe, Blend);
		V = Vertex(V.Position, FMath::Lerp(Color, Purple, Blend), Glow, FMath::Lerp(V.UV1.Y, .17, Blend));
	}
}

void FEyeState::BeginAttempt()
{
	Charge = 0.f;
	Flinch = HitSide = 0.f;
	for (int32 I = UE_ARRAY_COUNT(Rank)-1; I > 0; --I)
		Swap(Rank[I],Rank[FMath::RandRange(0,I)]);
}

void BuildBody(UProceduralMeshComponent* Mesh, FEyeState& State, FMaw& Jaw)
{
	State.Pigments.Reset();
	FProcMeshSection Body, Eyes, Crest;
	Sweep(Body, 181, MantleSides, [](int32 I, double Angle)
	{
		const double T = I * .1;
		FSkin Skin = Mantle(T, Angle);
		if (T > 4 && T < 11.5)
		{
			for (int32 Index = 0; Index < 4; ++Index) Eye(Index).Sculpt(Skin);
		}
		return Vertex(Skin.P, Skin.Color, Skin.Glow, .32 - .11 * Smooth((T - 9) / 3));
	}, true, &Crest);
	// Split at an unmoving loop beyond the sockets and dorsal patch. Keep
	// the original seam normals so no highlight breaks when the jaw moves.
	FProcMeshSection MouthSection;
	constexpr int32 Base = JawStart*MantleSides;
	auto& Vertices = MouthSection.ProcVertexBuffer;
	Vertices.Append(Body.ProcVertexBuffer.GetData()+Base,JawRows*MantleSides);
	Body.ProcVertexBuffer.SetNum(Base+MantleSides);
	auto& Triangles = Body.ProcIndexBuffer;
	int32 Cut = 0;
	while (Cut<Triangles.Num() && Triangles[Cut]<Base) Cut+=3;
	for (int32 I=Cut; I<Triangles.Num(); ++I) MouthSection.ProcIndexBuffer.Add(Triangles[I]-Base);
	Triangles.SetNum(Cut);
	Jaw.Bind.Reset();
	for (int32 I=0; I<Vertices.Num(); ++I)
	{
		const FVector P = Vertices[I].Position;
		MouthSection.SectionLocalBox += P;
		Jaw.Bind.Add(BiteWeights(P,JawStart+I/MantleSides,UE_DOUBLE_TWO_PI*(I%MantleSides)/MantleSides));
	}
	AddFangs(MouthSection,Jaw,32,false);
	AddFangs(MouthSection,Jaw,38,true);
	Jaw.Positions.SetNumUninitialized(Vertices.Num());
	Jaw.Normals.SetNumUninitialized(Vertices.Num());
	for (int32 I=0; I<Vertices.Num(); ++I) Jaw.Normals[I] = Vertices[I].Normal;
	for (int32 Index = 0; Index < 4; ++Index) AddEye(Eyes, State, Index);
	Submit(Mesh, 0, Body);
	Submit(Mesh, 1, Eyes);
	Submit(Mesh, CrestSlot, Crest);
	Submit(Mesh, JawSlot, MouthSection);
}

void FMaw::Pose(UProceduralMeshComponent* Mesh, float Draw, float Crook, float Flinch, float HitSide, float Snarl)
{
	// Reverse the bite to drop the lower jaw and flare the corners. The
	// fixed outer loop and the roots of both rows of teeth share this pose.
	Draw = FMath::Lerp(Draw,-.8f,Snarl);
	Crook *= 1.f-Snarl;
	if (Draw==LastDraw && Crook==LastCrook && Flinch==LastFlinch &&
		(Flinch==0.f || HitSide==LastHitSide)) return;
	LastDraw = Draw;
	LastCrook = Crook;
	LastFlinch = Flinch;
	LastHitSide = HitSide;
	// Blend toward a clench on the struck cheek. Every vertex of a fang
	// uses the same lateral weight, even if its tip curves across the jaw.
	const double Squeeze = .6*Flinch;
	const double Bias = .4*Flinch*HitSide;
	const double Twist = -.48*HitSide-Crook;
	for (int32 I=0; I<Bind.Num(); ++I)
	{
		const auto& V = Bind[I];
		const double Pinch = Squeeze + Bias*V.Side;
		Positions[I] = V.Rest + V.Draw*(Draw+(1.-Draw)*Pinch) + V.Crook*(Crook+Twist*Pinch);
	}
	for (int32 I=MantleSides; I<(JawRows-1)*MantleSides; ++I)
	{
		const int32 Side = I%MantleSides;
		const FVector Across = Positions[Side==MantleSides-1 ? I+1-MantleSides : I+1]
			- Positions[Side==0 ? I+MantleSides-1 : I-1];
		Normals[I] = (Across ^ (Positions[I+MantleSides]-Positions[I-MantleSides])).GetSafeNormal();
	}
	Mesh->UpdateMeshSection(JawSlot,Positions,Normals,{}, {}, {});
}

FVector LipPoint(double T, double Angle)
{
	return Mantle(FMath::Clamp(T, 0., 18.), Angle).P;
}

FVector SeedSocket(int32 Index)
{
	const int32 Side = PodSides[SeedPod(Index)];
	return Mantle(PodRow * .1, UE_DOUBLE_TWO_PI * Side / MantleSides).P + PodLift;
}

void UpdatePods(UProceduralMeshComponent* Body, float Time, int32 ShotCount)
{
	const FProcMeshSection* Rest = Body->GetProcMeshSection(0);
	if (!Rest || !Body->GetProcMeshSection(CrestSlot)) return;

	const bool bActive = Time > 0.f && Time < PodsAtRest(ShotCount);
	int32 Shots[] = {0,1,2};
	for (int32 I = 3; I < ShotCount; ++I)
	{
		const int32 Pod = SeedPod(I);
		if (Time >= SeedLaunchTime(Shots[Pod]) + .25f) Shots[Pod] = I;
	}
	constexpr int32 Count = (LastRow - FirstRow + 1) * Stride;
	TArray<FVector> Positions, Normals;
	TArray<FVector2D> Surface;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	Positions.Reserve(Count);
	Normals.Reserve(Count);
	Surface.Reserve(Count);
	Colors.Reserve(Count);
	Tangents.Reserve(Count);
	for (int32 Row = FirstRow; Row <= LastRow; ++Row)
	{
		for (int32 Side = FirstSide; Side <= LastSide; ++Side)
		{
			FProcMeshVertex V = Rest->ProcVertexBuffer[Row * MantleSides + Side];
			if (bActive) Ripen(V, Row, Side, Time, Shots);
			Positions.Add(V.Position);
			Normals.Add(V.Normal);
			Surface.Add(V.UV1);
			Colors.Add(V.Color);
			Tangents.Add(V.Tangent);
		}
	}
	if (bActive)
	{
		for (int32 I = 1; I < LastRow - FirstRow; ++I)
		{
			for (int32 J = 1; J < Stride - 1; ++J)
			{
				const int32 K = I * Stride + J;
				const FVector Tangent = (Positions[K + 1] - Positions[K - 1]).GetSafeNormal();
				Normals[K] = (Tangent ^ (Positions[K + Stride] - Positions[K - Stride])).GetSafeNormal();
				Tangents[K] = FProcMeshTangent(Tangent, false);
			}
		}
	}
	Body->UpdateMeshSection(CrestSlot, Positions, Normals, {}, Surface, {}, {}, Colors, Tangents);
}

void UpdateEyes(UProceduralMeshComponent* Mesh, const FEyeState& Eyes, float Blink, float LookY, float LookZ)
{
	const FProcMeshSection* Section = Mesh->GetProcMeshSection(1);
	if (!Section || Section->ProcVertexBuffer.Num() != Eyes.Pigments.Num()) return;
	// The lids fold across the same cornea while the eye recedes slightly
	// into the struck socket. Keep the iris, glints and their pigment intact.
	double Closure[4];
	FVector Centers[4];
	for (int32 Index=0; Index<4; ++Index)
	{
		const FEye& E = Eye(Index);
		const double SideY = (Index & 1) ? -1. : 1.;
		const double Flinch = Eyes.Flinch*Saturate(.66+.48*SideY*Eyes.HitSide);
		Closure[Index] = Saturate(Blink + Eyes.Squint*(Index<2 ? .29 : .13) + Flinch);
		Centers[Index] = E.Center - E.N*(E.Radius*.085*Flinch);
	}
	const double Side[] = {FMath::Clamp(LookY,-1.f,1.f)*.26, FMath::Clamp(Eyes.SecondaryLook,-1.f,1.f)*.26};
	const double Lift = FMath::Clamp(LookZ, -1.f, 1.f) * .21;
	TArray<FVector> Positions, Normals;
	TArray<FColor> Colors;
	Colors.Reserve(Eyes.Pigments.Num());
	Positions.Reserve(Section->ProcVertexBuffer.Num());
	Normals.Reserve(Section->ProcVertexBuffer.Num());
	for (const FProcMeshVertex& V : Section->ProcVertexBuffer)
	{
		const int32 Index = int32(V.UV3.X);
		const FEye& E = Eye(Index);
		const auto& P = Eyes.Pigments[Colors.Num()];
		const double Amount = Smooth((4. * Eyes.Charge - Eyes.Rank[Index] - P.Threshold) / .3);
		Colors.Emplace(uint8(FMath::Lerp(double(P.Gold.R),double(P.Red.R),Amount)),
			uint8(FMath::Lerp(double(P.Gold.G),double(P.Red.G),Amount)),
			uint8(FMath::Lerp(double(P.Gold.B),double(P.Red.B),Amount)),255);
		const double X = V.UV0.X + Side[Index/2] * V.UV2.X;
		const double Y = V.UV0.Y * (1 - V.UV2.Y * Closure[Index]) + Lift * V.UV2.X;
		const double Depth = Cornea(X, Y) + V.UV3.Y;
		Positions.Add(Centers[Index] + E.Radius * (E.U * X + E.V * (.68 * Y) + E.N * Depth));
		Normals.Add((E.N + E.U * (.7 * X) + E.V * (.647 * Y)).GetSafeNormal());
	}
	Mesh->UpdateMeshSection(1, Positions, Normals, {}, Colors, {});
}
}
