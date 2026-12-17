#include "Retreat/RetreatGardenMesh.h"

namespace RetreatGarden
{
	namespace Planting
	{
		constexpr double Turn = 2.0 * UE_PI;

		static FVector Radial(double Angle)
		{
			return {FMath::Cos(Angle), FMath::Sin(Angle), 0.};
		}

		static FColor Shade(FColor Color, float Scale)
		{
			return FColor(uint8(Color.R * Scale), uint8(Color.G * Scale), uint8(Color.B * Scale));
		}

		// Both ends of the tapered stem are buried in the ground or foliage.
		static void Stem(FMesh& Mesh, FVector Root, FVector Tip, double Width, FColor Color)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector A = Radial(I * Turn / 3.) * Width;
				const FVector B = Radial((I + 1) * Turn / 3.) * Width;
				Mesh.Triangle(Root + A, Root + B, Tip + B * .6, Color);
				Mesh.Triangle(Root + A, Tip + B * .6, Tip + A * .6, Color);
			}
		}

		// Fold a broad six-sided leaf about its vein. Close the back for views from below.
		static void Leaf(FMesh& Mesh, FVector Root, FVector Tip, FVector Side, double Fold, FColor Color)
		{
			const FVector Axis = Tip - Root;
			const FVector A = Root + Axis * .34;
			const FVector B = Root + Axis * .72;
			const FVector Edge[] = {Root, A - Side, B - Side * .91, Tip, B + Side * .91, A + Side};
			const FVector Ridge = Root + Axis * .51 + FVector::UpVector * Fold;
			for (int32 I = 0; I < 6; ++I)
				Mesh.Triangle(Ridge, Edge[I], Edge[(I + 1) % 6], I < 3 ? Color : Shade(Color, .93f));
			const auto Back = Shade(Color, .79f);
			for (int32 I = 1; I < 5; ++I)
				Mesh.Triangle(Root, Edge[I + 1], Edge[I], Back);
		}

		// Radii bound the footprint. Lower leaves spread out, newer leaves aim upward.
		static void Crown(FMesh& Mesh, FRandomStream& Random, FVector Base, FVector Radii, bool bShrub)
		{
			static const FColor Greens[] = {{52, 97, 63}, {61, 109, 66}, {72, 122, 65},
			                                {84, 130, 65}, {97, 141, 69}, {114, 149, 71}};
			const double Phase = Random.FRand() * Turn;
			const int32 Tone = Random.RandRange(0, 1);
			const int32 Spread = bShrub ? 7 : 5;
			const FVector Height(0., 0., Radii.Z);
			// A shaded, faceted heart closes the gaps between the two tiers of leaves.
			const auto Heart = [&](int32 I)
			{
				return Base + Height * .37 + Radial(Phase + Turn * I / Spread) * Radii * .67;
			};
			for (int32 I = 0; I < Spread; ++I)
			{
				const FVector A = Heart(I), B = Heart((I + 1) % Spread);
				Mesh.Triangle(Base, B, A, Greens[0]);
				Mesh.Triangle(Base + Height * .76, A, B, Greens[Tone + 1]);
			}

			for (int32 Tier = 0; Tier < 2; ++Tier)
			{
				const int32 Count = Tier ? Spread - 2 : Spread;
				for (int32 I = 0; I < Count; ++I)
				{
					const double Angle = Phase + Turn * (I + Tier * .45) / Count + Random.FRandRange(-.19f, .19f);
					const FVector Direction = Radial(Angle);
					const FVector Reach = Direction * Radii;
					const double Length = Tier ? Random.FRandRange(.48f, .79f) : Random.FRandRange(.84f, 1.f);
					const double Rise = Tier ? Random.FRandRange(.79f, 1.f) : Random.FRandRange(.23f, .61f);
					const FVector Root = Base + Height * (Tier ? .51 : .21) + Reach * .04;
					const FVector Tip = Base + Reach * Length + Height * Rise;
					FVector Side = FVector(-Direction.Y, Direction.X, 0) * Radii * (Tier ? .32 : .37);
					Side.Z = Radii.Z * Random.FRandRange(-.055f, .055f);
					const auto Color = Greens[Tone + Tier * 2 + Random.RandRange(0, 2)];
					Leaf(Mesh, Root, Tip, Side, Radii.Z * .06, Color);
				}
			}
		}

		static void Blossom(FMesh& Mesh, FVector Center, double Radius, double Angle, FColor Petal)
		{
			const FVector Slope = Radial(Angle) * .18;
			const auto Point = [&](double A, double Reach, double Rise)
			{
				const auto D = Radial(A) * Reach;
				return Center + (D + FVector::UpVector * (Rise + (D | Slope))) * Radius;
			};
			const FVector Pollen = Center + FVector::UpVector * (.37 * Radius);
			const FColor Inner = Shade(Petal, .87f);
			constexpr double Step = Turn / 5.;
			for (int32 I = 0; I < 5; ++I)
			{
				const double A = Angle + I * Step;
				const FVector Rim[] = {Point(A, .44, .05), Point(A + .19 * Step, .86, .22),
				                       Point(A + .5 * Step, 1., .27), Point(A + .81 * Step, .86, .22),
				                       Point(A + Step, .44, .05)};
				for (int32 J = 0; J < 4; ++J)
					Mesh.Triangle(Center, Rim[J], Rim[J + 1], J == 0 || J == 3 ? Inner : Petal);
				Mesh.Triangle(Pollen, Point(A, .34, .01), Point(A + Step, .34, .01), FColor(237, 141, 33));
			}
		}
	}

	void BuildBush(FMesh& Mesh, uint32 Seed)
	{
		// Each crown has its own stem, spread and peak. Leave room for adjoining shrubs.
		struct FCluster
		{
			FVector Base, Radii;
		};
		static const FCluster Clusters[] = {
		    {{-37, -11, 4}, {31, 31, 57}}, {{36, -17, 5}, {32, 30, 59}}, {{28, 22, 6}, {35, 35, 65}},
		    {{-28, 25, 5}, {36, 33, 56}}, {{-4, -29, 4}, {34, 29, 53}}, {{16, 4, 12}, {35, 32, 69}},
		    {{-11, 3, 16}, {38, 35, 84}}};
		FRandomStream Random(static_cast<int32>(Seed));
		const double MirrorX = Random.FRand() < .5f ? -1. : 1.;
		const double MirrorY = Random.FRand() < .5f ? -1. : 1.;
		for (const auto& Cluster : Clusters)
		{
			const FVector Base(Cluster.Base.X * MirrorX, Cluster.Base.Y * MirrorY, Cluster.Base.Z);
			FVector Radii = Cluster.Radii;
			Radii.Z *= Random.FRandRange(.97f, 1.05f);
			Planting::Stem(Mesh, FVector(Base.X * .36, Base.Y * .36, 0), Base + FVector(0, 0, Radii.Z * .4),
			               3., FColor(108, 83, 55));
			Planting::Crown(Mesh, Random, Base, Radii, true);
		}
	}

	void BuildFlowers(FMesh& Mesh, uint32 Seed)
	{
		// Match the meadow's cream, rose, yellow and lilac patches. Group colours by root.
		static const FColor Petals[] = {{255, 240, 205}, {238, 110, 124}, {249, 185, 49}, {170, 139, 223}};
		static const FVector Roots[] = {{-52, -14, 0}, {-27, 19, 0}, {1, -19, 0}, {29, 18, 0}, {52, -12, 0}};
		FRandomStream Random(static_cast<int32>(Seed));
		const double Mirror = Random.FRand() < .5f ? -1. : 1.;
		const int32 Main = Random.RandRange(1, 3);
		const int32 Accent = Main % 3 + 1;
		const int32 Patches[] = {Main, 0, Main, Accent, 0};
		static_assert(UE_ARRAY_COUNT(Patches) == UE_ARRAY_COUNT(Roots));
		for (int32 I = 0; I < UE_ARRAY_COUNT(Roots); ++I)
		{
			const FVector Base(Roots[I].X, Roots[I].Y * Mirror, 0.);
			const FVector Radius(26., 28., Random.FRandRange(19.f, 25.f));
			Planting::Crown(Mesh, Random, Base, Radius, false);
			const auto Color = Petals[Patches[I]];
			const double Phase = Random.FRand() * Planting::Turn;
			for (int32 J = 0; J < 3; ++J)
			{
				const double Angle = Phase + J * Planting::Turn / 3. + Random.FRandRange(-.15f, .15f);
				const FVector Offset = Planting::Radial(Angle) * Random.FRandRange(11.f, 15.f);
				const double Height = (J == 0 ? 45. : 30.) + Random.FRandRange(0.f, 8.f);
				const FVector Head = Base + Offset + FVector(0, 0, Height);
				Planting::Stem(Mesh, Base + Offset * .28, Head, 1.15, FColor(85, 127, 58));
				Planting::Blossom(Mesh, Head, Random.FRandRange(7.4f, 10.f), Angle, Color);
			}
		}
	}
}
