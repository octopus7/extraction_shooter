#include "Environment/ForestWaterContactSubsystem.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Environment/TunaSweeperShallowPuddleActor.h"
#include "StaticMeshResources.h"

namespace ForestWaterContact
{
	FIntPoint Cell(const FVector2D& P)
	{
		return FIntPoint(FMath::FloorToInt(P.X / 125.), FMath::FloorToInt(P.Y / 125.));
	}
}

void UForestWaterContactSubsystem::FSurface::Build(UStaticMeshComponent* Component)
{
	Mesh = Component;
	// Preserve the actual river bends in cooked builds too. The water surface meshes
	// retain CPU data. Index local-space triangles once, never trace against visual water.
	const UStaticMesh* Asset = Component->GetStaticMesh();
	const FStaticMeshRenderData* Render = Asset->GetRenderData();
	if (!Asset->bAllowCPUAccess || !Render || Render->LODResources.IsEmpty()) return;
	const FStaticMeshLODResources& LOD = Render->LODResources.Last();
	const FPositionVertexBuffer& Vertices = LOD.VertexBuffers.PositionVertexBuffer;
	if (!Vertices.GetNumVertices() || !LOD.IndexBuffer.GetNumIndices()) return;
	const FIndexArrayView Indices = LOD.IndexBuffer.GetArrayView();
	auto XY = [&](int32 Index)
	{
		const FVector3f P = Vertices.VertexPosition(Indices[Index]);
		return FVector2D(P.X, P.Y);
	};
	for (int32 i = 0; i + 2 < Indices.Num(); i += 3)
	{
		const FTriangle Triangle{XY(i), XY(i+1), XY(i+2)};
		const int32 Id = Triangles.Add(Triangle);
		FBox2D Box(ForceInit);
		Box += Triangle.A;
		Box += Triangle.B;
		Box += Triangle.C;
		const FIntPoint Min = ForestWaterContact::Cell(Box.Min), Max = ForestWaterContact::Cell(Box.Max);
		for (int32 X = Min.X; X <= Max.X; ++X)
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
				Cells.FindOrAdd(FIntPoint(X,Y)).Add(Id);
	}
}

bool UForestWaterContactSubsystem::FSurface::Covers(const FVector& Ground) const
{
	if (Triangles.IsEmpty()) return true; // Preserve the bounds check for proxy meshes without CPU data.
	const FVector2D P(Mesh->GetComponentTransform().InverseTransformPosition(Ground));
	const TArray<int32>* Candidates = Cells.Find(ForestWaterContact::Cell(P));
	if (!Candidates) return false;
	for (int32 Id : *Candidates)
	{
		const FTriangle& T = Triangles[Id];
		const double A = FVector2D::CrossProduct(T.B - T.A, P - T.A);
		const double B = FVector2D::CrossProduct(T.C - T.B, P - T.B);
		const double C = FVector2D::CrossProduct(T.A - T.C, P - T.C);
		if ((A >= 0 && B >= 0 && C >= 0) || (A <= 0 && B <= 0 && C <= 0)) return true;
	}
	return false;
}

void UForestWaterContactSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_DedicatedServer) return;

	// The last stretch of river is split between the mouth BP and a standalone mesh.
	// Exclude riverbeds, shoreline ribbons, underwater decorations and ground decals.
	static const FName SurfaceName(TEXT("WaterSurface"));
	static const FName GorgeName(TEXT("GorgeWaterSurface"));
	static const FName OuterRiverName(TEXT("SM_ForestOpenRiver"));
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		if (auto* Puddle = Cast<ATunaSweeperShallowPuddleActor>(*It)) Puddles.Add(Puddle);
		if (const auto* River = Cast<AStaticMeshActor>(*It))
		{
			UStaticMeshComponent* Mesh = River->GetStaticMeshComponent();
			if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == OuterRiverName)
				Surfaces.AddDefaulted_GetRef().Build(Mesh);
			continue;
		}
		if (!It->GetClass()->GetName().StartsWith(TEXT("BP_ForestWater_"))) continue;
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if ((Mesh->GetFName() == SurfaceName || Mesh->GetFName() == GorgeName) && Mesh->GetStaticMesh())
				Surfaces.AddDefaulted_GetRef().Build(Mesh);
		}
	}
}

bool UForestWaterContactSubsystem::FindSurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ) const
{
	for (const FSurface& Entry : Surfaces)
	{
		const UStaticMeshComponent* Surface = Entry.Mesh.Get();
		if (!Surface || !Surface->IsVisible() || Surface->bHiddenInGame || Surface->GetOwner()->IsHidden()) continue;
		const FBoxSphereBounds& Bounds = Surface->Bounds;
		const double Depth = Bounds.Origin.Z - Ground.Z;
		if (Depth < MinimumDepth || Depth > 400.0 || !Bounds.GetBox().IsInsideOrOnXY(Ground)) continue;
		if (!Entry.Covers(Ground)) continue;
		OutSurfaceZ = Bounds.Origin.Z;
		return true;
	}
	return false;
}

bool UForestWaterContactSubsystem::FindPuddle(const FVector& Ground, double& OutSurfaceZ) const
{
	for (const auto& Weak : Puddles)
	{
		const ATunaSweeperShallowPuddleActor* Puddle = Weak.Get();
		if (!Puddle || Puddle->IsHidden() || !Puddle->GetSurface() || !Puddle->GetSurface()->IsVisible() ||
			Puddle->GetSurface()->bHiddenInGame || !Puddle->ContainsGroundPoint(Ground)) continue;
		OutSurfaceZ = Puddle->GetActorLocation().Z;
		return true;
	}
	return false;
}
