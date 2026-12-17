#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

// A single expanding crest. The depth samples are taken once on wind-up,
// so the advancing mesh and the cover test use the same static blockers.
struct FMireSurge
{
	static constexpr float ChargeSeconds = 1.48f;
	static constexpr float TravelSeconds = 2.3f;
	static constexpr float Duration = ChargeSeconds + TravelSeconds;
	static constexpr int32 Rays = 320;
	static constexpr int32 Rows = 6;

	void Begin(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player);
	void Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, float Elapsed);

private:
	bool bPassed = false;
	TArray<float> Stops;
	TArray<FVector> Points;
	TArray<FColor> Colors;
};
