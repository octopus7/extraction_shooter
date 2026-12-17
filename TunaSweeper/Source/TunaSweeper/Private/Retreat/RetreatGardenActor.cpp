#include "Retreat/RetreatGardenActor.h"

#include "Components/BoxComponent.h"
#include "Materials/MaterialInterface.h"
#include "Retreat/RetreatGardenMesh.h"
#include "Retreat/RetreatLayout.h"
#include "UObject/ConstructorHelpers.h"

namespace RetreatGarden
{
	static void Vertex(FProcMeshSection& Section, FVector P, FVector N, FVector U, FColor Color, FVector2D UV,
	                   FVector2D Dimensions = FVector2D::ZeroVector)
	{
		auto& V = Section.ProcVertexBuffer.AddDefaulted_GetRef();
		V.Position = P;
		V.Normal = N;
		V.Tangent = FProcMeshTangent(U, false);
		V.Color = Color;
		V.UV0 = UV;
		V.UV1 = Dimensions;
		Section.SectionLocalBox += P;
	}

	void FMesh::Triangle(FVector A, FVector B, FVector C, FColor Srgb)
	{
		FVector U = B - A;
		const FVector AC = C - A;
		FVector N = U ^ AC;
		if (!N.Normalize() || !U.Normalize()) return;
		const FColor Tint = FLinearColor::FromSRGBColor(Srgb).ToFColor(false);
		const uint32 Base = Section.ProcVertexBuffer.Num();
		Vertex(Section, A, N, U, Tint, FVector2D::ZeroVector);
		Vertex(Section, B, N, U, Tint, {(B - A) | U, 0.});
		Vertex(Section, C, N, U, Tint, {AC | U, AC | (N ^ U)});
		Section.ProcIndexBuffer.Append({Base, Base + 2, Base + 1});
	}

	void FMesh::Box(FVector Center, FVector FullSize, FColor Srgb, FQuat Rotation)
	{
		if (FullSize.GetMin() <= 0.) return;
		const FColor Tint = FLinearColor::FromSRGBColor(Srgb).ToFColor(false);
		const FVector X = Rotation.GetAxisX(), Y = Rotation.GetAxisY(), Z = Rotation.GetAxisZ();
		auto Face = [&](FVector N, FVector U, double Depth, double Width, double Height)
		{
			const FVector Along = U * Width;
			const FVector Across = (N ^ U) * Height;
			const FVector A = Center + (N * Depth - Along - Across) * .5;
			const FVector2D Size(Width, Height);
			const uint32 Base = Section.ProcVertexBuffer.Num();
			Vertex(Section, A, N, U, Tint, FVector2D::ZeroVector, Size);
			Vertex(Section, A + Along, N, U, Tint, {Width, 0.}, Size);
			Vertex(Section, A + Along + Across, N, U, Tint, Size, Size);
			Vertex(Section, A + Across, N, U, Tint, {0., Height}, Size);
			Section.ProcIndexBuffer.Append({Base, Base + 2, Base + 1, Base, Base + 3, Base + 2});
		};
		Face(X, Y, FullSize.X, FullSize.Y, FullSize.Z);
		Face(-X, -Y, FullSize.X, FullSize.Y, FullSize.Z);
		Face(Y, -X, FullSize.Y, FullSize.X, FullSize.Z);
		Face(-Y, X, FullSize.Y, FullSize.X, FullSize.Z);
		Face(Z, X, FullSize.Z, FullSize.X, FullSize.Y);
		Face(-Z, X, FullSize.Z, FullSize.X, FullSize.Y);
	}
}

ARetreatGardenActor::ARetreatGardenActor()
{
	Geometry = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Garden"));
	SetRootComponent(Geometry);
	Geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Geometry->SetGenerateOverlapEvents(false);
	Geometry->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Tint(
	    TEXT("/Game/Prototype/M_Voxel_VertexColor.M_Voxel_VertexColor"));
	Geometry->SetMaterial(0, Tint.Object);
}

void ARetreatGardenActor::MakeSection(const FRetreatGardenItem& Item, FProcMeshSection& Out)
{
	// The draft may not have its final ID yet. Use the horizontal position in whole cm.
	const uint32 XY = HashCombine(GetTypeHash(FMath::RoundToInt32(Item.Position.X)),
	                              GetTypeHash(FMath::RoundToInt32(Item.Position.Y)));
	const uint32 Seed = HashCombine(XY, static_cast<uint32>(Item.Kind));
	RetreatGarden::FMesh Mesh;
	switch (Item.Kind)
	{
	case ERetreatGarden::Fence:
		RetreatGarden::BuildFence(Mesh, Item.Length, Seed);
		break;
	case ERetreatGarden::Bed:
		RetreatGarden::BuildBed(Mesh, Seed);
		break;
	case ERetreatGarden::Bush:
		RetreatGarden::BuildBush(Mesh, Seed);
		break;
	case ERetreatGarden::Flowers:
		RetreatGarden::BuildFlowers(Mesh, Seed);
		break;
	}
	Out = MoveTemp(Mesh.Section);
}

void ARetreatGardenActor::Build(const FRetreatGardenItem& Item)
{
	SetActorTransform(Item.Transform());
	FProcMeshSection Section;
	MakeSection(Item, Section);
	Geometry->SetProcMeshSection(0, Section);
	if (Item.Kind != ERetreatGarden::Fence)
	{
		if (FenceCollision)
		{
			FenceCollision->DestroyComponent();
			FenceCollision = nullptr;
		}
		return;
	}

	if (!FenceCollision)
	{
		FenceCollision = NewObject<UBoxComponent>(this);
		FenceCollision->SetupAttachment(Geometry);
		FenceCollision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		FenceCollision->SetGenerateOverlapEvents(false);
		FenceCollision->SetCanEverAffectNavigation(false);
	}
	const FVector Extent = Item.HalfSize();
	FenceCollision->SetBoxExtent(Extent, false);
	FenceCollision->SetRelativeLocation(FVector(0, 0, Extent.Z));
	if (!FenceCollision->IsRegistered()) FenceCollision->RegisterComponent();
}
