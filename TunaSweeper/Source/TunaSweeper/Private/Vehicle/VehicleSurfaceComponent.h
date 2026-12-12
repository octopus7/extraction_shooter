#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VehicleSurfaceComponent.generated.h"

class ATunaSweeperATVActor;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/** Client-only contact effects shared by the ATV and light truck. Distances are in cm. */
UCLASS(ClassGroup = Vehicle, meta = (DisplayName = "Wheel Surface Effects"))
class UVehicleSurfaceComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UVehicleSurfaceComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category = "Surface|Dirt", meta = (ClampMin = "0", Units = "s"))
	float MudHoldSeconds = 8.f;

	UPROPERTY(EditAnywhere, Category = "Surface|Dirt", meta = (ClampMin = "0.1", Units = "s"))
	float MudFadeSeconds = 12.f;

	UPROPERTY(EditAnywhere, Category = "Surface|Dirt", meta = (ClampMin = "1", Units = "cm"))
	float MudHeight = 80.f;

	UPROPERTY(EditAnywhere, Category = "Surface|Dirt", meta = (ClampMin = "10", Units = "cm"))
	float FullMudDistance = 1750.f;

	UPROPERTY(EditAnywhere, Category = "Surface|Water", meta = (ClampMin = "0", ClampMax = "3"))
	float SplashStrength = 1.f;

	UPROPERTY(EditAnywhere, Category = "Surface|Water", meta = (ClampMin = "100", Units = "cm/s"))
	float FullSplashSpeed = 1450.f;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Surface|Dirt")
	float MudAmount = 0.f;

private:
	friend class FVehicleSurfaceTest;
	enum class ESurface : uint8 { Dry, Dirt, Water };
	enum class EParticle : uint8 { Clod, Dust, Drop, Spray, Foam };
	struct FWheelTrail
	{
		FVector Contact = FVector::ZeroVector;
		FVector Stamp = FVector::ZeroVector;
		ESurface Surface = ESurface::Dry;
		float Emission = 0;
	};
	struct FParticle
	{
		EParticle Kind;
		FVector Origin, Velocity;
		float Age, Lifetime, Diameter, Seed;
	};
	struct FPrint
	{
		TWeakObjectPtr<UDecalComponent> Decal;
		double Expires;
	};

	void SampleWheels(float DeltaTime);
	void UpdateMud(float DeltaTime, float DirtDistance, bool bInWater);
	void Print(const FVector& From, const FVector& To, const FVector& Up, float Width, float Strength);
	void Emit(const FVector& Origin, const FVector& Travel, const FVector& Outward, float Speed, float Slip, bool bWater, float Age = 0.f);
	void Animate();
	void RestoreOverlay();

	UPROPERTY(Transient)
	TObjectPtr<ATunaSweeperATVActor> Vehicle;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Mud;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SavedOverlay;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Spray;

	UPROPERTY(EditDefaultsOnly, Category = "Surface|Materials")
	TObjectPtr<UMaterialInterface> MudMaterial;
	UPROPERTY(EditDefaultsOnly, Category = "Surface|Materials")
	TObjectPtr<UMaterialInterface> TreadMaterial;
	UPROPERTY(EditDefaultsOnly, Category = "Surface|Materials")
	TObjectPtr<UMaterialInterface> SprayMaterial;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Quad;

	FWheelTrail Trails[4];
	TArray<FPrint> Prints;
	int32 NextPrint = 0;
	TArray<FParticle> Particles;
	TArray<FTransform> Poses;
	TArray<float> Visuals;
	FRandomStream Random;
	float MudHoldLeft = 0.f;
	float PeakMud = 0.f;
};
