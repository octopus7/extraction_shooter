#include "Retreat/RetreatGardenMesh.h"

namespace RetreatGarden
{
	void BuildFence(FMesh& Mesh, double Length, uint32 Seed)
	{
		constexpr double FootHalf = 10., PostHalf = 8., TargetSpacing = 190.;
		if (!FMath::IsFinite(Length) || Length <= 2. * (FootHalf + PostHalf)) return;

		// Both feet stay inside the dragged span. Pick the bay count closest to the target post spacing.
		const double Run = Length - 2. * FootHalf;
		int32 Bays = FMath::Max(1, FMath::FloorToInt32(Run / TargetSpacing));
		if (FMath::Abs(Run / (Bays + 1) - TargetSpacing) < FMath::Abs(Run / Bays - TargetSpacing)) ++Bays;

		const auto Quad = [&](FVector A, FVector B, FVector C, FVector D, FColor Color)
		{
			Mesh.Triangle(A, B, C, Color);
			Mesh.Triangle(A, C, D, Color);
		};

		const FColor Cedar[] = {{167, 105, 57}, {181, 118, 65}, {174, 110, 59}, {188, 128, 74}};
		const FColor Post(138, 82, 45), Cut(188, 125, 72), EndGrain(213, 162, 102);
		const FColor Stone(107, 106, 96), Iron(64, 68, 67);
		const FVector Corners[] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
		// A hexagonal cross-section gives each plank two planed edges and a lighter upper face.
		const FVector Profile[] = {{0, -6, -7}, {0, 6, -7}, {0, 6, 4}, {0, 4, 7}, {0, -4, 7}, {0, -6, 4}};

		FRandomStream Random(Seed);
		double PreviousX = 0., PreviousOffset = 0.;
		for (int32 I = 0; I <= Bays; ++I)
		{
			const double X = Run * (double(I) / Bays - .5);
			const double Offset = Random.FRandRange(-1.6f, 1.6f);
			const double Height = Random.FRandRange(104.f, 110.f);
			Mesh.Box({X, 0, 2}, {2. * FootHalf, 2. * FootHalf, 18}, Stone);
			const FVector Base(X, 0, 11), Shoulder(X, 0, Height - 6.), Top(X, 0, Height);
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const FVector A = Corners[Side], B = Corners[(Side + 1) % 4];
				Quad(Base + A * PostHalf, Base + B * PostHalf, Shoulder + B * PostHalf, Shoulder + A * PostHalf, Post);
				Quad(Shoulder + A * PostHalf, Shoulder + B * PostHalf, Top + B * 4., Top + A * 4., Cut);
			}
			Quad(Top + Corners[0] * 4., Top + Corners[1] * 4., Top + Corners[2] * 4., Top + Corners[3] * 4., EndGrain);

			// The two rails share the same small height variation and meet the pins at each end.
			for (double Level : {40., 81.})
			{
				Mesh.Box({X, 0, Level + Offset}, {3.5, 18, 3.5}, Iron);
				if (I == 0) continue;
				const FVector Start(PreviousX + PostHalf, 0, Level + PreviousOffset);
				const FVector End(X - PostHalf, 0, Level + Offset);
				const FColor Wood = Cedar[Random.RandRange(0, UE_ARRAY_COUNT(Cedar) - 1)];
				const FColor Faces[] = {Post, Wood, Cut, EndGrain, Cut, Wood};
				for (int32 Face = 0; Face < 6; ++Face)
				{
					const FVector A = Profile[Face], B = Profile[(Face + 1) % 6];
					Quad(Start + A, Start + B, End + B, End + A, Faces[Face]);
				}
			}
			PreviousX = X;
			PreviousOffset = Offset;
		}
	}
}
