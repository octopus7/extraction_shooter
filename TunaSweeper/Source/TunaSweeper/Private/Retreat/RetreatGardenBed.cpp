#include "Retreat/RetreatGardenMesh.h"

namespace RetreatGarden
{
	namespace
	{
		// The ends meet the corner stakes. A small chamfer catches light along the sawn edge.
		void BedPlank(FMesh& Mesh, FVector Out, double Offset, double HalfLength, FColor Wood)
		{
			const FVector Span = (FVector::UpVector ^ Out) * HalfLength;
			const FVector Outer = Out * (Offset + 3.5), Inner = Out * (Offset - 3.5);
			const FVector Lip = Outer + FVector(0, 0, 16);
			const FVector Rim = Lip - Out * 1.8 + FVector(0, 0, 2);
			const FVector Inside = Inner + FVector(0, 0, 18);
			const auto Strip = [&](FVector A, FVector B, FColor Color)
			{
				Mesh.Triangle(A - Span, A + Span, B + Span, Color);
				Mesh.Triangle(A - Span, B + Span, B - Span, Color);
			};
			Strip(Outer, Lip, Wood);
			Strip(Lip, Rim, FColor(212, 157, 93));
			Strip(Rim, Inside, FColor(197, 139, 80));
			Strip(Inside, Inner, FColor(123, 75, 44));
		}

		void BedShoot(FMesh& Mesh, FVector Root, FRandomStream& Random)
		{
			const double Phase = Random.FRandRange(0.f, 2.f * UE_PI);
			const double Scale = Random.FRandRange(.76f, 1.05f);
			const auto Leaf = [&](double Angle, double Length, double Width, double Height, FColor TipColor)
			{
				const FVector Axis(FMath::Cos(Angle), FMath::Sin(Angle), 0);
				const FVector Reach = Axis * (Length * Scale);
				const FVector Side = (FVector::UpVector ^ Axis) * (Width * Scale);
				const FVector Rise(0, 0, Height * Scale);
				const FVector Fold = Root + Reach * .58 + Rise * .96;
				const FVector Shoulder = Root + Reach * .53 + Rise * .73;
				const FVector A = Shoulder - Side, B = Shoulder + Side, Tip = Root + Reach + Rise;
				Mesh.Triangle(Root, A, Fold, FColor(77, 138, 56));
				Mesh.Triangle(Root, Fold, B, FColor(93, 159, 61));
				Mesh.Triangle(Fold, A, Tip, TipColor);
				Mesh.Triangle(Fold, Tip, B, TipColor);
				Mesh.Triangle(Root, B, Tip, FColor(51, 106, 48));
				Mesh.Triangle(Root, Tip, A, FColor(51, 106, 48));
			};
			Leaf(Phase, 16, 6, 12, FColor(143, 186, 71));
			Leaf(Phase + Random.FRandRange(2.7f, 3.5f), 13, 5, 15, FColor(119, 177, 62));
			Leaf(Phase + 1.48, 7, 3.8, 19, FColor(169, 203, 79));
		}
	}

	void BuildBed(FMesh& Mesh, uint32 Seed)
	{
		FRandomStream Random(static_cast<int32>(Seed));
		for (double Side : {-1., 1.})
		{
			BedPlank(Mesh, FVector(0, Side, 0), 54.5, 90, FColor(173, 109, 59));
			BedPlank(Mesh, FVector(Side, 0, 0), 94.5, 50, FColor(158, 94, 51));
			for (double End : {-1., 1.})
			{
				const FVector Post(End * 94.5, Side * 54.5, 0);
				Mesh.Box(Post + FVector(0, 0, 10), {9, 9, 20}, FColor(112, 65, 38));
				Mesh.Box(Post + FVector(0, 0, 21), {9, 9, 2}, FColor(183, 119, 64));
			}
		}

		// One continuous soil surface. Plant directly on alternating crest vertices so
		// height variation and the tapered ends never leave a sprout above the soil.
		constexpr double Across[] = {-51, -39, -26, -13, 0, 13, 26, 39, 51};
		constexpr double Height[] = {12, 16, 21, 17, 12, 17, 21, 16, 12};
		constexpr FColor Loam[] = {{97, 54, 34}, {136, 77, 44}, {151, 88, 50}, {111, 60, 36}};
		static_assert(UE_ARRAY_COUNT(Across) == UE_ARRAY_COUNT(Height));
		constexpr int32 Count = UE_ARRAY_COUNT(Across);
		FVector Previous[Count];
		for (int32 Column = -4; Column <= 4; ++Column)
		{
			const bool bEnd = FMath::Abs(Column) == 4;
			const double X = bEnd ? Column * 22.75 : Column * 22. + Random.FRandRange(-3.f, 3.f);
			FVector Slice[Count];
			for (int32 I = 0; I < Count; ++I)
			{
				const bool bEdge = I == 0 || I == Count - 1;
				const double Y = Across[I] + (bEdge ? 0. : Random.FRandRange(-2.f, 2.f));
				const double Z = (bEnd ? 12. : Height[I]) + Random.FRandRange(-.9f, .9f);
				Slice[I] = FVector(X, Y, Z);
				if (Column > -4 && I > 0)
				{
					const FColor Tint = Loam[(I - 1) % 4];
					Mesh.Triangle(Previous[I - 1], Slice[I - 1], Slice[I], Tint);
					Mesh.Triangle(Previous[I - 1], Slice[I], Previous[I], Tint);
				}
			}
			if (!bEnd)
			{
				const int32 Crest = ((static_cast<uint32>(Column) ^ Seed) & 1u) ? 2 : 6;
				BedShoot(Mesh, Slice[Crest] - FVector(0, 0, 1.8), Random);
			}
			for (int32 I = 0; I < Count; ++I) Previous[I] = Slice[I];
		}
	}
}
