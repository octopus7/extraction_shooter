#include "AI/ForestDroneEnemy.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ForestDroneDischarge
{
	// The diagonal channels run from one motor across the battery to the opposite motor.
	// The third follows the underside so the tilted aircraft also sparks in profile.
	const FVector AcrossDeck[] = {{-41,-54,7}, {-29,-33,10}, {-14,-17,19}, {2,4,27}, {18,21,16}, {31,37,11}, {41,54,8}};
	const FVector AcrossNose[] = {{42,-52,8}, {30,-34,14}, {22,-14,19}, {2,4,27}, {-16,19,17}, {-31,34,11}, {-42,52,8}};
	const FVector UnderNose[] = {{-49,12,2}, {-29,24,3}, {-12,23,-10}, {9,19,-14}, {35,13,-6}, {49,0,4}, {22,-14,19}};
	const FVector RearFork[] = {{-29,-33,10}, {-38,-31,20}, {-50,-35,25}};
	const FVector FarFork[] = {{-16,19,17}, {-20,33,25}, {-13,46,19}};
	const FVector FrontFork[] = {{31,37,11}, {42,36,19}, {50,43,15}};

	struct FChannelStrength
	{
		float Deck;
		float Nose;
		float Underside;
	};

	// After the initial short, separate routes conduct in brief, uneven pulses.
	constexpr FChannelStrength FollowUpStrikes[] = {
		{.18f, .82f, 0.f}, {1.f, 0.f, .12f}, {0.f, .95f, .15f},
		{.40f, 0.f, .84f}, {0.f, .55f, 0.f}, {.95f, .20f, 0.f},
		{.10f, 0.f, .74f}, {0.f, 1.f, .08f}, {.65f, .12f, .35f}
	};

	struct FArcMesh
	{
		TArray<FVector> Vertices;
		TArray<FColor> Colors;
		TArray<int32> Indices;
		bool bBuildIndices;

		// Crossed, feathered strips give each filament a blue halo and a bright narrow core
		// from both the gameplay camera and a grazing angle during the nose-dive.
		void AddPath(TConstArrayView<FVector> Contacts, float Radius, float Strength, FRandomStream& Noise)
		{
			TArray<FVector, TInlineAllocator<32>> Knots;
			Knots.Add(Contacts[0]);
			for (int32 Contact = 1; Contact < Contacts.Num(); ++Contact)
			{
				const FVector From = Contacts[Contact - 1];
				const FVector To = Contacts[Contact];
				const FVector Axis = (To - From).GetSafeNormal();
				const FVector Across = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
				const FVector Lift = FVector::CrossProduct(Axis, Across);
				const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FVector::Dist(From, To) / 7.7));
				float SideSign = Noise.FRand() < .5f ? 1.f : -1.f;
				for (int32 Step = 1; Step < Steps; ++Step)
				{
					const float Along = (Step + Noise.FRandRange(-.22f, .22f)) / Steps;
					const FVector Kink = Across * (SideSign * Noise.FRandRange(1.5f, 4.2f)) + Lift * Noise.FRandRange(-2.9f, 2.9f);
					Knots.Add(FMath::Lerp(From, To, Along) + Kink);
					SideSign = -SideSign;
				}
				Knots.Add(To);
			}

			const FColor Edge(1, 6, 220, 0);
			const FColor Blue(2, 20, 255, uint8(180 * Strength));
			const FColor Core(18, 80, 255, uint8(255 * Strength));
			const FColor Profile[] = {Edge, Blue, Core, Blue, Edge};
			constexpr float Offsets[] = {-1.f, -.33f, 0.f, .33f, 1.f};
			constexpr int32 RowSize = UE_ARRAY_COUNT(Offsets);
			for (int32 Plane = 0; Plane < 2; ++Plane)
			{
				for (int32 Knot = 0; Knot < Knots.Num(); ++Knot)
				{
					const FVector Aim = (Knots[FMath::Min(Knot + 1, Knots.Num() - 1)] -
						Knots[FMath::Max(0, Knot - 1)]).GetSafeNormal();
					const FVector Side = FVector::CrossProduct(FVector::UpVector, Aim).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
					const FVector WidthAxis = Plane == 0 ? Side : FVector::CrossProduct(Aim, Side);
					const float HalfWidth = (Knot == 0 || Knot == Knots.Num() - 1) ? Radius * .25f : Radius;
					const int32 Row = Vertices.Num();
					for (int32 Band = 0; Band < RowSize; ++Band)
					{
						Vertices.Add(Knots[Knot] + WidthAxis * (Offsets[Band] * HalfWidth));
						Colors.Add(Profile[Band]);
					}
					if (bBuildIndices && Knot > 0)
					{
						for (int32 Band = 0; Band < RowSize - 1; ++Band)
						{
							const int32 A = Row - RowSize + Band;
							const int32 B = Row + Band;
							Indices.Append({A, B, B + 1, A, B + 1, A + 1});
						}
					}
				}
			}
		}
	};
}

void AForestDroneEnemy::UpdateCrashDischarge()
{
	using namespace ForestDroneDischarge;
	if (GetNetMode() == NM_DedicatedServer) return;
	const int32 Strike = FMath::FloorToInt(CrashSeconds / .06f);
	if (Strike == LastDischargeStrike) return;
	const bool bFirstStrike = LastDischargeStrike == INDEX_NONE;
	LastDischargeStrike = Strike;
	if (bFirstStrike)
	{
		if (UMaterialInstanceDynamic* Glow = CrashDischarge->CreateDynamicMaterialInstance(0))
			Glow->SetScalarParameterValue(TEXT("Intensity"), 4.6f);
	}

	FRandomStream Noise(1931 + Strike * 3571);
	FArcMesh ArcMesh;
	ArcMesh.bBuildIndices = bFirstStrike;
	const FChannelStrength Strength = bFirstStrike ? FChannelStrength{1.f, 1.f, 1.f}
		: FollowUpStrikes[(Strike - 1) % UE_ARRAY_COUNT(FollowUpStrikes)];
	ArcMesh.AddPath(AcrossDeck, 3.0f, Strength.Deck, Noise);
	ArcMesh.AddPath(AcrossNose, 2.5f, Strength.Nose, Noise);
	ArcMesh.AddPath(UnderNose, 2.0f, Strength.Underside, Noise);
	ArcMesh.AddPath(RearFork, 1.20f, Strength.Deck * Noise.FRandRange(.60f, 1.f), Noise);
	ArcMesh.AddPath(FarFork, 1.05f, Strength.Nose * Noise.FRandRange(.60f, 1.f), Noise);
	ArcMesh.AddPath(FrontFork, 1.20f, Strength.Deck * Noise.FRandRange(.60f, 1.f), Noise);
	if (bFirstStrike)
		CrashDischarge->CreateMeshSection(0, ArcMesh.Vertices, ArcMesh.Indices, {}, {}, ArcMesh.Colors, {}, false);
	else
		CrashDischarge->UpdateMeshSection(0, ArcMesh.Vertices, {}, {}, ArcMesh.Colors, {});
}
