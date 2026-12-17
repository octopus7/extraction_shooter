#include "Retreat/RetreatBuilder.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Retreat/RetreatGardenActor.h"
#include "Retreat/RetreatGardenMesh.h"

void ARetreatBuilder::ClearGhost()
{
	if (LastPreviewTool == ERetreatTool::Passive) return;
	Projection->SetVisibility(false);
	LastPreviewTool = ERetreatTool::Passive;
	LastPieces.Reset();
	LastGarden.Reset();
	LastPathCells.Reset();
}

void ARetreatBuilder::UpdateGhost()
{
	const bool bGarden = Draft.GardenItem.IsSet();
	if (!ProjectionInstance || (!bGarden && Draft.PathCells.IsEmpty() && Draft.Pieces.IsEmpty()))
	{
		ClearGhost();
		return;
	}
	ProjectionInstance->SetScalarParameterValue(TEXT("Mode"), !Draft.Error.IsNone()         ? 1.f
	                                                          : Tool == ERetreatTool::Erase ? 2.f
	                                                                                        : 0.f);
	const bool SameTool = LastPreviewTool == Tool;
	Projection->SetVisibility(true);
	// Moving a snapped preview only updates the transform. Rebuild its shape when the
	// actual contents change, never build physics or spawn a persistent world actor.
	if (bGarden)
	{
		const auto& Item = Draft.GardenItem.GetValue();
		Projection->SetWorldTransform(Item.Transform());
		if (SameTool && LastGarden.IsSet() && LastGarden->Kind == Item.Kind && LastGarden->Position == Item.Position &&
		    LastGarden->Length == Item.Length)
			return;
		FProcMeshSection Section;
		ARetreatGardenActor::MakeSection(Item, Section);
		Projection->SetProcMeshSection(0, Section);
		Projection->ClearMeshSection(1);
	}
	else if (Draft.bPath)
	{
		Projection->SetWorldTransform(FTransform(FVector(0, 0, 2.)));
		if (SameTool && LastPathCells.Num() == Draft.PathCells.Num() && !LastPathCells.IsEmpty())
		{
			bool bSame = true;
			for (const auto& Cell : Draft.PathCells)
				if (!LastPathCells.Contains(Cell))
				{
					bSame = false;
					break;
				}
			if (bSame) return;
		}
		FProcMeshSection Soil, Stones;
		MakePathMesh(Soil, Stones, true);
		Projection->SetProcMeshSection(0, Soil);
		Projection->SetProcMeshSection(1, Stones);
	}
	else
	{
		Projection->SetWorldTransform(Draft.Plan.Transform());
		if (SameTool && LastPieces == Draft.Pieces) return;
		RetreatGarden::FMesh Shape;
		for (const auto& Part : Draft.Pieces)
			Shape.Box(Part.Center, Part.Size, FColor::White, Part.Rotation);
		Projection->SetProcMeshSection(0, Shape.Section);
		Projection->ClearMeshSection(1);
	}
	LastGarden = Draft.GardenItem;
	LastPathCells = Draft.PathCells;
	LastPieces = Draft.Pieces;
	LastPreviewTool = Tool;
}
