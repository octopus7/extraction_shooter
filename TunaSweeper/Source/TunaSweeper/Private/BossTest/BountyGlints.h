#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;

struct FBountyGlints
{
	void Initialize(AActor* Owner);
	void Tick(float TimeFromImpact, float OpeningTime);

private:
	TWeakObjectPtr<UProceduralMeshComponent> Batch;
	TArray<FVector> Points;
	TArray<FColor> Colors;
};
