#pragma once

#include "MireFragments.h"

class USoundBase;
class UStaticMeshComponent;
class UNiagaraComponent;

// The authored pillars have separate ornamental meshes and query cylinders.
// Pair them once. A single change counter invalidates attack visibility caches.
struct FMireCover
{
	static constexpr float MaxHealth = 120.f;
	static constexpr float Radius = 94.f;
	static constexpr float RegrowAfter = 9.f;
	static constexpr float RiseSeconds = 1.15f;
	struct FRock
	{
		TWeakObjectPtr<AActor> Blocker;
		TWeakObjectPtr<UStaticMeshComponent> Stone;
		FTransform Rest;
		float SinkDepth;
		float Health = MaxHealth;
		float SinceBreak = 0.f;
		float KnockLeft = 0.f;
		float KnockStrength = 0.f;
		FVector Hinge = FVector::RightVector;
		TWeakObjectPtr<UNiagaraComponent> Dust;
		TWeakObjectPtr<UProceduralMeshComponent> Cracks;

		void BuildCracks();
		void ShowWear() const;
	};
	TArray<FRock> Rocks;
	uint32 Revision = 0;

	void Initialize(UWorld* World);
	void Reset();
	void Damage(AActor* Blocker, float Amount, FMireWake& Wake, const FVector& Source);
	void StrikeArea(const FVector& Point, float Range, float Amount, FMireWake& Wake);
	void Advance(float DeltaSeconds, const APawn& Player, FMireWake& Wake);
	void DropStone(FVector Ceiling, bool bLarge) { Shards.DropStone(Ceiling, bLarge); }

private:
	void SetHeight(const FRock& Rock, float Height) const;
	void Restore(FRock& Rock);
	TStrongObjectPtr<USoundBase> StoneSound;
	FMireFragments Shards;
};
