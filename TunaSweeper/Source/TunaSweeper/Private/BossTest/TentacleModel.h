#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

namespace TentacleModel
{
	void BuildBody(UProceduralMeshComponent* Mesh);
	FVector LipPoint(double T, double Angle);
	constexpr float SeedLaunchTime(int32 Index) { return .64f + .2f * Index; }
	FVector SeedSocket(int32 Index);
	// Elapsed seconds from the first swelling. A negative value restores the resting crest.
	void UpdatePods(UProceduralMeshComponent* Body, float Time);
	// Blink closes both pairs, LookY and LookZ are local offsets in [-1, 1].
	void UpdateEyes(UProceduralMeshComponent* Mesh, float Blink, float LookY, float LookZ);
}
