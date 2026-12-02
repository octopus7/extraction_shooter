#pragma once

#include "Blueprint/DragDropOperation.h"
#include "CoreMinimal.h"
#include "UI/TunaSweeperItemStackTileItemObject.h"
#include "TunaSweeperItemDragDropOperation.generated.h"

UCLASS(BlueprintType)
class TUNASWEEPER_API UTunaSweeperItemDragDropOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	// Guided drops are resolved only by the highlighted tile, never by a parent panel's fallback target.
	bool bVRTrainingGuidedDrop = false;
	bool IsVRTrainingGuidedDrop() const;

	UPROPERTY(BlueprintReadWrite, Category = "TunaSweeper|Item Drag")
	FTunaSweeperItemStackTileData TileData;

	UPROPERTY(BlueprintReadWrite, Category = "TunaSweeper|Item Drag")
	FTunaSweeperItemSlotReference HoveredSlotReference;

	UPROPERTY(BlueprintReadWrite, Category = "TunaSweeper|Item Drag")
	bool bHasHoveredSlotReference = false;
};
