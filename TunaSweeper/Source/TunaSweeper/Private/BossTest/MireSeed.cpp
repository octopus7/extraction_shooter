#include "MireSeed.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace MireSeed
{
namespace
{
	const FVector Plum(22, 1, 41);
	const FVector Berry(130, 5, 62);
	const FVector Pink(253, 34, 96);
	const FVector Peach(255, 161, 100);

	struct FAxis
	{
		FVector Along, Right, Up;

		explicit FAxis(const FVector& Direction)
		{
			Along = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			Right = (FVector::UpVector ^ Along).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			Up = Along ^ Right;
		}

		FVector Radial(double Angle) const
		{
			return Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
		}
	};

	// A seed and its splash each keep their own topology across volleys.
	// Scratch buffers are shared by all the visible shots in this draw.
	struct FSurface
	{
		TArray<FVector> Points, Normals;
		TArray<FProcMeshTangent> Tangents;
		TArray<FVector2D> Skin;
		TArray<FColor> Colors;
		TArray<int32> Indices;
		bool bBuild = false;

		void Begin(const FProcMeshSection* Existing)
		{
			bBuild = !Existing || Existing->ProcVertexBuffer.IsEmpty();
			Points.Reset(512);
			Normals.Reset(512);
			Tangents.Reset(512);
			Skin.Reset(512);
			Colors.Reset(512);
			Indices.Reset(bBuild ? 3072 : 0);
		}

		void Point(const FVector& P, const FVector& RGB, double Glow, double Roughness = .18)
		{
			const auto Byte = [](double C) { return uint8(FMath::Clamp(C + .5, 0., 255.)); };
			Points.Add(P);
			Colors.Emplace(Byte(RGB.X), Byte(RGB.Y), Byte(RGB.Z), 255);
			Skin.Emplace(Glow, Roughness);
		}

		// Closed, smooth rings with one vertex per pole. The same sweep handles
		// the taper of the seed and the small, stretched beads of liquid.
		template<typename FSample>
		void Sweep(const FAxis& Axis, int32 Rings, int32 Sides, FSample Sample)
		{
			const int32 Start = Points.Num();
			Sample(0, 0.);
			for (int32 I = 1; I <= Rings; ++I)
				for (int32 J = 0; J < Sides; ++J)
					Sample(I, J * UE_DOUBLE_TWO_PI / Sides);
			const int32 End = Points.Num();
			Sample(Rings + 1, 0.);
			Normals.Add(-Axis.Along);
			Tangents.Emplace(Axis.Right, false);
			for (int32 I = 0; I < Rings; ++I)
			{
				const int32 First = Start + 1 + I * Sides;
				for (int32 J = 0; J < Sides; ++J)
				{
					const int32 A = First + J, B = First + (J + 1) % Sides;
					const int32 Prev = First + (J + Sides - 1) % Sides;
					const FVector Around = (Points[B] - Points[Prev]).GetSafeNormal();
					const FVector Along = Points[I == Rings - 1 ? End : A + Sides] -
						Points[I == 0 ? Start : A - Sides];
					Normals.Add((Around ^ Along).GetSafeNormal());
					Tangents.Emplace(Around, false);
					if (!bBuild) continue;
					if (I == 0) Indices.Append({Start, A, B});
					if (I == Rings - 1) Indices.Append({End, B, A});
					else Indices.Append({A, A + Sides, B, B, A + Sides, B + Sides});
				}
			}
			Normals.Add(Axis.Along);
			Tangents.Emplace(Axis.Right, false);
		}

		void Submit(UProceduralMeshComponent* Mesh, int32 Slot) const
		{
			if (bBuild)
			{
				Mesh->CreateMeshSection(Slot, Points, Indices, Normals, {}, Skin, {}, {}, Colors, Tangents, false);
				Mesh->SetMaterial(Slot, LoadObject<UMaterialInterface>(nullptr,
					TEXT("/Game/Environment/Tentacle/M_AbyssSkin.M_AbyssSkin")));
			}
			else
			{
				Mesh->UpdateMeshSection(Slot, Points, Normals, {}, Skin, {}, {}, Colors, Tangents);
			}
		}
	};

	void Bead(FSurface& Surface, const FVector& Center, const FVector& Direction,
		double Radius, double Length, bool bHusk, double Glow)
	{
		const FAxis Axis(Direction);
		Surface.Sweep(Axis, 3, bHusk ? 4 : 7, [&](int32 Ring, double Angle)
		{
			const double T = Ring * .25;
			const double U = -FMath::Cos(UE_DOUBLE_PI * T);
			const double W = Radius * FMath::Sin(UE_DOUBLE_PI * T) * (1. + U * .42);
			const FVector P = Center + Axis.Along * (U * Length)
				+ Axis.Right * (W * FMath::Cos(Angle))
				+ Axis.Up * (W * FMath::Sin(Angle) * (bHusk ? .36 : 1.));
			const FVector Hue = bHusk ? FMath::Lerp(Plum, Pink, T * T) : FMath::Lerp(Berry, Peach, T * T);
			Surface.Point(P, Hue, Glow * (.3 + T), bHusk ? .29 : .15);
		});
	}

	void Flight(FSurface& Surface, const FShot& Shot, double Phase)
	{
		const FAxis Axis(Shot.Velocity);
		// The wet collar draws out into a filament behind the swollen fruit.
		static constexpr double Profile[][2] = {
			{-83, 0}, {-73, 2}, {-59, 3}, {-47, 6}, {-36, 10}, {-29, 14},
			{-22, 18}, {-15, 23}, {-8, 26}, {0, 27}, {8, 26}, {15, 23},
			{21, 18}, {25, 12}, {27, 6}, {28, 0}
		};
		const double Age = Shot.Life;
		const double Stretch = FMath::SmoothStep(0., .085, Age);
		const double Pulse = FMath::Sin(17. * Age + Phase);
		Surface.Sweep(Axis, UE_ARRAY_COUNT(Profile) - 2, 20, [&](int32 I, double Angle)
		{
			const double X = Profile[I][0];
			const double Tail = FMath::Max(0., (-X - 28.) / 55.);
			const double Vein = FMath::Square(FMath::Square(.5 + .5 *
				FMath::Cos(3. * Angle - 8. * Age + Phase + X * .062)));
			const double R = Profile[I][1] * (1. + .021 * Pulse + .038 * Vein);
			const FVector P = Shot.Position + Axis.Along * (X + Tail * 40. * (1. - Stretch)) +
				Axis.Radial(Angle) * R + Axis.Radial(Phase + 23. * Age - Tail * 5.) * (Tail * 5.);
			const double Nose = FMath::SmoothStep(18., 28., X);
			const double Collar = 1. - FMath::SmoothStep(0., 21., FMath::Abs(X + 25.));
			const double Glint = FMath::Exp(-FMath::Square((X - 9.) / 7.) - 6. * (1. - FMath::Sin(Angle + .42)));
			const double Light = FMath::Max3(Nose, Collar, Vein * .59);
			const FVector Hue = FMath::Lerp(FMath::Lerp(Plum, Pink, Light), Peach, FMath::Max(Glint, Nose * .75));
			Surface.Point(P, Hue, .095 + Light * .63 + Glint * 1.42 + Tail * .83);
		});
		for (int32 I = 0; I < 4; ++I)
		{
			const double T = FMath::Frac(Age * 5. + I * .25);
			const double Size = 4.3 - 3.9 * T * T;
			const FVector P = Shot.Position - Axis.Along * (32. + T * 66. * Stretch) +
				Axis.Radial(Phase + 2.4 * I + T) * (11. + 6. * T);
			Bead(Surface, P, Axis.Along, Size, Size * 1.75, false, 1.5 * (1. - T));
		}
	}

	void Burst(FSurface& Surface, const FShot& Shot, double Phase)
	{
		const double Time = Shot.Burst;
		const double T = Time / BurstSeconds;
		const FVector Recoil = -Shot.Velocity.GetSafeNormal();
		const FAxis Axis(FVector::UpVector + Recoil * .35);
		const double Flash = 1. - FMath::SmoothStep(0., .44, T);
		const double Core = FMath::Max(.002, 1. - FMath::SmoothStep(.16, .65, T));
		Surface.Sweep(Axis, 5, 20, [&](int32 I, double Angle)
		{
			const double A = I * UE_DOUBLE_PI / 6.;
			const double Flare = .92 + .16 * FMath::Cos(Angle * 6. + Phase);
			const double W = FMath::Sin(A) * (24. + 64. * T) * Flare;
			const FVector P = Shot.Position + (Axis.Radial(Angle) * W -
				Axis.Along * (FMath::Cos(A) * (6. + 16. * Flash))) * Core;
			Surface.Point(P, FMath::Lerp(Pink, Peach, Flash), .45 + 2.4 * Flash);
		});

		// The shell tumbles through a fan of faster liquid. Tie every arc to
		// the shot index so particles stay on the same path between frames.
		for (int32 I = 0; I < 17; ++I)
		{
			const double Angle = I * 2.39996 + Phase;
			const bool bHusk = I % 3 == 0;
			const double Variation = .5 + .5 * FMath::Sin(Angle * 4.3);
			const FVector Out = Axis.Radial(Angle);
			const FVector V = Out * (235. + 205. * Variation) + Recoil * 109.
				+ FVector::UpVector * (145. + 100. * FMath::Cos(Angle * 2.8));
			const FVector P = Shot.Position + Out * 12. + V * Time - FVector::UpVector * (610. * Time * Time);
			const FVector Direction = bHusk ? Axis.Radial(Angle + 23. * Time) + Axis.Along * FMath::Sin(Time * 36. + Angle)
				: V - FVector::UpVector * (1220. * Time);
			const double Fade = 1. - FMath::SmoothStep(.33 + .36 * Variation, 1., T);
			const double Size = (4.4 + 3.5 * Variation) * FMath::Max(.01, Fade);
			Bead(Surface, P, Direction, Size, Size * (bHusk ? 1.6 : 1.15 + 1.7 * Flash), bHusk,
				Fade * (bHusk ? .52 : 1.45));
		}
	}
}

void Draw(UProceduralMeshComponent* Mesh, TConstArrayView<FShot> Shots)
{
	FSurface Surface;
	TArray<int32, TInlineAllocator<3>> Visible;
	for (int32 I = 0; I < Shots.Num(); ++I)
	{
		const FShot& Shot = Shots[I];
		if (Shot.Life < 0.f || Shot.Burst >= BurstSeconds) continue;
		const bool bBurst = Shot.Burst >= 0.f;
		const int32 Slot = 2 * I + int32(bBurst);
		Surface.Begin(Mesh->GetProcMeshSection(Slot));
		if (bBurst) Burst(Surface, Shot, I * 2.4);
		else Flight(Surface, Shot, I * 2.4);
		Surface.Submit(Mesh, Slot);
		Visible.Add(Slot);
	}
	for (int32 Slot = 0; Slot < Mesh->GetNumSections(); ++Slot)
	{
		const bool bShow = Visible.Contains(Slot);
		if (Mesh->IsMeshSectionVisible(Slot) != bShow) Mesh->SetMeshSectionVisible(Slot, bShow);
	}
	Mesh->SetVisibility(!Visible.IsEmpty());
}
}
