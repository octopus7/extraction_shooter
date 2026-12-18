#include "MireSeed.h"

#include "MireSurface.h"

namespace MireSeed
{
namespace
{
	const FVector Plum(22, 1, 41);
	const FVector Berry(130, 5, 62);
	const FVector Pink(253, 34, 96);
	const FVector Peach(255, 161, 100);

	using MireSurface::FAxis;
	using MireSurface::FSurface;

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
		const double Stretch = Shot.DropAge < 0.f ? FMath::SmoothStep(0., .085, Age)
			: .26 * FMath::SmoothStep(0., .24, double(Shot.DropAge));
		const double Squash = Shot.DropAge < 0.f ? 0. : FMath::Exp(-Shot.DropAge * 19.);
		const double Pulse = FMath::Sin(17. * Age + Phase);
		Surface.Sweep(Axis, UE_ARRAY_COUNT(Profile) - 2, 20, [&](int32 I, double Angle)
		{
			const double X = Profile[I][0];
			const double Tail = FMath::Max(0., (-X - 28.) / 55.);
			const double Vein = FMath::Square(FMath::Square(.5 + .5 *
				FMath::Cos(3. * Angle - 8. * Age + Phase + X * .062)));
			const double R = Profile[I][1] * (1. + .021 * Pulse + .038 * Vein + .19 * Squash);
			const FVector P = Shot.Position + Axis.Along * ((X + Tail * 40. * (1. - Stretch)) * (1. - .30 * Squash)) +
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

	void Roll(FSurface& Surface, const FShot& Shot, double Phase)
	{
		const FVector Forward = Shot.Velocity.GetSafeNormal2D();
		const FAxis Axle(FVector::UpVector ^ Forward);
		const double Squash = FMath::Exp(-Shot.SurfaceAge * 15.) * FMath::Cos(Shot.SurfaceAge * 34.);
		const double Spin = Phase + Shot.RollDistance / 28.;
		// The raised, pale seam turns with the travelled distance. The contact
		// edge stays in the water as the fruit compresses and springs back.
		Surface.Sweep(Axle, 13, 20, [&](int32 I, double Angle)
		{
			const double T = I * UE_DOUBLE_PI / 14.;
			const double U = -FMath::Cos(T);
			const double V = FMath::Sin(T);
			const double Seam = FMath::Exp(-5. * (1. - FMath::Cos(2. * Angle + 3.7 * U))) * V;
			const double Flute = FMath::Cos(Angle * 5. - U * 4.) * V;
			const double Radius = 29. + 3.6 * Seam + 1.5 * Flute;
			FVector Offset = (Axle.Along * (.91 * U) + Axle.Radial(Angle + Spin) * V) * Radius;
			Offset *= 1. + .13 * Squash;
			Offset.Z = Offset.Z * (1. - .36 * Squash) - 6. * Squash;
			const FVector Hue = FMath::Lerp(Plum, Pink, .51 + .36 * Flute + .1 * Offset.Z / Radius);
			Surface.Point(Shot.Position + Offset, FMath::Lerp(Hue, Peach, Seam), .11 + 1.15 * Seam, .14);
		});
		// A low, forked wake makes the lateral path visible between splashes.
		for (int32 Side : {-1, 1})
		{
			for (int32 I = 0; I < 5; ++I)
			{
				const double T = FMath::Frac(Shot.Life * 3. + I * .2);
				const double Length = FMath::Min(Shot.SurfaceAge * Shot.Velocity.Size(), T * 112.);
				const double Size = (1. - T) * 4.8 + .4;
				const FVector Position = Shot.Position - Forward * Length + Axle.Along * (Side * (18. + 19. * T))
					- FVector::UpVector * (19. - 12. * FMath::Sin(T * UE_DOUBLE_PI));
				Bead(Surface, Position, Forward, Size, 3.1 * Size, false, 1.65 * (1. - T));
			}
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
	TArray<int32, TInlineAllocator<8>> Visible;
	for (int32 I = 0; I < Shots.Num(); ++I)
	{
		const FShot& Shot = Shots[I];
		if (Shot.Life < 0.f || Shot.Burst >= BurstSeconds) continue;
		const bool bBurst = Shot.Burst >= 0.f;
		const bool bRolling = !bBurst && Shot.SurfaceAge >= 0.f;
		// A cached section has fixed topology. Keep its role across HP tiers.
		const int32 Slot = 3 * I + (bRolling ? 2 : int32(bBurst));
		Surface.Begin(Mesh->GetProcMeshSection(Slot));
		if (bBurst) Burst(Surface, Shot, I * 2.4);
		else if (bRolling) Roll(Surface, Shot, I * 2.4);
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
