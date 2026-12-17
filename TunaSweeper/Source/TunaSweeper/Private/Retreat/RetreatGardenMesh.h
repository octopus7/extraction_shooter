#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace RetreatGarden
{
	// Geometry is local to the item. Placement shading reads face coordinates in cm
	// from UV0 and the full rectangular face dimensions from UV1 (zero for triangles).
	struct FMesh
	{
		FProcMeshSection Section;

		void Box(FVector Center, FVector FullSize, FColor Srgb, FQuat Rotation = FQuat::Identity);
		// Supply vertices so (B - A) x (C - A) points outwards.
		void Triangle(FVector A, FVector B, FVector C, FColor Srgb);
	};

	void BuildFence(FMesh& Mesh, double Length, uint32 Seed);
	void BuildBed(FMesh& Mesh, uint32 Seed);
	void BuildBush(FMesh& Mesh, uint32 Seed);
	void BuildFlowers(FMesh& Mesh, uint32 Seed);
}
