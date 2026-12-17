#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RetreatHouse.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FRetreatPlan;

/** Disposable presentation of a single saved building. Local +Z = 0 is the foundation datum. */
UCLASS(NotBlueprintable, Transient)
class ARetreatHouse : public AActor
{
	GENERATED_BODY()

public:
	ARetreatHouse();
	void Build(const FRetreatPlan& Plan);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FDoor
	{
		TWeakObjectPtr<UBoxComponent> Leaf;
		FVector Center;
		float ClosedYaw;
		float Angle = 0.f;
	};

	UBoxComponent* Collider(FVector Center, FVector Size);
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Geometry;
	UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
	UPROPERTY() TObjectPtr<UMaterialInterface> Glass;
	TArray<FDoor> Doors;
};
