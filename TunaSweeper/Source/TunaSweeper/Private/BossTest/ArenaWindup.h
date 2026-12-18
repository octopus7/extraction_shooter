#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

// World-space shadows, foam and drifting grit for an attack's locked path.
// All quads share one draw call, with no collision or independent tick.
struct FArenaWindup
{
	explicit FArenaWindup(AActor& Owner, bool bHasRebounds = false);
	bool Guided() const { return bGuided; }
	void Clear();
	void Flush();
	void Boil(FVector Point, float Radius, float Charge, bool bFromBelow);
	void Spray(FVector Point, FVector Along, float Phase, float Strength, int32 Index);
	void Dash(FVector Start, FVector Forward, float Run, float Radius, float Charge);
	void Bubble(FVector Point, float Radius, float Charge);
	void Rebound(TConstArrayView<FVector> Path, float Lead, float Clock);

private:
	enum class EKind : uint8 { Foam, Bubble, Droplet, Haze };
	void Quad(FVector Center, FVector Along, double Width, double Depth, EKind Kind, FColor Tint, float Alpha);

	bool bGuided = false;
	int32 Count = 0;
	int32 Previous = 0;
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TArray<FVector> Positions;
	TArray<FVector2D> Data;
	TArray<FColor> Colors;
};
