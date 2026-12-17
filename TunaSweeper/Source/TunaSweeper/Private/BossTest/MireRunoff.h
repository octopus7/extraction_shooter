#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;
struct FMireFluid;

// The pawn blocker is a cylinder. Use the companion rock's actual surface for
// wet streaks, without enabling any additional collision in the playable level.
struct FMirePillar
{
	void Sample(UStaticMeshComponent& Art, FVector Pivot);
	FVector Point(float Angle, float Height) const;
	FVector Center;
	FVector Front;
	FVector Across;
	float Lip = 0;

private:
	static constexpr int32 Sectors = 40;
	static constexpr int32 Rows = 20;
	float Profile[Rows+1][Sectors+1];
};

struct FMireRunoff
{
	// Each short fan keeps its own contact, even as the mouth moves on.
	void Strike(FVector Point, float Time);
	void Draw(FMireFluid& Fluid, const FMirePillar& Rock, float First, float Last, float Time) const;
	int32 Pillar = INDEX_NONE;
	static constexpr float Lifetime = 1.16f;

private:
	struct FFan
	{
		FVector Start;
		float Birth;
	};
	TArray<FFan> Fans;
};
