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
	void SetBuildView(bool bEditing, bool bUpper);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FDoor
	{
		TWeakObjectPtr<UBoxComponent> Leaf;
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		FVector Center;
		float ClosedYaw;
		float Angle = 0.f;
		TArray<FColor> OriginalColors;
	};

	UBoxComponent* Collider(FVector Center, FVector Size);
	void BuildUpper(const FRetreatPlan& Plan);
	void ShowUpper(bool bVisible);
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Geometry;
	UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
	UPROPERTY() TObjectPtr<UMaterialInterface> Glass;
	TArray<FDoor> Doors;
	TArray<FColor> OriginalColors;
	TSet<FIntPoint> Interior;
	bool bEditingView = false;
	bool bUpperVisible = true;
};
