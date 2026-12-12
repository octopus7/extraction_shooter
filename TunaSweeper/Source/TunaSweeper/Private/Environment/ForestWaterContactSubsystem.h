#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ForestWaterContactSubsystem.generated.h"

class ATunaSweeperShallowPuddleActor;
class UStaticMeshComponent;

/**
 * Caches the forest's non-colliding water surfaces so grounded actors can query
 * the water height at a contact point without running an extra physics trace.
 */
UCLASS()
class UForestWaterContactSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	/** The solid floor clips the non-colliding water planes at banks and bridges. */
	bool FindSurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ) const;
	bool FindPuddle(const FVector& Ground, double& OutSurfaceZ) const;

private:
	struct FSurface
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		struct FTriangle { FVector2D A, B, C; };
		TArray<FTriangle> Triangles;
		TMap<FIntPoint, TArray<int32>> Cells;
		void Build(UStaticMeshComponent* Component);
		bool Covers(const FVector& Ground) const;
	};
	TArray<FSurface> Surfaces;
	TArray<TWeakObjectPtr<ATunaSweeperShallowPuddleActor>> Puddles;
};
