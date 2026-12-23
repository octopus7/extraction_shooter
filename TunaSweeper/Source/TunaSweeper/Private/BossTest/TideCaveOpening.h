#pragma once

#include "CoreMinimal.h"

class ATentacleArenaMode;
class UMaterialInstanceDynamic;
class UNiagaraSystem;
class USoundBase;

// The live cave has one irreversible opening per encounter, independent of the chest.
struct FTideCaveOpening
{
	void Initialize(UWorld* World);
	void Advance(ATentacleArenaMode& Arena, float DeltaSeconds, const FVector& Player,
		FVector& Focus, float& Distance, FRotator& View);

private:
	float Time = 0.f;
	TWeakObjectPtr<UMaterialInstanceDynamic> Sun;
	TStrongObjectPtr<USoundBase> BreakSound, ImpactSound;
	TStrongObjectPtr<UNiagaraSystem> Dust, Smoke;
};
