#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

namespace MireSeed
{
	inline constexpr float BurstSeconds = .26f;

	// Actor-local centimetres and seconds. Keep the impact velocity during
	// the burst so the splatter recoils away from the contact.
	struct FShot
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Life = -1.f;
		float Burst = -1.f;
		float DropAge = -1.f;
		float SurfaceAge = -1.f;
		double RollDistance = 0.;
	};

	void Draw(UProceduralMeshComponent* Mesh, TConstArrayView<FShot> Shots);
}
