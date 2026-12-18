#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

namespace TentacleModel
{
	struct FEyeState
	{
		struct FPigment
		{
			FColor Gold, Red;
			float Threshold;
		};
		TArray<FPigment> Pigments;
		uint8 Rank[4] = {0, 1, 2, 3};
		float Charge = 0;
		float SecondaryLook = 0;
		float Squint = 0;
		float Flinch = 0, HitSide = 0;

		void BeginAttempt();
	};

	struct FMaw
	{
		struct FPoint { FVector Rest, Draw, Crook; double Side; };
		TArray<FPoint> Bind;
		TArray<FVector> Positions, Normals;
		float LastDraw = 0, LastCrook = 0;
		float LastFlinch = 0, LastHitSide = 0;
		// HitSide is signed in head-local Y. A central hit closes both cheeks.
		void Pose(UProceduralMeshComponent* Mesh, float Draw, float Crook,
			float Flinch = 0.f, float HitSide = 0.f, float Snarl = 0.f);
	};

	void BuildBody(UProceduralMeshComponent* Mesh, FEyeState& Eyes, FMaw& Jaw);
	FVector LipPoint(double T, double Angle);
	constexpr float SeedLaunchTime(int32 Index) { return .64f + .2f * Index; }
	constexpr int32 SeedPod(int32 Shot) { return Shot < 3 ? Shot : (Shot % 2 ? 0 : 2); }
	constexpr float PodsAtRest(int32 Count) { return SeedLaunchTime(Count-1) + .25f; }
	FVector SeedSocket(int32 Index);
	// Elapsed seconds from the first swelling. A negative value restores the resting crest.
	void UpdatePods(UProceduralMeshComponent* Body, float Time, int32 Count);
	// Blink closes both pairs, LookY and LookZ are local offsets in [-1, 1].
	void UpdateEyes(UProceduralMeshComponent* Mesh, const FEyeState& Eyes, float Blink, float LookY, float LookZ);
}
