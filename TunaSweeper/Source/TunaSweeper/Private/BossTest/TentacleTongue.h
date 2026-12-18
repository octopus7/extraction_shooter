#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace TentacleTongue
{
	struct FRig
	{
		void Build(UProceduralMeshComponent* Mesh);
		void Pose(UProceduralMeshComponent* Mesh, const FTransform& Head, const FVector& Landing,
			float Age, float Droop, float Windup, float Impact, float Life, float Tuck = 0.f);

		// Actor-space centre of the exposed tissue, sampled from the posed surface.
		FVector WeakPoint() const { return Weak; }
		// PathQ runs from throat (0) through the lips (2) and weak point (6)
		// to the tips (10). Positive Side is screen-right when seen head-on.
		FVector Surface(float PathQ, float Side) const;
		// Contract the struck fold and return the surface point for the splash.
		FVector Hit(const FVector& LocalHit);
		void AdvanceFlinch(float DeltaSeconds);
		void ClearFlinch();

	private:
		struct FSkin
		{
			FVector2f Closed;
			FVector2f Open;
			FVector2f Pulse;
			FLinearColor Cover;
			FLinearColor Interior;
			float Inner;
			float Flush;
			float Glow;
			float Roughness;
		};

		FVector Weak = FVector::ZeroVector;
		float Lip = .47f;
		int32 WoundRing = INDEX_NONE;
		int32 WoundColumn = 0;
		float FlinchAge = 0.f;
		TArray<FSkin> Skin;
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FProcMeshTangent> Tangents;
		TArray<FColor> Colors;
		TArray<FVector2D> MaterialUV;
	};
}
