#pragma once

#include "Weapon/TunaSweeperProjectile.h"
#include "ForestDroneBolt.generated.h"

UCLASS(Blueprintable)
class TUNASWEEPER_API AForestDroneBolt : public ATunaSweeperProjectile
{
	GENERATED_BODY()

public:
	AForestDroneBolt();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Drone|Pulse")
	TSoftObjectPtr<UMaterialInterface> BoltMaterial;

private:
	UFUNCTION()
	void OnFlightStopped(const FHitResult& Hit);
};
