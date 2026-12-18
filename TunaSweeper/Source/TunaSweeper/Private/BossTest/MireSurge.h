#pragma once

#include "CoreMinimal.h"
#include "MireCurrent.h"

class UProceduralMeshComponent;

// Keep the same depth samples for the visible crest and its hit test.
struct FMireSurge
{
	static constexpr float ChargeSeconds = 1.48f;
	static constexpr float TravelSeconds = 2.3f;
	static constexpr float Duration = ChargeSeconds + TravelSeconds;
	static constexpr int32 Rays = 320;
	static constexpr int32 Rows = 6;

	void Begin(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, bool bGuided);
	void Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, float Elapsed);

private:
	FMireCurrent Current;
	bool bPassed = false;
	uint32 CoverRevision = 0;
	float LastRadius = 0.f;
	TArray<float> Stops;
	TArray<FVector> Points;
	TArray<FColor> Colors;
};
