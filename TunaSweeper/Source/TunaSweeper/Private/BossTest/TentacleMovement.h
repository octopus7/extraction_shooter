#pragma once

#include "TentacleArm.h"
#include "TentacleBreach.h"
#include "TentacleTongue.h"

// The arena pivot is stationary. Each tip has its own bearing around it,
// so the shoulder can rotate without dragging the planted suction cups.
struct FTentacleStance
{
	struct FFoot
	{
		float Bearing = 180;
		float Turn = 0;
		float Progress = 1;
		float Duration = 1;

		float Angle() const;
		float Arch(float Lead = 0) const;
	};

	FFoot Feet[6];
	float ShoulderYaw = 180;
	float Shift = 0;
	float Heave = 0;

	void Reset(float Heading);
	uint8 Advance(float DeltaSeconds, float Heading, bool bCanStep, uint8 Occupied);

private:
	int32 NextTripod = 0;
	float Speed = 0;
};

// A front arm dives below the water, travels out of sight and emerges at
// a fixed point. The same six arms, skin, suckers and reflection stay in use.
struct FTentacleDive
{
	static constexpr float Warning = 1.38f;
	static constexpr float Duration = 2.95f;
	static constexpr float Radius = 155.f;
	FVector Target = FVector::ZeroVector;
	int32 Arm = INDEX_NONE;
	float Time = 0.f;
	float Interrupted = 0.f;
	void Pose(FVector (&Knots)[7]) const;
};

struct FTentacleRig
{
	FTentacleDive Dive;
	FTentacleBreach Breach;
	TentacleArm::FRig Arms[6];
	TentacleTongue::FRig Tongue;
	FTentacleStance Stance;
	float LastBlink = -1;
	float LookY = 0;
	float LookZ = 0;
	float EyeTime = 0;

	FVector PoseArm(UProceduralMeshComponent* Mesh, int32 Index, const FTransform& Head,
		float Age, bool bEntering, float Droop, float Life, float Attack, float Lift, const FVector& Target);
};
