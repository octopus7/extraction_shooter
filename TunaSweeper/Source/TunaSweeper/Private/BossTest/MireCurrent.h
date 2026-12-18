#pragma once

#include "CoreMinimal.h"

class APawn;
class UProceduralMeshComponent;

// Optional drift for the existing surge. The crest owns this mesh, so an
// interruption hides the foam and stops the drift on the same frame.
struct FMireCurrent
{
	void Begin(bool bGuided);
	void Advance(UProceduralMeshComponent* Mesh, APawn* Player, const FVector& Offset,
		TConstArrayView<float> Stops, float Elapsed, float Radius, bool bCrossing, bool bExposed);

private:
	void Foam(UProceduralMeshComponent* Mesh, TConstArrayView<float> Stops,
		float Elapsed, float Radius, float Scale);

	float Previous = 0;
	float PushStart = -1;
	float Difficulty = 1;
	TArray<FVector> Points;
	TArray<FColor> Colors;
};
