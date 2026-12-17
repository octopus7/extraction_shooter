#include "Retreat/RetreatBuilder.h"

#include "Engine/World.h"
#include "Retreat/RetreatGardenActor.h"
#include "Retreat/RetreatSave.h"
#include "Retreat/RetreatSubsystem.h"

const TArray<FRetreatGardenItem>& ARetreatBuilder::Garden() const
{
	static const TArray<FRetreatGardenItem> Empty;
	return State ? State->Garden : Empty;
}

void ARetreatBuilder::ShowGarden(const FRetreatGardenItem& Item)
{
	if (auto* Placed = GetWorld()->SpawnActor<ARetreatGardenActor>())
	{
		Placed->Build(Item);
		GardenActors.Add(Item.Id, Placed);
	}
}

void ARetreatBuilder::ApplyGarden(const FRetreatGardenItem& Item, bool bRemove, bool bUndo)
{
	if (!bUndo)
	{
		auto& Edit = Remember();
		Edit.GardenItem = Item;
		Edit.bRemovedGarden = bRemove;
	}
	if (bRemove)
	{
		State->Garden.RemoveAll([&](const auto& Existing) { return Existing.Id == Item.Id; });
		if (auto* Old = GardenActors.Find(Item.Id); Old && IsValid(*Old)) (*Old)->Destroy();
		GardenActors.Remove(Item.Id);
	}
	else
	{
		State->Garden.Add(Item);
		ShowGarden(Item);
	}
	Wander.bCheckSpace = true;
	UpdateLawn();
	GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
}
