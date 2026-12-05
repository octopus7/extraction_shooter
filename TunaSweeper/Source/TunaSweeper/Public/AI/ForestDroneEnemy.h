#pragma once

#include "AI/TunaSweeperEnemyCharacter.h"
#include "ForestDroneEnemy.generated.h"

class AForestDroneLaserPod;
class UBoxComponent;
class UChildActorComponent;
class UParticleSystemComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMesh;

UCLASS(Blueprintable)
class TUNASWEEPER_API AForestDroneEnemy : public ATunaSweeperEnemyCharacter
{
	GENERATED_BODY()

public:
	AForestDroneEnemy();
	virtual bool UsesElevatedCursorAim() const override { return true; }
	virtual ETunaSweeperEnemyFireResult TryFireProjectileAt(AActor* TargetActor) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void StartDeathSequence() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone")
	TObjectPtr<UStaticMeshComponent> DroneBody;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone")
	TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone")
	TObjectPtr<UBoxComponent> ChassisHitBox;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone")
	TObjectPtr<UChildActorComponent> WeaponPodMount;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone|Crash")
	TObjectPtr<UParticleSystemComponent> CrashSparks;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Drone|Crash")
	TObjectPtr<UProceduralMeshComponent> CrashDischarge;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> CrashArcLight;

	/** Replacing the class also replaces the visual, muzzle, and firing behavior. */
	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	TSubclassOf<AForestDroneLaserPod> WeaponPodClass;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Flight", meta = (ClampMin = "70", Units = "cm"))
	float HoverHeight = 210.f;
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Flight", meta = (ClampMin = "0", Units = "cm"))
	float PatrolRadius = 225.f;

private:
	void UpdateFlight(float DeltaSeconds);
	void UpdateCrash(float DeltaSeconds);
	void UpdateCrashDischarge();
	void EmitCrashSmoke(bool bIgnition = false);
	void FinishCrash(const FHitResult* GroundHit);
	bool CanEngage(const AActor* Target, const AForestDroneLaserPod& Pod) const;
	AActor* FindVisibleTarget(const AForestDroneLaserPod& Pod) const;

	FTransform PatrolOrigin;
	float FlightSeconds = 0.f;
	float ScanDelay = 0.f;
	double AlertUntil = 0.0;
	TWeakObjectPtr<AActor> TrackedTarget;
	FVector CrashVelocity = FVector::ZeroVector;
	float CrashHeading = 0.f;
	float CrashSeconds = 0.f;
	float NextSmokeTime = 0.f;
	int32 LastDischargeStrike = INDEX_NONE;
	bool bCrashing = false;
};
