#include "MantisModelGeometry.h"

namespace MantisModel
{
void Clam(FSurface& Mesh, bool bLid)
{
	// From the crown, over the enamel edge, then back along the concave
	// nacre. All the flutes radiate from the hinge instead of the pole.
	Loft(Mesh, 72, 176, [=](double T, double A)
	{
		const bool bOutside = T <= .5;
		const double Phi = .002 + T * (Pi - .004);
		const double R = FMath::Sin(Phi);
		const double H = FMath::Abs(FMath::Cos(Phi));
		const double X = R * FMath::Cos(A), Y = -R * FMath::Sin(A);
		const double Front = Ease(-.94, -.15, X);
		const double FanAngle = FMath::Atan2(Y, 1.064 + X);
		const double Phase = 29. * FanAngle + .25 * FMath::Sin(6. * FanAngle);
		const double Wave = FMath::Cos(Phase);
		const double Flute = .5 + .5 * Wave;
		const double Groove = Bell((1. + Wave) / .29);
		const double Rib = (.61 * Wave - .39 * Groove) * Front;
		const double Growth = FMath::Sin(41. * X + 17. * Y * Y + 1.3 * Wave);
		const double Surge = FMath::Sin(5. * Phase + .29 * Growth);
		const double Edge = Bell((T - .5) / .083);
		const double Flare = (bOutside ? 1. : .89 + .11 * Edge) + .041 * Rib + .021 * Edge;
		const double Width = (181. + 22. * X - 12. * X * X) * Flare;
		const double Depth = bOutside ? (bLid ? 146. : 132.) : (bLid ? 112. : 98.);
		const double Z = H * (Depth + 16. * Rib + 1.6 * Surge + Growth) * (1. - .068 * X)
			+ 4.8 * Edge * FMath::Abs(2. * T - 1.) + .9;
		const FVector P(X * Flare * 177., Y * Width, Z);
		const double Band = T + .006 * Wave + .002 * Growth;
		const double Streak = Bell((Wave - .44) / .23) * Ease(-.34, .17, FMath::Sin(Phase));
		const double Luster = Front * (.23 * Surge + .19 * Growth + .58 * Streak);
		FVector RGB;
		double Glow;
		if (bOutside)
		{
			const FVector Wine = bLid ? FVector(62, 1, 9) : FVector(33, 1, 12);
			const FVector Fire = bLid ? FVector(255, 18, 3) : FVector(157, 6, 8);
			const double Flush = Sat(.48 + .71 * Rib + .19 * Luster - .47 * Y * Y - .32 * Edge);
			RGB = FMath::Lerp(Wine, Fire, Flush);
			RGB = FMath::Lerp(RGB, Saffron, Front * Sat(Flute * Flute * .53 + .21 * Luster) * (1. - Y * Y));
			RGB = FMath::Lerp(RGB, Honey, .43 * Streak * Front * Ease(.43, .29, T));
			// A broad warm ivory stripe tucks into a dark line where the two valves meet.
			const double Stripe = Ease(.416, .431, Band);
			RGB = FMath::Lerp(RGB, FMath::Lerp(Saffron, Ivory, .55 + .42 * Rib + .22 * Luster), Stripe);
			RGB = FMath::Lerp(RGB, Wine * .47, Ease(.473, .499, T));
			Glow = .065 + .11 * Stripe + .09 * Streak;
		}
		else
		{
			// Keep the reflected gold inside the bowl. A dark umber band
			// separates the bright pearl from the pale enamel at combat scale.
			const double Radiance = Ease(.64, .94, T);
			const double Fibres = (.064 * Surge + .23 * Wave + .072 * Growth) * (.31 + .69 * Front);
			const FVector Nacre = FMath::Lerp(FVector(37, 2, 8), FVector(185, 47, 11), Sat(.37 + Fibres + .31 * Radiance));
			const double Reflection = Radiance * (.37 + .27 * Flute);
			RGB = FMath::Lerp(Nacre, FVector(255, 111, 19), Reflection);
			RGB = FMath::Lerp(RGB, FVector(255, 195, 102), Ease(.584, .536, T));
			RGB = FMath::Lerp(RGB, FVector(97, 20, 12), Ease(.53, .5, T));
			Glow = .046 + .35 * Reflection;
		}
		return Skin(P, RGB, Glow, .30 - .044 * Flute);
	});
	if (!bLid)
	{
		// The lower valve carries the hinge ligament. Its tapered base hides
		// the wrist joint even when the opposite valve is fully lifted.
		const FCurve Ligament{{-263, 98, 65}, {-171, 45, 46}, {-146, 0, 10}};
		Loft(Mesh, 23, 32, [&](double T, double A)
		{
			const FVector N = Ligament.Direction(T);
			const FVector U = (FVector::UpVector ^ N).GetSafeNormal();
			const FVector V = N ^ U;
			const double Wave = FMath::Sin(19. * T + .62 * FMath::Cos(4. * A));
			const double R = (32. + 11. * Bell((T - .48) / .23) - 23. * T * T) * (1. + .11 * Wave);
			const FVector P = Ligament.At(T) + R * (U * FMath::Cos(A) + V * (.73 * FMath::Sin(A)));
			FVector RGB = FMath::Lerp(FVector(42, 4, 9), FVector(121, 29, 15), .46 + .38 * Wave);
			RGB = FMath::Lerp(RGB, Gold, Bell((T - .27) / .047));
			return Skin(P, RGB);
		});
	}
}

void Gem(FSurface& Mesh)
{
	Loft(Mesh, 44, 72, [](double T, double A)
	{
		const double Latitude = (Pi - .003) * (T - .5);
		const double X = FMath::Cos(Latitude) * FMath::Cos(A);
		const double Y = FMath::Cos(Latitude) * FMath::Sin(A);
		const double Z = FMath::Sin(Latitude);
		const double Warm = .5 + .5 * FMath::Sin(5. * X + 2. * FMath::Sin(A * 2.) + 3. * Z);
		const double Top = Sat(.56 * X + .84 * Z);
		const double Halo = Bell((Top - .15) / .17);
		const double Glint = Sat(1.65 * Bell((X - .24) / .26) * Bell((Y - .23) / .28)
			+ 1.85 * Bell((X - .58) / .088) * Bell((Y - .36) / .09)) * Ease(.49, .77, Z);
		const FVector Amber = FMath::Lerp(FVector(240, 45, 0), FVector(255, 146, 1), .19 + .62 * Top + .18 * Warm);
		const FVector RGB = FMath::Lerp(Amber, FVector(255, 253, 186), Sat(.18 * Halo + Glint));
		return Skin(FVector(X, Y, Z) * 70., RGB, 1.19 + .89 * Top + .47 * Halo + 3. * Glint, .135);
	});
}

void Fan(FSurface& Mesh)
{
	for (int32 I = -2; I <= 2; ++I)
	{
		const double Splay = .512 * I;
		const double Pitch = .45 - .066 * FMath::Abs(I);
		const double Length = 314. - 28. * FMath::Abs(I);
		const FVector Shaft(-FMath::Cos(Splay) * FMath::Cos(Pitch), FMath::Sin(Splay) * FMath::Cos(Pitch), FMath::Sin(Pitch));
		const FVector Across(-FMath::Sin(Splay), -FMath::Cos(Splay), 0);
		const FVector Above = Shaft ^ Across;
		// Five overlapping cupped swimmerets, with tips that roll back
		// over a broad cobalt-and-gold band.
		Loft(Mesh, 45, 48, [&](double T, double Angle)
		{
			const double ArcAngle = Angle + .27 * FMath::Sin(2. * Angle);
			const double U = FMath::Cos(ArcAngle), V = FMath::Sin(ArcAngle);
			const double Arc = FMath::Sin(Pi * .997 * T);
			const double Shoulder = FMath::Sqrt(FMath::Max(.0001, 1. - FMath::Square(Sat((T - .703) / .298))));
			const double Width = (26. + 52. * Ease(0., .73, T)) * Shoulder;
			const double Vein = Bell(U / .105);
			const double Folds = FMath::Cos(7. * U + .38 * I);
			const double Height = (9. + 11. * Arc + 6. * Vein + 2. * Folds) * Shoulder;
			const FVector P = Shaft * (T * Length) + Across * (Width * U) +
				Above * (Height * V + 12. * Arc * U * U - 21. * Arc + 20. * (T * T));
			const double Tip = T + .175 * U * U + .008 * Folds;
			const double Ring = FMath::Sqrt(FMath::Square((T - .646) / .152)
				+ FMath::Square(U / (.331 - .13 * (T - .63))));
			const double Iris = Ease(1.17, .89, Ring);
			const double Teal = Sat(.33 + .80 * T + .14 * Folds + .14 * V);
			FVector RGB = FMath::Lerp(Tide, Lagoon, Teal);
			RGB = FMath::Lerp(RGB, Indigo + FVector(8, 1, 25) * Folds, Ease(.63, .81, Tip));
			RGB = FMath::Lerp(RGB, Honey, Sat(Iris + Vein * .62 * Ease(.94, .54, T)));
			RGB = FMath::Lerp(RGB, Indigo, Ease(.81, .54, Ring));
			RGB = FMath::Lerp(RGB, Lagoon, Ease(.39, .12, Ring));
			RGB = FMath::Lerp(RGB, FMath::Lerp(Saffron, Honey, Sat(V)), Ease(.921, .976, Tip));
			RGB = FMath::Lerp(RGB, Ink, Ease(.089, .009, FMath::Abs(V)) * .65);
			return Skin(P, RGB, .1 * Iris + .047 * Teal, .32);
		});
	}
}
}
