#pragma once

#include "GameFramework/Actor.h"
#include "ForestDroneSmokePuff.generated.h"

class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;

/** A short-lived wisp left at the damaged motor's world position. */
UCLASS(NotPlaceable, Transient)
class AForestDroneSmokePuff : public AActor
{
	GENERATED_BODY()

public:
	AForestDroneSmokePuff();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialBillboardComponent> SmokeBillboard;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SmokeMaterial;

	FVector Drift = FVector::ZeroVector;
	float Age = 0.f;
};
