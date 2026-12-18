#pragma once

#include "TentacleArm.h"
#include "TentacleBreach.h"
#include "TentacleModel.h"
#include "TentacleTongue.h"

// Negative time is the windup. Zero is shared with the damage and splash cue.
struct FTentacleWhip
{
	FVector Shoulder, Target, Along, Across;
	double Reach;
	static double Coil(double U, double SecondsFromImpact);
	FVector Knot(int32 Joint, double SecondsFromImpact) const;
};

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

// A short fixation and swallow carried through tracking, not an attack state.
struct FTentacleWatch
{
	float Clock = 0, Cycle = 0, Blend = 0;
	float Draw = 0, Twitch = 0, Lock = 0, Hold = 0, Swallow = 0;
	float Gaze = 0, Follow = 0;
	void Advance(float Dt, bool bWatching, float Target);
	float Tension(int32 Arm, float Along) const;
};

// One weight transfer per burst. The mantle leads, then the far elbows
// take the load without changing the heading or the planted tips.
struct FTentacleFlinch
{
	FVector Push = FVector::ZeroVector;
	float Age = 1.f;
	float Side = 0.f;
	float Force = 0.f;
	void Hit(const FTransform& Head, const FVector& Point, const FVector& Direction, float Damage);
	float Weight(float Delay = 0.f) const;
};

struct FTentacleRetort
{
	static constexpr float Peak = .36f;
	float Gather = 0, Open = 0, Turn = 0, Tuck = 0;
	static FTentacleRetort At(float Elapsed);
};

struct FTentacleRig
{
	FTentacleDive Dive;
	FTentacleBreach Breach;
	uint8 EntryContacts = 0;
	TentacleArm::FRig Arms[6];
	TentacleTongue::FRig Tongue;
	FTentacleStance Stance;
	FTentacleWatch Watch;
	FTentacleFlinch Flinch;
	int32 Recoveries = 0;
	float LastBlink = -1;
	TentacleModel::FEyeState Eyes;
	TentacleModel::FMaw Jaw;
	float EyeTime = 0;

	FVector PoseArm(UProceduralMeshComponent* Mesh, int32 Index, const FTransform& Head,
		float Age, bool bEntering, float Droop, float Life, float Attack, float SecondsFromImpact, const FVector& Target);
};
