#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "WeatherExposure.generated.h"

class UBoxComponent;
class AWeatherRig;

struct ENVIRONMENTWEATHER_API FWeatherCover
{
    FTransform Pose;
    FVector Extent;
    FWeatherCover(const FTransform& Transform, FVector HalfSize);
    double TopAt(FVector Point) const;
    bool Covers(FVector Point) const { return TopAt(Point) > Point.Z + 2; }
    bool Intersects(FVector Start, FVector End) const;
};

/** A weather-only roof. Hide or deactivate using bClosed, independently of camera cutaways. */
UCLASS(Blueprintable)
class ENVIRONMENTWEATHER_API AWeatherShelter : public AActor
{
    GENERATED_BODY()
public:
    AWeatherShelter();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBoxComponent> Roof;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather") bool bClosed = true;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

/** Local deck top in cm, excluding raised handrails on the same mesh. */
USTRUCT()
struct FWeatherDeck
{
    GENERATED_BODY()
    UPROPERTY() FSoftObjectPath Mesh;
    UPROPERTY() float TopZ=0;
};

UCLASS(Config=Game)
class ENVIRONMENTWEATHER_API UWeatherSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    UFUNCTION(BlueprintPure, Category="Weather") float GetExposureAt(FVector SurfacePoint) const;
    UFUNCTION(BlueprintPure, Category="Weather") AWeatherRig* GetWeatherRig() const;
    double RoofHeight(FVector P) const;
    bool Blocked(FVector A,FVector B) const;
    static float FitRing(float Radius,TFunctionRef<bool(FVector)> IsWater);
    uint32 CoverRevision() const { return Revision; }
    void RefreshMovingCovers();
    void SetGroundActive(bool Active);
    bool HasGroundOverlayAt(FVector Point) const;
    UPROPERTY(Config) TArray<FSoftObjectPath> GroundMeshes;
    UPROPERTY(Config) TArray<FWeatherDeck> Decks;
    void RegisterRoof(UPrimitiveComponent* Component, FBox LocalBounds);
    void UnregisterRoof(UPrimitiveComponent* Component);
    TWeakObjectPtr<AWeatherRig> Rig;

    // Game modules supply surface height without introducing plugin dependencies.
    DECLARE_DELEGATE_RetVal_TwoParams(bool, FWaterQuery, const FVector&, double&);
    FWaterQuery FindWater;
    // XY-only query for the projection atlas. A bridge above the returned height still takes snow.
    FWaterQuery WaterLine;
private:
    void AddStaticRoof(const FTransform& T,const FBox& Bounds);
    struct FMoving { TWeakObjectPtr<UPrimitiveComponent> Component; FBox Box; };
    uint32 Revision=0;
    bool bGroundActive=false;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> GroundReceivers;
    TArray<FMoving> Moving;
    TArray<FWeatherCover> Live;
    TMap<FIntPoint,TArray<FWeatherCover>> Static;
};
