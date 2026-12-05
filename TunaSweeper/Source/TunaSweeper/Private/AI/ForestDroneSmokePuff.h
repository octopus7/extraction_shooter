#pragma once

#include "GameFramework/Actor.h"
#include "ForestDroneSmokePuff.generated.h"

class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** A short-lived wisp left at the damaged motor's world position. */
UCLASS(NotPlaceable, Transient)
class AForestDroneSmokePuff : public AActor
{
	GENERATED_BODY()

public:
	AForestDroneSmokePuff();
	virtual void Tick(float DeltaSeconds) override;
	void IlluminateEdge(const FVector& LightLocation);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialBillboardComponent> SmokeBillboard;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SmokeMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> EdgeMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> ArcLitSmokeEdge;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EdgeInstance;

	FVector Drift = FVector::ZeroVector;
	float Age = 0.f;
};
