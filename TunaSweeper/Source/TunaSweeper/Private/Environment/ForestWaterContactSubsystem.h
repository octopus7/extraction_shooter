#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ForestWaterContactSubsystem.generated.h"

class ARainBasin;
class UDecalComponent;
class USoundBase;
class ATunaSweeperTopDownCharacter;
class ATunaSweeperShallowPuddleActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/** Map-independent contact queries shared by foot and wheel effects. */
UCLASS(Config=Game)
class UForestWaterContactSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	/** The solid floor clips the non-colliding water planes at banks and bridges. */
	bool FindSurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ) const;
	/** Keep the camera tracking the sea surface once the entire capsule is underwater. */
	double TidalCameraLift(const FVector& CapsuleTop) const;
	bool FindPuddle(const FVector& Ground, double& OutSurfaceZ) const;

	bool ResolveSurface(const FVector& Ground,double& OutSurfaceZ) const;
	/** True when the river or basin owns this contact, even without a sound override. */
	bool HandleWaterStep(const FVector& Ground, USoundBase*& OutSound);
	void RegisterBasin(ARainBasin* Basin);

private:
	friend class ARainBasin;
	friend class FWaterContactTest;
	bool WaterLine(const FVector& At, double& Z) const;
	TArray<TWeakObjectPtr<UDecalComponent>> PuddleDecals;
	ARainBasin* BasinAt(const FVector& Ground,double& OutZ) const;
	void StartSampling();
	TArray<TWeakObjectPtr<ARainBasin>> Basins;
	bool bInBasin=false;
	UPROPERTY(Config)
	TArray<FName> WaterSurfaceSlots;
	UPROPERTY(Config)
	TArray<FSoftObjectPath> TidalSurfaceMaterials;

	struct FTide
	{
		float Period = 0;
		float Distance = 0;
	};

	void RegisterSurface(UStaticMeshComponent* Component);
	void SamplePlayer();
	void SampleFloor(const FHitResult& Floor, double CapsuleTopZ, bool bSprinting, bool bRolling, double Now);
	void Ripple(const FVector& Position, const FTide& Tide, double Time, float Radius, float Strength);
	void WetStep(const FVector& Ground, const FVector& Normal, const FVector& Travel, float Wetness);

	struct FSurface
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		// Local XYZ and signed shoreline distance (cm). Only tidal sections use W.
		TArray<FVector4f> Vertices;
		struct FTriangle { uint32 A, B, C; float WavePeriod; };
		TMap<FIntPoint, TArray<FTriangle>> Cells;
		double CellSize = 125.;
		FIntPoint Cell(const FVector2f& P) const
		{
			return FIntPoint(FMath::FloorToInt(P.X / CellSize), FMath::FloorToInt(P.Y / CellSize));
		}
		bool Sample(const FVector& Ground, double Time, double& SurfaceZ, FTide& Tide) const;
	};
	bool QuerySurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ, FTide& Tide,
		double MaximumDepth = 400.) const;
	TArray<FSurface> Surfaces;
	TArray<TWeakObjectPtr<ATunaSweeperShallowPuddleActor>> Puddles;
	TWeakObjectPtr<ATunaSweeperTopDownCharacter> LastPlayer;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Rings;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> TrailMaterial;

	FTimerHandle SampleTimer;
	FVector LastGround = FVector::ZeroVector;
	double LastSurfaceZ = 0;
	double LastRippleTime = -100;
	double WetUntil = 0;
	double DistanceSinceMark = 0;
	int32 WetSteps = 0;
	int32 NextRing = 0;
	bool bInWater = false;
	bool bOnShore = false;
	bool bHadFloor = false;
};
