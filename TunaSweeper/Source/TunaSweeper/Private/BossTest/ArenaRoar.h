#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

// One reusable, cosmetic pressure wave per encounter. The world owns the
// mesh so it can finish even as the boss moves away from the emission point.
struct FArenaRoar
{
	void Initialize(UWorld* World, bool bSwamp);
	void Reset();
	static constexpr float RoarSeconds = 1.52f;
	void Cue(float Before, float Now, FVector Mouth);
	// Visual recoil only. The recovery vocal follows the boss's own animation.
	void Retort(FVector Mouth, FVector Forward);
	void Kick(FRotator& View, float& Distance) const;
	void Tick(float DeltaSeconds);
	float Shake() const;

private:
	void Play(FVector Origin, FVector Direction = FVector::ZeroVector);
	TWeakObjectPtr<UAudioComponent> Voice;
	void Draw(UProceduralMeshComponent* Mesh);
	void DrawDrops(UProceduralMeshComponent* Mesh);

	TWeakObjectPtr<UProceduralMeshComponent> Batch;
	TWeakObjectPtr<UMaterialInstanceDynamic> Lens;
	TArray<FVector> Strokes;
	TArray<FColor> Colors;
	TArray<FVector> Pressure;
	TArray<FVector> Drops;
	TArray<FColor> Mist;
	FVector RetortDirection = FVector::ZeroVector;
	float Age = -1.f;
	bool bMint = false;
};
