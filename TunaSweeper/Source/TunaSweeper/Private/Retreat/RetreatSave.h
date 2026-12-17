#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Retreat/RetreatLayout.h"
#include "RetreatSave.generated.h"

UCLASS()
class URetreatSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	int32 SlotIndex = INDEX_NONE;

	UPROPERTY()
	FName BuildFlavor;

	UPROPERTY()
	TSet<FName> ClearedIds;

	UPROPERTY()
	TArray<FRetreatPlan> Buildings;

	UPROPERTY()
	TMap<FIntPoint, ERetreatPath> Paths;

	UPROPERTY()
	TArray<FRetreatGardenItem> Garden;

	static FString FilePath(int32 Slot);
	static bool Exists(int32 Slot);
	static bool Delete(int32 Slot);
	static URetreatSave* Load(int32 Slot);
	bool Write();
};
