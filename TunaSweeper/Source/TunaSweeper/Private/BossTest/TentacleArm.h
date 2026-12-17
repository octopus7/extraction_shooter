#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace TentacleArm
{
	inline constexpr int32 FrameCount = 49;

	// Mesh-local frames run from the shoulder to the tip. X follows the arm,
	// Y runs across it, and Z points out through the dorsal spines.
	struct FRig
	{
		void Build(UProceduralMeshComponent* Mesh, int32 Seed);
		void Pose(UProceduralMeshComponent* Mesh, TConstArrayView<FTransform> Frames);

	private:
		struct FBinding
		{
			float Weight;
			float Across;
			float Height;
			FVector3f Normal;
			FVector3f Tangent;
			int32 Joint;
		};

		TArray<FBinding> Bindings;
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FProcMeshTangent> Tangents;
	};
}
