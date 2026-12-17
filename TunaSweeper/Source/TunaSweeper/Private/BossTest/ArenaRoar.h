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
	void Kick(FRotator& View, float& Distance) const;
	void Tick(float DeltaSeconds);
	float Shake() const;

private:
	void Play(FVector Origin);
	TWeakObjectPtr<UAudioComponent> Voice;
	void Draw(UProceduralMeshComponent* Mesh);

	TWeakObjectPtr<UProceduralMeshComponent> Batch;
	TWeakObjectPtr<UMaterialInstanceDynamic> Lens;
	TArray<FVector> Strokes;
	TArray<FColor> Colors;
	TArray<FVector> Pressure;
	float Age = -1.f;
	bool bMint = false;
};
