#include "AI/ForestDroneEnemy.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ForestDroneDischarge
{
	// The two deck paths cross at different heights. The return path passes beneath the nose.
	const FVector AcrossDeck[] = {{-41,-54,7}, {-29,-33,10}, {-14,-17,17}, {2,4,27}, {18,21,16}, {31,37,11}, {41,54,8}};
	const FVector AcrossNose[] = {{42,-52,8}, {30,-34,14}, {22,-14,13}, {7,-3,16}, {-16,19,12}, {-31,34,11}, {-42,52,8}};
	const FVector UnderNose[] = {{-49,12,2}, {-29,24,3}, {-12,23,-10}, {9,19,-14}, {35,13,-6}, {49,0,4}, {22,-14,13}};

	struct FChannelStrength { float Deck, Nose, Underside; };
	constexpr FChannelStrength FollowUpStrikes[] = {
		{.12f,.86f,0.f}, {1.f,0.f,.10f}, {0.f,.95f,.15f}, {.35f,0.f,.84f}, {0.f,.53f,0.f},
		{.95f,.15f,0.f}, {.10f,0.f,.74f}, {0.f,1.f,.08f}, {.67f,.12f,.30f}
	};
	constexpr float StrikePeriod = .065f;
	constexpr float ArcLightLifetime = .50f;
	constexpr float PeakLumens = 550.f;
	using FKnots = TArray<FVector, TInlineAllocator<32>>;

	void GetCrossSection(const FVector& Axis, FVector& Side, FVector& Lift)
	{
		Side = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		Lift = FVector::CrossProduct(Axis, Side);
	}

	FKnots MakeChannel(TConstArrayView<FVector> Contacts, bool bInitial, FRandomStream& Noise)
	{
		FKnots Knots;
		FVector From = Contacts[0];
		Knots.Add(From);
		for (int32 Contact = 1; Contact < Contacts.Num(); ++Contact)
		{
			FVector To = Contacts[Contact];
			if (!bInitial && Contact < Contacts.Num() - 1)
				To += FVector(Noise.FRandRange(-3.f, 3.f), Noise.FRandRange(-3.f, 3.f), Noise.FRandRange(-4.f, 5.f));
			const FVector Axis = (To - From).GetSafeNormal();
			FVector Side, Lift;
			GetCrossSection(Axis, Side, Lift);
			// Use the fixed contact spacing for topology, even when a strike takes a different route.
			const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FVector::Dist(Contacts[Contact-1], Contacts[Contact]) / 7.4));
			const int32 LongGap = Noise.RandRange(0, Steps - 1);
			const int32 Corner = FMath::Clamp(LongGap + 1, 1, Steps - 1);
			const float SideSign = Noise.FRand() < .5f ? -1.f : 1.f;
			const float Bow = Noise.FRandRange(-2.2f, 2.2f);
			TArray<float, TInlineAllocator<8>> Spacing;
			float Total = 0.f;
			for (int32 Gap = 0; Gap < Steps; ++Gap)
			{
				Total += Gap == LongGap ? Noise.FRandRange(1.9f, 2.7f) : Noise.FRandRange(.50f, 1.15f);
				Spacing.Add(Total);
			}
			for (int32 Step = 1; Step < Steps; ++Step)
			{
				const float Along = Spacing[Step - 1] / Total;
				// Let the leader run, bend sharply once, then feather into short irregular kinks.
				const float Kick = Step == Corner ? SideSign * Noise.FRandRange(2.7f, 4.7f)
					: Noise.FRandRange(-1.5f, 1.5f);
				const float Relief = Step == Corner ? Noise.FRandRange(-3.4f, 3.4f) : Noise.FRandRange(-1.2f, 1.2f);
				Knots.Add(FMath::Lerp(From, To, Along) + Side * (Bow * FMath::Sin(UE_PI * Along) + Kick) + Lift * Relief);
			}
			Knots.Add(To);
			From = To;
		}
		return Knots;
	}

	// Attach directly to a vertex of the parent discharge. Alternating bend and yaw let a
	// fork leave the plane of the airframe, then split again at one of its own vertices.
	FKnots MakeFork(const FKnots& Parent, int32 Junction, float Length, int32 Steps, FRandomStream& Noise)
	{
		const FVector Origin = Parent[Junction];
		const FVector ParentAxis = (Parent[Junction + 1] - Parent[Junction - 1]).GetSafeNormal();
		FVector Side, Lift;
		GetCrossSection(ParentAxis, Side, Lift);
		const float Angle = Noise.FRandRange(-UE_PI, UE_PI);
		const FVector Out = Side * FMath::Cos(Angle) + Lift * FMath::Sin(Angle);
		const FVector Direction = (ParentAxis * Noise.FRandRange(.30f, .95f) + Out).GetSafeNormal();
		FVector Bend, Twist;
		GetCrossSection(Direction, Bend, Twist);
		const float Bow = Length * Noise.FRandRange(-.20f, .20f);
		FKnots Fork;
		Fork.Add(Origin);
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const float T = float(Step) / Steps;
			const float Envelope = FMath::Sin(UE_PI * T);
			const float Kink = (Step % 2 == 0 ? 1.f : -1.f) * Noise.FRandRange(.035f, .14f) * Length;
			Fork.Add(Origin + Direction * (Length * T) + Bend * ((Bow + Kink) * Envelope)
				+ Twist * (Length * Noise.FRandRange(-.085f, .085f) * Envelope));
		}
		return Fork;
	}

	// A real pentagonal plasma core is surrounded by two intersecting low-density glow strips.
	// The bright middle occupies a small fraction of the radius; the outer blue corona falls
	// away nonlinearly so it does not turn into a flat opaque band at grazing angles.
	const FVector2D CoreRing[] = {{1,0}, {.309,.951}, {-.809,.588}, {-.809,-.588}, {.309,-.951}};
	constexpr float HaloOffsets[] = {-1.f,-.59f,-.29f,-.12f,0.f,.12f,.29f,.59f,1.f};
	const FColor HaloColors[] = {
		{0,5,215,0}, {0,9,238,10}, {1,22,255,53}, {3,53,255,147}, {10,82,255,192},
		{3,53,255,147}, {1,22,255,53}, {0,9,238,10}, {0,5,215,0}
	};
	constexpr int32 RingSize = UE_ARRAY_COUNT(CoreRing);
	constexpr int32 Bands = UE_ARRAY_COUNT(HaloOffsets);
	constexpr int32 RowSize = RingSize + 2 * Bands;

	struct FArcMesh
	{
		TArray<FVector> Vertices;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		TArray<FIntPoint, TInlineAllocator<64>> Paths;

		void AddStroke(const FKnots& Knots, float CoreRadius, float HaloRadius, float Strength, bool bFork)
		{
			Paths.Emplace(Vertices.Num(), Knots.Num());
			const FColor Plasma(119, 190, 255, uint8(255 * Strength));
			for (int32 I = 0; I < Knots.Num(); ++I)
			{
				const float Along = float(I) / (Knots.Num() - 1);
				const float Taper = bFork ? FMath::Lerp(1.f, .045f, Along)
					: FMath::Clamp(FMath::Min(Along, 1.f - Along) * 9.f + .20f, .20f, 1.f);
				const FVector Axis = (Knots[FMath::Min(I + 1, Knots.Num() - 1)] - Knots[FMath::Max(0, I - 1)]).GetSafeNormal();
				FVector Side, Lift;
				GetCrossSection(Axis, Side, Lift);
				for (int32 Face = 0; Face < RingSize; ++Face)
				{
					const FVector Normal = Side * CoreRing[Face].X + Lift * CoreRing[Face].Y;
					Vertices.Add(Knots[I] + Normal * (CoreRadius * Taper));
					Colors.Add(Plasma);
					UVs.Emplace(Along, float(Face) / RingSize);
				}
				for (const FVector& WidthAxis : {Side, Lift})
				{
					for (int32 Band = 0; Band < Bands; ++Band)
					{
						Vertices.Add(Knots[I] + WidthAxis * (HaloRadius * Taper * HaloOffsets[Band]));
						FColor Color = HaloColors[Band];
						Color.A = uint8(Color.A * Strength);
						Colors.Add(Color);
						UVs.Emplace(Along, .5f + .5f * HaloOffsets[Band]);
					}
				}
			}
		}

		void AddChannel(TConstArrayView<FVector> Contacts, int32 Forks, float Radius, float Strength, bool bInitial, FRandomStream& Noise)
		{
			const FKnots Main = MakeChannel(Contacts, bInitial, Noise);
			AddStroke(Main, Radius, Radius * 6.4f, Strength, false);
			for (int32 I = 0; I < Forks; ++I)
			{
				const int32 Slot = 1 + (2 * I + 1) * (Main.Num() - 2) / (2 * Forks);
				const int32 Junction = FMath::Clamp(Slot + Noise.RandRange(-1, 1), 1, Main.Num() - 2);
				const float Length = Noise.FRandRange(10.f, 22.f);
				const FKnots Fork = MakeFork(Main, Junction, Length, 5, Noise);
				const float ForkPulse = bInitial ? 1.f : (Noise.FRand() < .76f ? Noise.FRandRange(.65f, 1.f) : 0.f);
				const float ForkRadius = Radius * Noise.FRandRange(.52f, .78f);
				AddStroke(Fork, ForkRadius, ForkRadius * 5.8f, Strength * ForkPulse, true);

				const int32 Twigs = (I % 2 == 0) ? 2 : 1;
				for (int32 TwigIndex = 0; TwigIndex < Twigs; ++TwigIndex)
				{
					const int32 Split = (TwigIndex == 0) ? 2 : 4;
					const FKnots Twig = MakeFork(Fork, Split, Length * Noise.FRandRange(.31f, .66f), 3, Noise);
					const float TipRadius = ForkRadius * Noise.FRandRange(.48f, .77f);
					const float TipPulse = bInitial ? Noise.FRandRange(.78f, 1.f) : (Noise.FRand() < .68f ? 1.f : 0.f);
					AddStroke(Twig, TipRadius, TipRadius * 6.f, Strength * ForkPulse * TipPulse, true);
				}
			}
		}

		void Apply(UProceduralMeshComponent& Component) const
		{
			const FProcMeshSection* Existing = Component.GetProcMeshSection(0);
			if (Existing && Existing->ProcVertexBuffer.Num() == Vertices.Num())
			{
				Component.UpdateMeshSection(0, Vertices, {}, UVs, Colors, {});
				return;
			}
			TArray<int32> Indices;
			auto Quad = [&Indices](int32 A, int32 B)
			{
				Indices.Append({A, A + RowSize, B + RowSize, A, B + RowSize, B});
			};
			for (const FIntPoint& Path : Paths)
			{
				for (int32 Knot = 0; Knot < Path.Y - 1; ++Knot)
				{
					const int32 Start = Path.X + Knot * RowSize;
					for (int32 Face = 0; Face < RingSize; ++Face)
						Quad(Start + Face, Start + (Face + 1) % RingSize);
					for (int32 Plane = 0; Plane < 2; ++Plane)
						for (int32 Band = 0; Band < Bands - 1; ++Band)
						{
							const int32 A = Start + RingSize + Plane * Bands + Band;
							Quad(A, A + 1);
						}
				}
			}
			Component.CreateMeshSection(0, Vertices, Indices, {}, UVs, Colors, {}, false);
		}
	};

	float LightPulse(float Seconds, float Start, float Duration)
	{
		if (Seconds < Start) return 0.f;
		const float Remaining = FMath::Clamp(1.f - (Seconds - Start) / Duration, 0.f, 1.f);
		return Remaining * Remaining;
	}
}

void AForestDroneEnemy::UpdateCrashDischarge()
{
	using namespace ForestDroneDischarge;
	if (GetNetMode() == NM_DedicatedServer) return;
	const bool bFirstStrike = LastDischargeStrike == INDEX_NONE;
	if (bFirstStrike)
	{
		if (UMaterialInstanceDynamic* Glow = CrashDischarge->CreateDynamicMaterialInstance(0))
			Glow->SetScalarParameterValue(TEXT("Intensity"), 5.8f);
		CrashArcLight = NewObject<UPointLightComponent>(this, TEXT("CrashArcLight"), RF_Transient);
		CrashArcLight->SetupAttachment(DroneBody);
		CrashArcLight->SetMobility(EComponentMobility::Movable);
		CrashArcLight->SetRelativeLocation(FVector(-8.f, -6.f, 26.f));
		CrashArcLight->SetLightColor(FLinearColor(.045f, .24f, 1.f));
		CrashArcLight->SetIntensityUnits(ELightUnits::Lumens);
		CrashArcLight->SetCastShadows(false);
		CrashArcLight->SetIndirectLightingIntensity(0.f);
		CrashArcLight->SetVolumetricScatteringIntensity(0.f);
		CrashArcLight->SetAttenuationRadius(105.f);
		CrashArcLight->SetSourceRadius(5.f);
		CrashArcLight->SetIntensity(PeakLumens);
		CrashArcLight->RegisterComponent();
	}
	if (CrashArcLight)
	{
		if (CrashSeconds >= ArcLightLifetime)
		{
			CrashArcLight->DestroyComponent();
			CrashArcLight = nullptr;
		}
		else
		{
			const float Flash = LightPulse(CrashSeconds, 0.f, .10f) + .55f * LightPulse(CrashSeconds, .125f, .052f)
				+ .34f * LightPulse(CrashSeconds, .277f, .050f) + .22f * LightPulse(CrashSeconds, .412f, .048f);
			CrashArcLight->SetIntensity(PeakLumens * Flash);
			CrashArcLight->SetVisibility(Flash > .001f);
		}
	}
	const int32 Strike = FMath::FloorToInt(CrashSeconds / StrikePeriod);
	if (Strike == LastDischargeStrike) return;
	LastDischargeStrike = Strike;
	const FChannelStrength Strength = bFirstStrike ? FChannelStrength{1.f, 1.f, 1.f}
		: FollowUpStrikes[(Strike - 1) % UE_ARRAY_COUNT(FollowUpStrikes)];
	FRandomStream Noise(1931 + Strike * 3571);
	FArcMesh ArcMesh;
	ArcMesh.AddChannel(AcrossDeck, 6, .53f, Strength.Deck, bFirstStrike, Noise);
	ArcMesh.AddChannel(AcrossNose, 6, .44f, Strength.Nose, bFirstStrike, Noise);
	ArcMesh.AddChannel(UnderNose, 4, .37f, Strength.Underside, bFirstStrike, Noise);
	ArcMesh.Apply(*CrashDischarge);
}
