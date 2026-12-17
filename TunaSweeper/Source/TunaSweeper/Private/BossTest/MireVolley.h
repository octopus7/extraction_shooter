#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UProceduralMeshComponent;

struct FMireVolley
{
	static constexpr float Duration = 2.65f;

	void Begin();
	void Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, const FTransform& Head, float Time);
	void Reset(UProceduralMeshComponent* Mesh);

private:
	struct FSeed
	{
		FVector Target = FVector::ZeroVector;
		FVector Start = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		double Gravity = 0.;
		float ImpactTime = -1.f;
		bool bNearMiss = false;

		FVector Position(float Age) const
		{
			return Start + Velocity * Age - FVector(0, 0, .5 * Gravity * Age * Age);
		}
	};

	static constexpr int32 SeedCount = 3;
	FSeed Seeds[SeedCount];
	FTransform LastHead = FTransform::Identity;
	FVector LastPlayer = FVector::ZeroVector;
	float LastTime = -1.f;
	int32 FirstAttackId = 0;
};
