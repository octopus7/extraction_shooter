#pragma once

#include "MireFluid.h"

// Owned by the arena. The surface keeps moving after the corpse stops ticking.
struct FMireSpill
{
	void Initialize(UProceduralMeshComponent* InMesh);
	void Start(FVector Center, FVector DrainDirection);
	void Tick(float DeltaSeconds);
	void Reset();

private:
	void Pour(FVector Origin, float Radius);
	void DrawSlick(FVector Origin, float Radius);

	TWeakObjectPtr<UProceduralMeshComponent> Surface;
	FMireFluid Liquid;
	FVector Source = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	FVector Side = FVector::RightVector;
	float Age = -1.f;
	float Cycle = 0.f;
};
