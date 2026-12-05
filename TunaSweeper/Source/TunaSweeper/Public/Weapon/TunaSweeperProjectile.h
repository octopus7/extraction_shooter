#pragma once

#include "CoreMinimal.h"
#include "Combat/TunaSweeperBurnTypes.h"
#include "GameFramework/Actor.h"
#include "TunaSweeperProjectile.generated.h"

class UProjectileMovementComponent;
class UPrimitiveComponent;
class UTunaSweeperVisionSubjectComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USphereComponent;
class UStaticMeshComponent;

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API ATunaSweeperProjectile : public AActor
{
	GENERATED_BODY()

public:
	ATunaSweeperProjectile();
	virtual void Tick(float DeltaSeconds) override;

	void SetDamageAmount(float InDamageAmount) { DamageAmount = FMath::Max(0.0f, InDamageAmount); }
	float GetDamageAmount() const { return DamageAmount; }
	void SetPenetrationTier(int32 InTier) { PenetrationTier = FMath::Clamp(InTier, 0, 4); }
	int32 GetPenetrationTier() const { return PenetrationTier; }
	UFUNCTION(BlueprintCallable, Category = "Projectile|Burn")
	void SetBurnSpec(const FTunaSweeperBurnSpec& InBurnSpec) { BurnSpec = InBurnSpec; BurnSpec.Normalize(); }
	const FTunaSweeperBurnSpec& GetBurnSpec() const { return BurnSpec; }
	void SetBurnApplicationId(const FGuid& InApplicationId)
	{
		BurnApplicationId = InApplicationId.IsValid() ? InApplicationId : FGuid::NewGuid();
	}
	const FGuid& GetBurnApplicationId() const { return BurnApplicationId; }
	void SetImpactProfileId(FName InImpactProfileId) { ImpactProfileId = InImpactProfileId; }
	FName GetImpactProfileId() const { return ImpactProfileId; }
	void SetHitEffectId(FName InHitEffectId) { HitEffectId = InHitEffectId; }
	FName GetHitEffectId() const { return HitEffectId; }
	void SetAimIntent(
		AActor* InAimIntentActor,
		UPrimitiveComponent* InAimIntentComponent,
		const FVector& InAimIntentWorldPoint,
		bool bInHasAimIntentWorldPoint);
	bool IsAimIntentFor(const AActor* Actor) const { return Actor && AimIntentActor.Get() == Actor; }
	UPrimitiveComponent* GetAimIntentComponent() const { return AimIntentComponent.Get(); }
	const FVector& GetAimIntentWorldPoint() const { return AimIntentWorldPoint; }
	bool HasAimIntentWorldPoint() const { return bHasAimIntentWorldPoint; }
	void IgnoreActor(AActor* ActorToIgnore);
	void ApplyVisualMaterial(
		UMaterialInterface* Material,
		const FLinearColor& BaseColor,
		float EmissiveStrength);
	void ApplyTrailVisual(
		UMaterialInterface* Material,
		const FLinearColor& TrailColor,
		float EmissiveStrength,
		float TrailLengthCm,
		float TrailRadiusCm,
		float Opacity,
		float EndFade);
	void SetSpeedMultiplier(float InSpeedMultiplier);
	void SetCameraHitReactionScale(float InCameraHitReactionScale);
	float GetCameraHitReactionScale() const { return CameraHitReactionScale; }

protected:
	virtual void BeginPlay() override;

	void CheckPlayerNearMiss(const FVector& PreviousLocation, const FVector& CurrentLocation);
	void ApplyProjectileCollisionDefaults();
	void SpawnHitEffect(const FHitResult& Hit, AActor* OtherActor, UPrimitiveComponent* OtherComp) const;
	FVector ResolveHitEffectLocation(const FHitResult& Hit, AActor* OtherActor) const;

	UFUNCTION()
	void HandleHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProceduralMeshComponent> TrailMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UTunaSweeperVisionSubjectComponent> VisionSubjectComponent;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicVisualMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicTrailMaterial;

	UPROPERTY(Transient)
	TObjectPtr<AActor> AimIntentActor;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> AimIntentComponent;

	FVector AimIntentWorldPoint = FVector::ZeroVector;
	FVector PreviousNearMissCheckLocation = FVector::ZeroVector;
	bool bHasAimIntentWorldPoint = false;
	bool bNearMissReported = false;
	/** Solid energy pulses dissipate on friendly and invulnerable actors without dealing damage. */
	bool bStopsOnProtectedActors = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile")
	float LifeSeconds = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DamageAmount = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Burn")
	FTunaSweeperBurnSpec BurnSpec;

	// Native per-instance default also gives projectiles spawned outside a weapon distinct applications.
	FGuid BurnApplicationId = FGuid::NewGuid();

	// Snapshot at firing time, including each shotgun pellet; never read the owner's current ammo on impact.
	UPROPERTY(Transient)
	int32 PenetrationTier = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Camera", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float CameraHitReactionScale = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Hit Effect")
	FName ImpactProfileId = NAME_None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Hit Effect")
	FName HitEffectId = NAME_None;
};
