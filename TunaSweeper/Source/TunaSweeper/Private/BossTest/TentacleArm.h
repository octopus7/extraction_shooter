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
		void Pose(UProceduralMeshComponent* Mesh, TConstArrayView<FTransform> Frames, uint64 FrameNumber = GFrameCounter);
		void ResetMotionHistory() { LastPoseFrame = MAX_uint64; }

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
		TArray<FVector> PreviousPositions;
		TArray<FVector2D> PreviousOffsetXY;
		TArray<FVector2D> PreviousOffsetZ;
		uint64 LastPoseFrame = MAX_uint64;
		bool bHasPreviousPose = false;
		TArray<FVector> Normals;
		TArray<FProcMeshTangent> Tangents;
	};
}
