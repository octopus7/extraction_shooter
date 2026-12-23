#pragma once

#include "MireSurface.h"

struct FMireWake;
class UInstancedStaticMeshComponent;

// One slot per impact, with a fixed topology reused across volleys. The two
// renderers have independent pools so gunfire cannot evict collapsing rocks.
struct FMireFragments
{
	void Initialize(UProceduralMeshComponent* InMesh);
	void InitializeRocks(UWorld* World);
	void Tear(const FVector& Point, const FVector& Normal, const FVector& Shot);
	void Shatter(const FVector& Center, bool bBreak);
	void DropStone(const FVector& Ceiling, bool bLarge);
	void Advance(float DeltaSeconds, FMireWake& Wake);
	void Reset();

private:
	struct FPiece
	{
		FVector Origin, Velocity, Spin;
		float Radius, Stretch, AngularSpeed, Travel, Phase;
	};
	struct FBurst
	{
		TArray<FPiece> Pieces;
		float Age = 0;
		float End = 0;
	};
	struct FStoneBatch
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
		TArray<FTransform> Poses;
		FBoxSphereBounds Bounds = FBoxSphereBounds(ForceInit);
		void Flush();
	};
	FStoneBatch Stones[2];
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	MireSurface::FSurface Surface;
	FBurst Bursts[8];
	FRandomStream Random{71359};
	void Emit(FVector Origin, FVector Outward, bool bStone, bool bBreak, bool bFalling = false);
};
