#include "BountyGlints.h"

#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace BountyGlints
{
	const FColor Pearl(255, 244, 203);
	const FColor Champagne(255, 201, 111);
	const FColor Amber(255, 123, 32);
	const FColor Aqua(100, 251, 223);

	float Ease(float From, float To, float Time)
	{
		return FMath::SmoothStep(From, To, Time);
	}

	float Pulse(float T)
	{
		return Ease(0, .19f, T) * (1 - Ease(.31f, 1, T));
	}

	struct FBrush
	{
		TArray<FVector>& Points;
		TArray<FColor>& Colors;
		const FVector Right, Up, Vertical;
		const bool bBuild;
		TArray<int32> Indices;

		void Point(const FVector& P, FColor Ink, float Light)
		{
			Ink.A = uint8(FMath::RoundToInt(255.f * FMath::Clamp(Light, 0.f, 1.f)));
			Points.Add(P);
			Colors.Add(Ink);
		}

		// Camera-facing ellipse for the soft fringe, or four corners for a mote.
		void Halo(FVector P, float Width, float Height, FColor Ink, float Light, int32 Sides = 12)
		{
			const int32 Base = Points.Num();
			Point(P, Ink, Light);
			for (int32 I = 0; I < Sides; ++I)
			{
				float S, C;
				FMath::SinCos(&S, &C, I * UE_TWO_PI / Sides);
				Point(P + Right * (Width * C) + Up * (Height * S), Ink, 0.f);
				if (bBuild) Indices.Append({Base, Base + 1 + I, Base + 1 + (I + 1) % Sides});
			}
		}

		// A pearl core with concave shoulders and long, narrow points.
		void Star(FVector P, float Radius, float Tilt, FColor Ink, float Light)
		{
			Halo(P, Radius * .80f, Radius * .74f, Ink, Light * .18f);
			float S, C;
			FMath::SinCos(&S, &C, Tilt);
			const FVector X = (Right * C + Up * S) * (Radius * .73f);
			const FVector Y = (Up * C - Right * S) * Radius;
			const FVector Arms[] = {X, Y, -X, -Y};
			const int32 Base = Points.Num();
			Point(P, Pearl, Light);
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector A = Arms[I], B = Arms[(I + 1) % 4];
				Point(P + A, Ink, Light * .22f);
				Point(P + A * .28 + B * .055, Ink, Light * .82f);
				Point(P + (A + B) * .115, Pearl, Light);
				Point(P + B * .28 + A * .055, Ink, Light * .82f);
			}
			if (bBuild)
				for (int32 I = 0; I < 16; ++I)
					Indices.Append({Base, Base + 1 + I, Base + 1 + (I + 1) % 16});
		}

		void Ray(FVector Origin, float Rise, float Drift, float Width, FColor Ink, float Light)
		{
			const int32 Base = Points.Num();
			constexpr float Density[] = {0.f, 1.f, .86f, .53f, .25f, .08f, 0.f};
			for (int32 I = 0; I < 7; ++I)
			{
				const float T = I / 6.f;
				const FVector Center = Origin + Vertical * (Rise * T) + Right * (Drift * T);
				const FVector Flare = Right * (Width * (.29f + .71f * T));
				Point(Center - Flare, Ink, 0.f);
				Point(Center, I < 2 ? Pearl : Ink, Light * Density[I]);
				Point(Center + Flare, Ink, 0.f);
				if (bBuild && I > 0)
					for (int32 J = 0; J < 2; ++J)
					{
						const int32 K = Base + 3 * (I - 1) + J;
						Indices.Append({K, K+1, K+3, K+1, K+4, K+3});
					}
			}
		}
	};

	void Arrival(FBrush& Brush, float Time)
	{
		const float Fall = Ease(-.84f, -.47f, Time) * (1 - Ease(-.015f, .17f, Time));
		for (int32 I = -1; I <= 1; ++I)
		{
			const float Height = (I == 0 ? 412.f : 281.f + 36.f * I) * (.35f + .65f * Fall);
			Brush.Ray(FVector(0, 56 * I, 131), Height, 14.f * I, I == 0 ? 35.f : 19.f,
				Champagne, Fall * .13f);
			Brush.Ray(FVector(0, 56 * I, 136), Height * .84f, 12.f * I, 5.f, Pearl, Fall * .31f);
		}
		for (int32 I = 0; I < 9; ++I)
		{
			const float Seed = FMath::Frac(I * .618034f);
			const float T = FMath::Clamp((Time + .84f - .071f * I) / (.32f + .19f * Seed), 0.f, 1.f);
			const FVector P = FVector(0, 144 * Seed - 72, 150) + Brush.Vertical * (263 * T * T)
				+ Brush.Right * ((I % 2 ? 1 : -1) * 28.f * T);
			Brush.Halo(P, 3.f + 3.f * Seed, 9.f + 11.f * T, Champagne, Pulse(T) * .83f, 4);
		}

		// Stagger the little arcs so the landing doesn't read as a damage ring.
		for (int32 I = 0; I < 13; ++I)
		{
			const float Seed = FMath::Frac(I * .381966f);
			const float T = FMath::Clamp((Time - Seed * .09f) / (.34f + .22f * Seed), 0.f, 1.f);
			const float Out = (56.f + 72.f * Seed) * T * (2.f - T);
			const float Angle = I * 2.39996f;
			const FVector P((65 + Out) * FMath::Cos(Angle), (98 + Out) * FMath::Sin(Angle),
				9 + (152 + 172 * Seed) * T * (1 - T));
			Brush.Halo(P, 6.f, 9.f, I % 4 ? Champagne : Pearl, Pulse(T), 4);
		}
		for (int32 Sign : {-1, 1})
		{
			const float Flash = Pulse((Time - .04f * (Sign + 1)) / .51f);
			Brush.Star(FVector(-44, 108 * Sign, 81 + Flash * 38), 13 + Flash * 24,
				Sign * .19f, Champagne, Flash);
		}
	}

	void Reveal(FBrush& Brush, float Time, float Open)
	{
		const float Shut = 1.f - Ease(0, .10f, Open);
		const float Waver = FMath::Sin(Time * .91f);
		// Offset the latch, lid jewel and side band slightly toward the camera.
		// Keep the highlights on the fittings as the chest waits.
		Brush.Star(FVector(-79, 2, 65), 14 + 2 * Waver, -.16f + .1f * Waver, Aqua, .84f);
		Brush.Star(FVector(-7, 3, 164), 26 + 3 * Waver, .14f - .1f * Waver, Pearl, .95f * Shut);
		Brush.Star(FVector(-5, 93, 152), 16 - 2 * Waver, -.22f, Champagne, .79f * Shut);

		const float Bloom = Ease(.11f, .46f, Open) * (1.f - Ease(.60f, 1.36f, Open));
		const float Fan = Ease(.12f, .61f, Open);
		Brush.Halo(FVector(-18, 0, 119), 104, 39, Amber, .25f * Bloom);
		constexpr float Heights[] = {238, 334, 275, 414, 293, 341, 202};
		for (int32 I = -3; I <= 3; ++I)
		{
			const bool bThin = I % 2 != 0;
			const float Lift = Heights[I + 3] * (.23f + .77f * Fan);
			Brush.Ray(FVector(-12, 16 * I, 105), Lift, I * (17 + 26 * Fan),
				bThin ? 14.f : 36.f, I == -2 ? Pearl : Champagne, Bloom * (bThin ? .31f : .16f));
		}
		for (int32 I = 0; I < 12; ++I)
		{
			const float Seed = FMath::Frac(.618034f * I);
			const float T = FMath::Clamp((Open - .17f - .25f * Seed) / (.61f + .25f * Seed), 0.f, 1.f);
			const float H = (147 + 109 * Seed) * T * (2.f - 1.24f * T);
			const FVector P = FVector(-22, (Seed - .5f) * 105, 116) + Brush.Vertical * H
				+ Brush.Right * ((Seed - .5f) * T * 239.f);
			if (I % 4 == 1)
				Brush.Star(P, 15 + 13 * Pulse(T), T * .61f - .3f, I == 5 ? Aqua : Pearl, Pulse(T));
			else
				Brush.Halo(P, 5, 9, Champagne, Pulse(T), 4);
		}
		const float Treasure = Ease(.36f, .76f, Open);
		Brush.Star(FVector(-16, -53, 120), 25 - 2 * Waver, .21f, Pearl, Treasure);
		Brush.Star(FVector(3, 56, 123), 16 + 2 * Waver, -.11f, Aqua, Treasure * .86f);
	}
}

void FBountyGlints::Initialize(AActor* Owner)
{
	if (!Owner || Owner->GetNetMode() == NM_DedicatedServer || Batch.IsValid()) return;
	auto* Mesh = NewObject<UProceduralMeshComponent>(Owner, TEXT("BountyGlints"), RF_Transient);
	Mesh->SetupAttachment(Owner->GetRootComponent());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetReceivesDecals(false);
	Mesh->SetHiddenInSceneCapture(true);
	Mesh->RegisterComponent();
	Batch = Mesh;
	auto* Ink = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Effects/M_LedExpression_VertexColorEmissive.M_LedExpression_VertexColorEmissive"));
	if (auto* Glow = Mesh->CreateDynamicMaterialInstance(0, Ink))
		Glow->SetScalarParameterValue(TEXT("Intensity"), 2.35f);
}

void FBountyGlints::Tick(float TimeFromImpact, float OpeningTime)
{
	auto* Mesh = Batch.Get();
	if (!Mesh) return;
	// Carry the attachment points with the falling and rocking chest, while
	// keeping the fall streaks vertical and the stars facing the arena view.
	const FTransform& Pose = Mesh->GetComponentTransform();
	Points.Reset(768);
	Colors.Reset(768);
	BountyGlints::FBrush Brush{Points, Colors,
		Pose.InverseTransformVectorNoScale(FVector::RightVector),
		Pose.InverseTransformVectorNoScale(FVector(.819152, 0, .573576)),
		Pose.InverseTransformVectorNoScale(FVector::UpVector), Mesh->GetNumSections() == 0, {}};
	BountyGlints::Arrival(Brush, TimeFromImpact);
	BountyGlints::Reveal(Brush, TimeFromImpact, OpeningTime);
	if (Brush.bBuild) Mesh->CreateMeshSection(0, Points, Brush.Indices, {}, {}, Colors, {}, false);
	else Mesh->UpdateMeshSection(0, Points, {}, {}, Colors, {});
}
