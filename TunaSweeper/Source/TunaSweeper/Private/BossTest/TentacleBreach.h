#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;
struct FMireWake;

// Seconds since the player crossed the nest threshold. The planted arm tips
// and the splashes share one local space, frozen at the start of the breach.
struct FTentacleBreach
{
	static constexpr float Duration = 2.48f;
	static constexpr float BreakSurface = 1.25f;
	static constexpr float Crest = 1.58f;

	struct FHead
	{
		float Lift, Reach, Pitch, Roll, Stretch, Open;
	};

	void Begin(float Yaw);
	uint8 Advance(float Elapsed, UProceduralMeshComponent* Spray, FMireWake* Water);
	void Brace(int32 Arm, FVector (&Knots)[7]) const;
	static FHead HeadAt(float Elapsed);
	static float Recoil(float Elapsed);

private:
	struct FSheets
	{
		TArray<FVector> Vertices;
		TArray<FColor> Colors;
	};
	void DrawSpray(UProceduralMeshComponent* Spray, FSheets& Batch, int32 Section);
	FVector ToNest(FVector Point, int32 Arm) const;

	FQuat Rotation = FQuat::Identity;
	float Time = -1.f;
	FSheets Jets, Curtain;
};
