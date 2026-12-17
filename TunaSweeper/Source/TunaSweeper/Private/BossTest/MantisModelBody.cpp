#include "MantisModelGeometry.h"

namespace MantisModel
{
namespace
{
	// One continuous abdomen underneath the sliding shields. At each 50 cm
	// station the three numbers are half-width, half-depth and spine height.
	FVector Belly(double X)
	{
		static const FVector Sections[] = {
			{.5, .5, 156}, {98, 97, 150}, {143, 128, 157}, {171, 144, 169},
			{191, 156, 179}, {201, 164, 188}, {207, 169, 195}, {210, 171, 201},
			{208, 172, 204}, {198, 166, 207}, {182, 150, 211}, {148, 129, 215},
			{104, 96, 220}, {.5, .5, 237}
		};
		return Profile(Sections, (X + 350.) / 650.);
	}

	double RoundCorner(double V)
	{
		return V * (1.47 - .47 * V * V);
	}

	void Shield(FSurface& Mesh, int32 Index, double Center, double Half, double Span)
	{
		const bool bHead = Index == 0;
		const bool bBase = Index >= 4;
		Loft(Mesh, bHead ? 44 : 32, bHead ? 144 : 112, [=](double T, double Angle)
		{
			const double S = FMath::Sin(Angle), C = FMath::Cos(Angle);
			const double R = .002 + .998 * FMath::Min(1., T / .83) - .042 * Ease(.91, 1., T);
			const double U = R * RoundCorner(C), V = -R * RoundCorner(S);
			const double W = FMath::Abs(V);
			const double Keel = Bell(V / .12);
			const double Cheek = Bell((W - .85) / .24);
			const double Sweep = W * W * (bHead ? 42. : 21.);
			const double X = Center + Half * U * (1. - .19 * W * W)
				- Sweep + (bHead ? 19. : 8.) * Keel * U - 8. * Cheek * (1. - U);
			const FVector Body = Belly(X);
			const double Arc = V * Span * (1. - .075 * U);
			const double Furrow = Bell((W - .42 - .081 * U) / .046);
			const double Flare = Bell((W - .69 - .09 * U) / .18);
			const double Relief = (1. - .46 * R) * (7. * Keel - 4. * Furrow + 6. * Flare);
			const double Bevel = 5. * Bell((T - .79) / .068) - 36. * Ease(.84, 1., T);
			const double Raise = 17. - 10. * U + Bevel + Relief;
			const double Y = (Body.X + Raise) * FMath::Sin(Arc);
			const double Z = Body.Z + (Body.Y + Raise) * FMath::Cos(Arc) + 6. * Cheek;

			// Ivory vein down the crown, forked streams of yellow-green pigment
			// and a pair of eye-spots following the curvature of each scute.
			const double Scatter = .018 * FMath::Sin(18. * V + 5. * U + Index)
				+ .01 * FMath::Sin(27. * V - 8. * U + 2. * Index);
			const double Stem = Bell((V + Scatter * .34) / .033);
			const double Channel = W - .34 + .16 * U - .05 * FMath::Sin(4. * U + Index) + Scatter;
			const double Fork = W - .14 - .31 * (U + .19) + Scatter;
			const double Line = Sat(.68 * Stem + .78 * Bell(Channel / .049) +
				.85 * Bell(Fork / .048) * Ease(-.60, -.28, U) * Ease(.53, .03, Channel));
			const double Vein = Line * Ease(.86, .62, T);
			const double Eddy = FMath::Sqrt(FMath::Square((W - .695 - .04 * U) / .105)
				+ FMath::Square((U + .11) / (bHead ? .205 : .35)));
			const double Spot = Ease(1.42, .53, Eddy);
			const double Spark = Bell((Eddy - 1.) / .31);
			const double Pigment = .28 - .31 * U + .33 * Flare + .12 * W + .13 * Keel - .26 * Furrow + Scatter;
			FVector RGB = FMath::Lerp(Tide, Jade, Sat(Pigment + .24));
			RGB = FMath::Lerp(RGB, Mint, Sat(Pigment - .52) * .82);
			if (bBase) RGB = FMath::Lerp(Indigo, RGB, .20 + .31 * Flare);
			RGB = FMath::Lerp(RGB, bBase ? Lagoon : Honey, Vein * .83);
			RGB = FMath::Lerp(RGB, Indigo, Spot);
			RGB = FMath::Lerp(RGB, Gold, Spark);
			RGB = FMath::Lerp(RGB, Lagoon, Bell(Eddy / .49));
			const double Gilt = Ease(.738, .808, T) * Ease(.922, .865, T);
			RGB = FMath::Lerp(RGB, FMath::Lerp(Saffron, Ivory, Bell((T - .804) / .029)), Gilt);
			RGB = FMath::Lerp(RGB, Ink, Ease(.865, .965, T));
			return Skin({X, Y, Z}, RGB, .09 * Gilt + .07 * Vein, .295 + .08 * T);
		}, false);
	}

	void Jaw(FSurface& Mesh, double Sign)
	{
		// Paired maxillipeds fold inward on either side of the mouth. Their
		// smaller opposing hooks emerge below the last segment of the snout.
		for (int32 I = 0; I < 2; ++I)
		{
			const FCurve Hook = I == 0 ? FCurve{{245, 84 * Sign, 209}, {320, 95 * Sign, 192}, {330, 27 * Sign, 172}} :
				FCurve{{271, 44 * Sign, 217}, {327, 54 * Sign, 203}, {349, 5 * Sign, 194}};
			Loft(Mesh, 24, 18, [&](double T, double A)
			{
				const FVector N = Hook.Direction(T);
				const FVector Across = (FVector::UpVector ^ N).GetSafeNormal();
				const FVector Up = N ^ Across;
				const double Flute = FMath::Cos(3. * A + T);
				const double Segment = FMath::Cos(16. * T + .76 * Flute);
				const double R = (I ? 17. : 28.) * FMath::Pow(1.001 - T, .58) *
					(1. + .12 * Flute + .09 * Segment + .20 * Bell((T - .45) / .25));
				const FVector P = Hook.At(T) + R * (Across * FMath::Cos(A) + Up * (1.26 * FMath::Sin(A)));
				const double Tone = Sat(.36 + .34 * FMath::Sin(A) + .54 * T + .17 * Flute);
				FVector RGB = FMath::Lerp(I ? Coral : Saffron, Ivory, Tone);
				RGB = FMath::Lerp(Tide, RGB, Ease(.11, .39, T) * Ease(-1.24, -.44, Segment));
				return Skin(P, RGB);
			});
		}
	}

	void Scales(FSurface& Mesh, double Side)
	{
		// The flattened antenna scales slope out from under each eye. Narrow
		// blue tips, a golden border and a raised keel separate the two blades.
		for (int32 I = 0; I < 2; ++I)
		{
			const FCurve Scale{{182, 98 * Side, 279}, {237, 177 * Side, 321. - 27. * I},
				{169. + 94. * I, (263. - 34. * I) * Side, 303. - 65. * I}};
			Loft(Mesh, 24, 24, [&](double T, double A)
			{
				const FVector N = Scale.Direction(T);
				const FVector U = (FVector::UpVector ^ N).GetSafeNormal();
				const FVector V = N ^ U;
				const double C = FMath::Cos(A), S = FMath::Sin(A);
				const double W = FMath::Pow(1.002 - T, .57) * (.82 + .99 * Bell((T - .42) / .26));
				const double Ridge = Bell(C / .24);
				const FVector P = Scale.At(T) + W * (U * (36. * C) + V * ((9. + 6. * Ridge) * S - 8. * C * C));
				FVector RGB = FMath::Lerp(Tide, I ? Jade : Lagoon, Ease(.03, .55, T));
				RGB = FMath::Lerp(RGB, Indigo, Ease(.61, .83, T + .14 * C * C));
				const double Mark = Sat(.61 * Ridge + Ease(.81, .97, FMath::Abs(C)) + Ease(.82, .96, T));
				RGB = FMath::Lerp(RGB, I ? Saffron : Honey, Mark);
				return Skin(P, RGB, .12 * Mark);
			});
		}
	}

	void Stalk(FSurface& Mesh, double Side)
	{
		const FCurve Neck{{175, 45 * Side, 284}, {179, 83 * Side, 337}, {223, 98 * Side, 401}};
		Loft(Mesh, 28, 24, [&](double T, double A)
		{
			const FVector N = Neck.Direction(T);
			const FVector U = (N ^ FVector::RightVector).GetSafeNormal();
			const FVector V = N ^ U;
			const double Collar = Bell((T - .19) / .075) + .79 * Bell((T - .60) / .07);
			const double Width = 28. + 20. * Bell(T / .32) + 31. * Ease(.5, .97, T) + 7. * Collar;
			const FVector P = Neck.At(T) + Width * (U * FMath::Cos(A) + V * FMath::Sin(A));
			FVector RGB = FMath::Lerp(Tide, Lagoon, .4 + .31 * FMath::Sin(4. * A));
			RGB = FMath::Lerp(RGB, Gold, Ease(.62, .96, Collar));
			return Skin(P, FMath::Lerp(RGB, Ink, Ease(.53, .81, T)));
		});
	}
}

void Carapace(FSurface& Mesh)
{
	Loft(Mesh, 83, 72, [](double T, double A)
	{
		const double X = -350. + 650. * T;
		const FVector Shape = Belly(X);
		const double Y = FMath::Cos(A), Z = FMath::Sin(A);
		const double Groove = FMath::Cos(.077 * X + .81 * Z + .67 * Y * Y);
		const double Ridge = 1. + .041 * Groove - .024 * Groove * Groove;
		const FVector P(X, Ridge * Shape.X * Y, Shape.Z + Ridge * Shape.Y * Z);
		FVector RGB = FMath::Lerp(Ink, Indigo, .55 + .39 * Groove);
		const FVector Bib = FMath::Lerp(FVector(74, 33, 15), Ivory, .63 + .30 * Groove);
		RGB = FMath::Lerp(RGB, Bib, Ease(-.33, -.77, Z - .55 * Ease(145., 260., X)));
		RGB = FMath::Lerp(RGB, Jade, Ease(.09, .60, Z) * Ease(117., 243., X));
		return Skin(P, RGB);
	});
	Shield(Mesh, 0, 106, 123, 1.52);
	Shield(Mesh, 1, -35, 54, 1.65);
	Shield(Mesh, 2, -113, 52, 1.59);
	Shield(Mesh, 3, -187, 49, 1.49);
	Shield(Mesh, 4, -253, 46, 1.34);
	for (double Side : {-1., 1.})
	{
		Stalk(Mesh, Side);
		Jaw(Mesh, Side);
		Scales(Mesh, Side);
	}
	Loft(Mesh, 16, 28, [](double T, double A)
	{
		const double R = FMath::Sqrt(1. - FMath::Square(1.992 * T - .996));
		const FVector P(260. + 75. * T, 64. * R * FMath::Cos(A), 176. + 31. * R * FMath::Sin(A));
		const double Rim = Bell((T - .73) / .12);
		return Skin(P, FMath::Lerp(Ink, FVector(82, 9, 8), Rim));
	});
	Loft(Mesh, 39, 40, [](double T, double A)
	{
		const double Y = FMath::Cos(A), Z = FMath::Sin(A);
		const double Seam = FMath::Cos(22. * T + 2.29 * Y * Y);
		const double W = FMath::Pow(1.002 - T, .64) * (1. + .095 * Seam);
		const FVector P(182. + T * 150., 94. * W * Y, 292. - 52. * T * T + 41. * W * Z
			+ 18. * W * Bell(Y / .31));
		FVector RGB = FMath::Lerp(Tide, Lagoon, Sat(.34 + .48 * Z + .22 * Seam));
		RGB = FMath::Lerp(RGB, Honey, Sat(.83 * Bell(Y / .115) + Ease(.76, .92, T) + .3 * Bell((Seam + .85) / .2)));
		return Skin(P, RGB, .05);
	});
}

void Eye(FSurface& Mesh)
{
	// The gaze axis of the entire stalked eye points towards local +X.
	Loft(Mesh, 64, 72, [](double T, double A)
	{
		const double Phi = (T - .5) * (Pi - .004);
		const double X = FMath::Sin(Phi);
		const double Y = FMath::Cos(Phi) * FMath::Cos(A);
		const double Z = FMath::Cos(Phi) * FMath::Sin(A);
		const double Oval = FMath::Sqrt(FMath::Square(Y / .917) + FMath::Square((Z - .056) / .754));
		const double Window = Ease(1.02, .932, Oval) * Ease(.14, .33, X);
		const double Socket = Ease(1.15, 1.03, Oval) * Ease(.045, .31, X);
		const double Iris = FMath::Sqrt(Y * Y + FMath::Square((Z + .028) * .91));
		FVector RGB = FMath::Lerp(Tide, Lagoon, Sat(.25 + X - .1 * Z));
		RGB = FMath::Lerp(RGB, Ink, Socket);
		FVector Lens = FMath::Lerp(Saffron, Honey, Sat(.55 - .68 * Z + .26 * FMath::Sin(A * 23.) * Iris));
		Lens = FMath::Lerp(Lens, FVector(91, 24, 1), .85 * Bell((Iris - .412) / .071));
		const double Pupil = Ease(.41, .355, Iris);
		Lens = FMath::Lerp(Lens, FVector(2, 1, 10) + FVector(8, 17, 28) * Ease(-.12, -.4, Z), Pupil);
		const double Glint = Sat(Bell((Y - .16) / .113) * Bell((Z - .086) / .105) * 2.5
			+ Bell((Y + .134) / .065) * Bell((Z + .216) / .064) * 2.1);
		Lens = FMath::Lerp(Lens, FVector(255, 255, 243), Glint);
		RGB = FMath::Lerp(RGB, Lens, Window);
		return Skin({X * (61. + 5. * Window), 65. * Y, 61. * Z}, RGB,
			Window * (.28 * (1. - Pupil) + 1.5 * Glint), .23);
	});
}

void Brow(FSurface& Mesh)
{
	Loft(Mesh, 28, 56, [](double T, double A)
	{
		const double Phi = .248 + (Pi * .5 - .25) * T;
		const double Rim = Bell(T / .109);
		const double X = FMath::Cos(A) * FMath::Cos(Phi);
		const double Y = FMath::Sin(A) * FMath::Cos(Phi);
		const double Z = FMath::Sin(Phi);
		const double R = 67. + 4. * Rim;
		const FVector P(R * X, (R + 1.) * Y, R * Z);
		FVector RGB = FMath::Lerp(Tide, Lagoon, Sat(.39 + .65 * X + .12 * Y));
		const double Gleam = Sat(Bell((Y - .32) / .13) * Bell((Z - .717) / .115)
			+ Bell((Y - .56) / .062) * Bell((Z - .626) / .06)) * Ease(.2, .5, X);
		RGB = FMath::Lerp(RGB, FVector(212,255,237), Gleam);
		RGB = FMath::Lerp(RGB, Ink, Ease(.096, .028, T));
		return Skin(P, RGB, .06 + Gleam * .76, .23);
	});
}
}
