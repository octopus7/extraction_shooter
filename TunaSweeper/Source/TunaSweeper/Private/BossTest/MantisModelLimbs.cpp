#include "MantisModelGeometry.h"

namespace MantisModel
{
void Limb(FSurface& Mesh, bool bLower, bool bArm, double Size)
{
	const bool bPointed = bLower && !bArm;
	const int32 Steps = bArm ? 30 : 20;
	Loft(Mesh, Steps, bArm ? 28 : 16, [=](double T, double A)
	{
		static const FVector Foreleg[] = {
			{-9, .14, 0}, {-2, .69, 1}, {14, .83, 5}, {35, .77, 9}, {56, .54, 11},
			{61, .47, 10}, {72, .37, 9}, {89, .19, 6}, {100, .023, 0}
		};
		static const FVector Joint[] = {
			{-13, .25, 0}, {-4, .76, 0}, {8, .93, 2}, {19, .75, 4}, {31, .97, 5},
			{57, 1., 6}, {76, .84, 5}, {86, .68, 4}, {96, .81, 1}, {108, .63, 0}, {114, .17, 0}
		};
		const FVector Shape = bPointed ? Profile(Foreleg, T) : Profile(Joint, T);
		const double C = FMath::Cos(A), S = FMath::Sin(A);
		const double Crest = Bell((S - .95) / .185);
		const double Flute = FMath::Cos(5. * A - .4 * T);
		const double V = T + .046 * C - .032 * Flute;
		const double Spur = Bell((V - .51) / .054);
		const double R = Shape.Y * Size * (1. + .061 * Flute + .17 * Crest + .148 * Spur);
		const FVector P(Shape.X + (bPointed ? 5. * Spur : 0.), R * C, Shape.Z + .96 * R * S);
		const double Grain = Sat(.44 + .27 * S + .29 * Crest + .13 * Flute);
		const double Boot = Ease(.555, .632, V);
		const double Collar = Bell((V - .311) / .039) + Bell((V - .726) / .036);
		const double Mark = bPointed ? Bell((V - .592) / .025) : Collar;
		const FVector Band = FMath::Lerp(Saffron, Ivory, Sat(.41 + .52 * Crest));
		FVector RGB = FMath::Lerp(Ink, bArm ? Jade : Indigo, Grain);
		if (bArm)
		{
			const double Flash = Crest * Ease(.24, .46, T) * Ease(.86, .65, T);
			RGB = FMath::Lerp(RGB, Mint, Flash * .6);
		}
		if (bPointed)
		{
			RGB = FMath::Lerp(RGB, FMath::Lerp(Coral, Gold, .17 + .71 * Crest), Boot);
		}
		RGB = FMath::Lerp(RGB, Band, Sat(Mark + .31 * Crest * Spur));
		return Skin(P, RGB, .09 * Mark);
	});
}

void Talon(FSurface& Mesh)
{
	// Two curved fingers and the palmar ridge share the same root. The hook
	// on the larger outside finger is the actual water contact at (85,0,-110).
	for (int32 Finger = 0; Finger < 2; ++Finger)
	{
		const bool bOuter = Finger == 0;
		const FCurve Claw = bOuter ? FCurve{{-33, 0, 12}, {114, 98, 36}, {85, 0, -110}} :
			FCurve{{-25, 0, -8}, {61, -83, -7}, {71, -18, -86}};
		Loft(Mesh, 31, 28, [&](double T, double A)
		{
			const FVector N = Claw.Direction(T);
			const FVector Across = (N ^ FVector::RightVector).GetSafeNormal();
			const FVector V = N ^ Across;
			const double C = FMath::Cos(A), S = FMath::Sin(A);
			const double Swell = .58 + .85 * Bell((T - .346) / .303);
			const double Frill = FMath::Cos(A * 3. + .76 * T);
			const double R = (bOuter ? 51. : 36.) * Swell * FMath::Pow(1.001 - T, .62) * (1. + .118 * Frill);
			const FVector P = Claw.At(T) + R * (Across * C + V * (.84 * S));
			const double Band = T + .139 * C - .049 * Frill;
			const double Enamel = Sat(Ease(.48, .72, Band) + .84 * Bell((Band - .225) / .042));
			const double Splinter = Bell((S - .17 - .37 * T) / .117);
			FVector RGB = FMath::Lerp(Tide, Lagoon, Sat(.43 + .29 * C + .27 * Frill));
			RGB = FMath::Lerp(RGB, FMath::Lerp(Saffron, Honey, Sat(.52 + .44 * Frill)), Sat(Enamel + Splinter));
			return Skin(P, RGB, .085 * Enamel, .28);
		});
	}
}
}
