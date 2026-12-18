#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UProceduralMeshComponent;

struct FMireVolley
{
	static constexpr float Duration = 2.65f;
	static constexpr float AfterVolley = 1.25f;

	void Begin();
	void Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, const FTransform& Head, float Time);
	void Reset(UProceduralMeshComponent* Mesh);
	bool IsCoasting() const { return LastTime >= Duration; }
	float CoastTime(float Step) const { return FMath::Min(LastTime+Step,Duration+AfterVolley); }

private:
	struct FSeed
	{
		FVector Target = FVector::ZeroVector;
		FVector Start = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		double Gravity = 0.;
		float DropStart = -1.f;
		FVector Pillar = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Support;
		float TurnSeconds = 0.f;
		double TurnRate = 0.;
		float RollStart = -1.f;
		double RollDistance = 0.;
		bool bRebounded = false;
		float ImpactTime = -1.f;
		bool bNearMiss = false;

		FVector Position(float Age) const;
		FVector VelocityAt(float Age) const;
		void RoundPillar(const FVector& Nest, int32 Index);
	};

	static constexpr int32 SeedCount = 3;
	FSeed Seeds[SeedCount];
	FTransform LastHead = FTransform::Identity;
	FVector LastPlayer = FVector::ZeroVector;
	float LastTime = -1.f;
	int32 FirstAttackId = 0;
};
