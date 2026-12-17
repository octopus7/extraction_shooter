#pragma once

#include "MireFluid.h"

namespace TentacleTongue { struct FRig; }

// Lip and tongue trails are attached to the moving skin. Torn drops and
// impacts keep their own boss-local trajectory once they have separated.
struct FMireNectar
{
	void Hit(FVector LocalHit, FVector Direction);
	void Advance(UProceduralMeshComponent* Mesh, const FTransform& Head, const TentacleTongue::FRig& Tongue,
		float Droop, float DeltaSeconds);
	void Reset(UProceduralMeshComponent* Mesh);

private:
	struct FBurst
	{
		FVector Origin;
		FVector Direction;
		int32 Seed;
		float Age = 0.f;
	};

	struct FDrip
	{
		FVector Release = FVector::ZeroVector;
		int32 Cycle = 0;
	};

	void Spill(int32 Side, const FTransform& Head, const TentacleTongue::FRig& Tongue, float Alpha);
	void Spray(const FBurst& Impact);

	static constexpr int32 MaxBursts = 4;
	TArray<FBurst, TInlineAllocator<MaxBursts>> Bursts;
	FDrip Drips[2];
	float FlowTime = 0.f;
	int32 Sequence = 0;
	FMireFluid Fluid;
};
