#pragma once

#include "GameFramework/Actor.h"
#include "ForestDroneLaserPod.generated.h"

class ATunaSweeperProjectile;
class USceneComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** Swappable underbody module. Its muzzle is local to the module, independent of the airframe. */
UCLASS(Blueprintable)
class TUNASWEEPER_API AForestDroneLaserPod : public AActor
{
	GENERATED_BODY()

public:
	AForestDroneLaserPod();
	FVector GetMuzzleLocation() const;
	bool IsReadyToFire() const;
	bool TryFire(APawn& Shooter, const FVector& AimPoint);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UFUNCTION(BlueprintNativeEvent, Category = "Drone|Pod")
	bool EmitShot(APawn* Shooter, FVector AimPoint);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone|Pod")
	TObjectPtr<UStaticMeshComponent> PodMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone|Pod")
	TObjectPtr<USceneComponent> Muzzle;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Pod")
	TSoftObjectPtr<UStaticMesh> MeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Pod")
	TSubclassOf<ATunaSweeperProjectile> BoltClass;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Pod")
	TSoftObjectPtr<USoundBase> ShotSound;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Pod", meta = (ClampMin = "0.05", Units = "s"))
	float ShotInterval = 0.82f;

private:
	double NextShotTime = 0.0;
};
