#pragma once

#include "CoreMinimal.h"

class ACameraActor;
class APlayerController;

// Per-encounter framing state. Retain the last point during withdrawal so
// the camera never follows the tongue or glove back into the boss.
struct FBossWeakPointView
{
	void Apply(ACameraActor& Camera, APlayerController& Controller, const TOptional<FVector>& Target,
		const FVector& Player, const FRotator& Rotation, FVector Focus, float Distance, float DeltaSeconds);

private:
	float Progress = 0.f;
	FVector Anchor = FVector::ZeroVector;
};
