#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;

// The curved draw ends at the first centre of the telegraphed capsule.
// Mesh placement, the swept hit and the two pillar tests use the same line.
namespace MantisPunch
{
	constexpr float ClamRadius = 184.f;
	constexpr float SwingStart = 456.f;
	constexpr float ExtendedX = 525.f;
	constexpr float ExtendedY = -76.f;
	constexpr float Aligned = .70f;

	inline float CenterX(float Punch)
	{
		const float T = FMath::Clamp((Punch - Aligned) / (1.f - Aligned), 0.f, 1.f);
		return FMath::Lerp(SwingStart, ExtendedX, T);
	}
}

// Age is continuous time in seconds. Roar is phase progress, or -1 when idle.
// The remaining channels are weights in [0,1].
struct FMantisPose
{
	float Age = 0;
	float Windup = 0;
	float Punch = 0;
	float Open = 0;
	float Drum = 0;
	float Dash = 0;
	float Impact = 0;
	float Life = 1;
	float Defeat = 0;
	float Roar = -1.f;
};

// The actor owns all registered components. Positions, including the two hit
// anchors, are relative to its root, with the floor at Z=0 and +X forward.
struct FMantisRig
{
	void Build(AActor* Owner);
	void Pose(const FMantisPose& P);
	FVector PearlLocation() const { return PearlCenter; }
	FVector ClamLocation() const { return ClamCenter; }
	FVector RoarLocation() const { return Mouth; }

private:
	struct FLink
	{
		UProceduralMeshComponent* Upper;
		UProceduralMeshComponent* Lower;
	};

	UProceduralMeshComponent* Body;
	UProceduralMeshComponent* Throat;
	UProceduralMeshComponent* Tail;
	UProceduralMeshComponent* Eyes[2];
	UProceduralMeshComponent* Brows[2];
	UProceduralMeshComponent* Whiskers;
	UProceduralMeshComponent* Shell[2];
	UProceduralMeshComponent* Pearl;
	UProceduralMeshComponent* Pincer;
	FLink Arms[2];
	FLink Legs[8];
	FVector ClamCenter = FVector::ZeroVector;
	FVector PearlCenter = FVector::ZeroVector;
	FVector Mouth = FVector::ZeroVector;
	TArray<FVector> WhiskerPositions;
	TArray<FVector> WhiskerNormals;
};
