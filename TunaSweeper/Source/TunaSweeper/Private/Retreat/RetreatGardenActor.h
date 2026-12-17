#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RetreatGardenActor.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;
struct FProcMeshSection;
struct FRetreatGardenItem;

/** Presentation of one saved outdoor item. Only fences obstruct movement. */
UCLASS(NotBlueprintable, Transient)
class ARetreatGardenActor : public AActor
{
	GENERATED_BODY()

public:
	ARetreatGardenActor();
	void Build(const FRetreatGardenItem& Item);
	static void MakeSection(const FRetreatGardenItem& Item, FProcMeshSection& Out);

private:
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Geometry;
	UPROPERTY() TObjectPtr<UBoxComponent> FenceCollision;
};
