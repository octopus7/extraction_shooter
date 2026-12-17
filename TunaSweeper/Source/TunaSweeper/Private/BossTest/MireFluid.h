#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

// A single translucent draw for a collection of drops, strings and sheets.
// Positions are boss-local. UV.x wraps a ring, UV.y travels with the liquid.
struct FMireFluid
{
	struct FNode
	{
		FVector Point;
		float Radius;
		float Alpha = 1.f;
	};
	enum class ESurface : uint8 { Drop = 0, Stream = 64, Film = 128, Air = 192, Fleck = 255 };

	void Begin();
	void Tube(TConstArrayView<FNode> Knots, int32 Sides = 10, float Flow = 0.f, float Swirl = 0.f);
	void Drop(FVector Center, FVector HalfAxis, float Radius, float Alpha = 1.f, ESurface Surface = ESurface::Drop);
	void Sheet(int32 Rows, int32 Sides, ESurface Surface, float Phase, float Opacity,
		TFunctionRef<FVector(float,float)> Sample);
	void Finish(UProceduralMeshComponent* Mesh);

private:
	void Connect(int32 Start, int32 Rows, int32 Sides);
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<FVector2D> UV;
	TArray<FColor> Colors;
	TArray<FIntPoint> Layout;
	TArray<FIntPoint> Previous;
};
