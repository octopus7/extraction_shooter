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

		void BeginAttempt();
	};

	struct FMaw
	{
		struct FPoint { FVector Rest, Draw, Crook; };
		TArray<FPoint> Bind;
		TArray<FVector> Positions, Normals;
		float LastDraw = 0, LastCrook = 0;
		void Pose(UProceduralMeshComponent* Mesh, float Draw, float Crook);
	};

	void BuildBody(UProceduralMeshComponent* Mesh, FEyeState& Eyes, FMaw& Jaw);
	FVector LipPoint(double T, double Angle);
	constexpr float SeedLaunchTime(int32 Index) { return .64f + .2f * Index; }
	FVector SeedSocket(int32 Index);
	// Elapsed seconds from the first swelling. A negative value restores the resting crest.
	void UpdatePods(UProceduralMeshComponent* Body, float Time);
	// Blink closes both pairs, LookY and LookZ are local offsets in [-1, 1].
	void UpdateEyes(UProceduralMeshComponent* Mesh, const FEyeState& Eyes, float Blink, float LookY, float LookZ);
}
