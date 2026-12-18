#include "TentacleArm.h"

#include "Materials/MaterialInterface.h"

namespace TentacleArm
{
namespace
{
	constexpr double Length = 730.;

	// Angle measured from the ventral seam. Concentrate vertices around the
	// thin, scalloped lateral membrane and the base of the dorsal ridge.
	constexpr double Angles[] = {
		0., .265, .53, .795, 1.06, 1.18, 1.29, 1.37, 1.44, 1.56,
		1.78, 2.01, 2.20, 2.40, 2.59, UE_DOUBLE_PI - .36, UE_DOUBLE_PI - .18, UE_DOUBLE_PI
	};
	constexpr int32 Sides = 2 * (UE_ARRAY_COUNT(Angles) - 1);
	constexpr int32 PatchWidth = 4;
	constexpr int32 Ridge = (Sides - PatchWidth) / 2;

	double Radius(double T)
	{
		return (5. + (1. - T) * (95. - 80. * T * (1. - T))) *
			FMath::Sqrt(FMath::Min(1., (1. - T) / .065));
	}

	double Bell(double X)
	{
		return FMath::Exp(-X * X);
	}

	FColor Pigment(const FVector& RGB)
	{
		const auto Channel = [](double Value) { return uint8(FMath::Clamp(Value + .5, 0., 255.)); };
		return FColor(Channel(RGB.X), Channel(RGB.Y), Channel(RGB.Z));
	}

	struct FSculpt
	{
		FProcMeshSection Section;
		double Phase;

		explicit FSculpt(int32 Seed) : Phase(Seed * 2.39996)
		{
			Section.ProcVertexBuffer.Reserve(7200);
			Section.ProcIndexBuffer.Reserve(43200);
		}

		uint32 Point(const FVector& P, FColor Color, double Roughness, double Light = 0.)
		{
			const uint32 Index = Section.ProcVertexBuffer.Num();
			FProcMeshVertex& V = Section.ProcVertexBuffer.AddDefaulted_GetRef();
			V.Position = P;
			V.Normal = FVector::ZeroVector;
			V.Color = Color;
			V.UV1 = FVector2D(Light, Roughness);
			Section.SectionLocalBox += P;
			return Index;
		}

		void Face(uint32 A, uint32 B, uint32 C)
		{
			auto& V = Section.ProcVertexBuffer;
			// ProceduralMeshComponent front faces are clockwise. Unit face
			// normals preserve the rounded edges beside the much larger quads.
			const FVector N = ((V[C].Position - V[A].Position) ^ (V[B].Position - V[A].Position)).GetSafeNormal();
			V[A].Normal += N;
			V[B].Normal += N;
			V[C].Normal += N;
			Section.ProcIndexBuffer.Append({A, B, C});
		}

		void Quad(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			Face(A, B, C);
			Face(A, C, D);
		}

		// The two rows of cups, fins and spines all grow from the same skin.
		// Each longitudinal patch shares the previous patch's entire last ring.
		uint32 Grid[PatchWidth + 1][Sides + 1];

		uint32 Skin(double T, int32 Side, double Row)
		{
			const double Sign = Side <= Sides / 2 ? 1. : -1.;
			const double A = Angles[FMath::Min(Side, Sides - Side)];
			const double R = Radius(T);
			const double Wave = Row * UE_DOUBLE_TWO_PI + Sign * .6 + Phase;
			const double Sinus = FMath::Sin(Phase + 21. * T + A * 3.) * Sign;
			const double Swell = FMath::Sin(Wave - A * 2.7);
			const double Web = Bell((A - 1.37) / .089) * FMath::SmoothStep(.01, .22, T)
				* (1. - FMath::SmoothStep(.76, .98, T));
			const double Tendon = Bell((A - 2.18 - .09 * Sinus) / .28);
			const double Muscle = 1. + .042 * Swell + .058 * Tendon + .023 * Sinus;
			const double W = R * (FMath::Sin(A) * Muscle + Web * (.245 + .09 * FMath::Sin(Wave)));
			const double Z = R * (-.87 * FMath::Cos(A) * Muscle + Web * .06 * FMath::Cos(Wave));

			const double PigmentWave = FMath::Sin(3. * Wave + 9. * A) * FMath::Sin(Wave - 7. * A);
			FVector Color = FMath::Lerp(FVector(9, 5, 23), FVector(4, 38, 49),
				.42 + .22 * Sinus + .21 * Swell + .14 * PigmentWave);
			Color = FMath::Lerp(Color, FVector(10, 81, 85), Tendon * (.47 + .33 * Swell));
			Color = FMath::Lerp(Color, FVector(47, 27, 75), Web * .72);
			const double Flesh = 1. - FMath::SmoothStep(.96, 1.25, A);
			const FVector Underside = FMath::Lerp(FVector(54, 6, 21), FVector(154, 35, 44),
				.42 + .20 * Swell + .25 * Bell((A - 1.) / .21));
			Color = FMath::Lerp(Color, Underside, Flesh * FMath::SmoothStep(0., .12, T));
			// Broken chains of luminous pits under the crest. Their spacing
			// follows the muscle rhythm as the arm narrows.
			const double Spot = Bell((A - 2.16 - .16 * Sinus) / .145) *
				Bell((FMath::Sin(UE_DOUBLE_PI * Row + .4 * Sign + .24 * Sinus)) / .39)
				* FMath::SmoothStep(.03, .20, T);
			Color = FMath::Lerp(Color, FVector(23, 201, 151), Spot);
			return Point(FVector(T * Length, Sign * W, Z), Pigment(Color), .34 - .05 * Tendon, 1.95 * Spot);
		}

		struct FProfile
		{
			double Width;
			double Height;
			FColor Color;
		};

		// Replace a rectangular part of the skin with nested rings, using its
		// exact outer perimeter. This keeps the sockets watertight during bends.
		void Organ(int32 Side, int32 Steps, double Start, double End, double Row)
		{
			const bool bSpine = Side == Ridge;
			const double T = .5 * (Start + End);
			const double R = Radius(T);
			const double Half = .5 * (End - Start) * Length;
			const double Sign = Side == 0 ? 1. : -1.;
			const double Lean = FMath::Sin(Phase + Row * 1.51 + Sign);
			const double Rise = (.72 + .18 * Lean) * (1. - FMath::SmoothStep(.65, .97, T));
			const double Center = bSpine ? UE_DOUBLE_PI : .53 * Sign;
			const FVector Out(0., FMath::Sin(Center), -FMath::Cos(Center));
			const FVector Across(0., -Out.Z, Out.Y);
			const FVector Base(T * Length, R * Out.Y, R * Out.Z * .87);
			const FVector Tip = bSpine ?
				Base + FVector(.78, .14 * Lean, Rise) * R :
				Base + Out * (R * .023);

			const FProfile Cup[] = {
				{.95, .008, FColor(126, 22, 37)}, {.79, .13, FColor(156, 33, 43)},
				{.86, .245, FColor(216, 79, 78)}, {.82, .313, FColor(250, 140, 116)},
				{.68, .358, FColor(253, 174, 141)}, {.52, .324, FColor(227, 92, 88)},
				{.445, .245, FColor(100, 14, 31)}, {.35, .128, FColor(23, 3, 14)}
			};
			const FProfile Spine[] = {
				{.91, .06, FColor(6, 31, 42)}, {.68, .22, FColor(13, 65, 72)},
				{.45, .51, FColor(27, 86, 85)}, {.19, .81, FColor(84, 138, 111)}
			};
			const TConstArrayView<FProfile> Profile = bSpine ? MakeConstArrayView(Spine) : MakeConstArrayView(Cup);
			const int32 Count = 2 * (Steps + PatchWidth);
			uint32 Loop[PatchWidth * 4];
			for (int32 I = 0; I < Steps; ++I)
			{
				Loop[I] = Grid[I][Side];
				Loop[Steps + PatchWidth + I] = Grid[Steps - I][Side + PatchWidth];
			}
			for (int32 J = 0; J < PatchWidth; ++J)
			{
				Loop[Steps + J] = Grid[Steps][Side + J];
				Loop[2 * Steps + PatchWidth + J] = Grid[0][Side + PatchWidth - J];
			}
			for (const FProfile& Band : Profile)
			{
				const uint32 First = Section.ProcVertexBuffer.Num();
				for (int32 I = 0; I < Count; ++I)
				{
					const double A = UE_DOUBLE_TWO_PI * (I - .5 * Steps) / Count - UE_DOUBLE_PI * .5;
					const double U = Band.Width * FMath::Cos(A);
					const double V = Band.Width * FMath::Sin(A);
					FVector P;
					if (bSpine)
					{
						const double H = Band.Height;
						P = FMath::Lerp(Base, Tip, H) +
							FVector(Half * U - .48 * R * H * (1 - H), -.325 * R * V, .045 * R * U);
					}
					else
					{
						// A broad saddle anchors the cup. The lip crests above
						// it, then turns back and down into a dark hollow.
						const double H = Band.Height;
						P = Base + FVector::ForwardVector * (Half * (U + .085 * H * Lean))
							+ Across * (R * .48 * V)
							+ Out * (R * (H - .113 * V * V - .052 * U * (1. - H)));
					}
					Point(P, Band.Color, bSpine ? .30 : .225);
				}
				for (int32 I = 0; I < Count; ++I)
				{
					const int32 Next = (I + 1) % Count;
					Quad(Loop[I], Loop[Next], First + Next, First + I);
				}
				for (int32 I = 0; I < Count; ++I)
				{
					Loop[I] = First + I;
				}
			}
			const uint32 Pole = Point(Tip, bSpine ? FColor(141, 187, 143) : FColor(5, 1, 8), .25);
			for (int32 I = 0; I < Count; ++I)
			{
				Face(Loop[I], Loop[(I + 1) % Count], Pole);
			}
		}

		void Segment(double Start, double End, int32 Row, int32 Steps, bool bCups, bool bSpine)
		{
			for (int32 I = 1; I <= Steps; ++I)
			{
				const double Fraction = double(I) / Steps;
				const double T = FMath::Lerp(Start, End, Fraction);
				for (int32 J = 0; J < Sides; ++J)
				{
					const bool bInsideCup = bCups && ((J > 0 && J < PatchWidth) || J > Sides - PatchWidth);
					const bool bInsideSpine = bSpine && J > Ridge && J < Ridge + PatchWidth;
					if (I == Steps || !(bInsideCup || bInsideSpine))
					{
						Grid[I][J] = Skin(T, J, Row + Fraction);
					}
				}
				Grid[I][Sides] = Grid[I][0];
				for (int32 J = 0; J < Sides; ++J)
				{
					if ((bCups && (J < PatchWidth || J >= Sides - PatchWidth)) ||
						(bSpine && J >= Ridge && J < Ridge + PatchWidth))
					{
						continue;
					}
					Quad(Grid[I - 1][J], Grid[I][J], Grid[I][J + 1], Grid[I - 1][J + 1]);
				}
			}
			if (bCups)
			{
				Organ(0, Steps, Start, End, Row);
				Organ(Sides - PatchWidth, Steps, Start, End, Row);
			}
			if (bSpine)
			{
				Organ(Ridge, Steps, Start, End, Row);
			}
			FMemory::Memcpy(Grid[0], Grid[Steps], sizeof(Grid[0]));
		}

		void Sculpt()
		{
			for (int32 J = 0; J < Sides; ++J)
			{
				Grid[0][J] = Skin(0., J, -1.);
			}
			Grid[0][Sides] = Grid[0][0];
			const uint32 Root = Point(FVector::ZeroVector, FColor(6, 13, 23), .34);
			for (int32 J = 0; J < Sides; ++J)
			{
				Face(Grid[0][J], Grid[0][J + 1], Root);
			}

			double T = .095;
			Segment(0., T, -1, 4, false, false);
			int32 Row = 0;
			while (T < .925)
			{
				// Scale the pitch with the local girth so both rows keep their
				// spacing all the way down to the slender gripping tip.
				const double Next = T + 1.04 * Radius(T + .49 * Radius(T) / Length) / Length;
				Segment(T, Next, Row++, T < .67 ? 4 : 2, true, T < .78);
				T = Next;
			}
			Segment(T, .979, Row++, 4, false, false);
			Segment(.979, .998, Row, 4, false, false);
			const uint32 Tip = Point(FVector(Length, 0., 0.), FColor(24, 84, 75), .28);
			for (int32 J = 0; J < Sides; ++J)
			{
				Face(Grid[0][J + 1], Grid[0][J], Tip);
			}
		}
	};
}

void FRig::Build(UProceduralMeshComponent* Mesh, int32 Seed)
{
	FSculpt Arm(Seed);
	Arm.Sculpt();
	Bindings.Reset(Arm.Section.ProcVertexBuffer.Num());
	for (FProcMeshVertex& V : Arm.Section.ProcVertexBuffer)
	{
		V.Normal.Normalize();
		FVector Bitangent;
		V.Normal.FindBestAxisVectors(V.Tangent.TangentX, Bitangent);
		const double Along = V.Position.X * (FrameCount - 1) / Length;
		const int32 Joint = FMath::Clamp(FMath::FloorToInt32(Along), 0, FrameCount - 2);
		Bindings.Add({float(Along - Joint), float(V.Position.Y), float(V.Position.Z),
			FVector3f(V.Normal), FVector3f(V.Tangent.TangentX), Joint});
	}
	ResetMotionHistory();
	Positions.SetNumUninitialized(Bindings.Num());
	PreviousPositions.SetNumUninitialized(Bindings.Num());
	PreviousOffsetXY.SetNumUninitialized(Bindings.Num());
	PreviousOffsetZ.SetNumUninitialized(Bindings.Num());
	Normals.SetNumUninitialized(Bindings.Num());
	Tangents.SetNum(Bindings.Num());
	Mesh->SetProcMeshSection(0, Arm.Section);
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_AbyssArm.M_AbyssArm")));
}

void FRig::Pose(UProceduralMeshComponent* Mesh, TConstArrayView<FTransform> Frames, uint64 FrameNumber)
{
	check(Frames.Num() == FrameCount);
	// Multiple poses in one game frame share the same last rendered pose.
	if (LastPoseFrame != FrameNumber)
	{
		bHasPreviousPose = LastPoseFrame != MAX_uint64 && LastPoseFrame + 1 == FrameNumber;
		Swap(Positions, PreviousPositions);
		LastPoseFrame = FrameNumber;
	}
	// Continuous weights keep the edges of the tiny distal cups smooth even
	// when the strike stretches the curve far beyond its resting length.
	struct FJoint
	{
		FVector3f Origin, X, Y, Z;

		FVector3f Rotate(const FVector3f& V) const
		{
			return X * V.X + Y * V.Y + Z * V.Z;
		}
	};
	FJoint Palette[FrameCount];
	for (int32 I = 0; I < FrameCount; ++I)
	{
		const FQuat Q = Frames[I].GetRotation();
		Palette[I] = {FVector3f(Frames[I].GetLocation()),
			FVector3f(Q.GetAxisX()), FVector3f(Q.GetAxisY()), FVector3f(Q.GetAxisZ())};
	}
	for (int32 I = 0; I < Bindings.Num(); ++I)
	{
		const FBinding& V = Bindings[I];
		const FJoint& A = Palette[V.Joint];
		const FJoint& B = Palette[V.Joint + 1];
		const FJoint Frame = {FMath::Lerp(A.Origin, B.Origin, V.Weight),
			FMath::Lerp(A.X, B.X, V.Weight), FMath::Lerp(A.Y, B.Y, V.Weight), FMath::Lerp(A.Z, B.Z, V.Weight)};
		Positions[I] = FVector(Frame.Origin + Frame.Y * V.Across + Frame.Z * V.Height);
		// M_AbyssArm applies this local offset only on the previous-frame WPO path.
		// Component movement is already accounted for by the previous transform.
		const FVector Offset = bHasPreviousPose ? PreviousPositions[I] - Positions[I] : FVector::ZeroVector;
		PreviousOffsetXY[I] = FVector2D(Offset.X, Offset.Y);
		PreviousOffsetZ[I] = FVector2D(Offset.Z, 0.);
		Normals[I] = FVector(Frame.Rotate(V.Normal));
		Tangents[I].TangentX = FVector(Frame.Rotate(V.Tangent));
	}
	Mesh->UpdateMeshSection(0, Positions, Normals, {}, {}, PreviousOffsetXY, PreviousOffsetZ, {}, Tangents);
}
}
