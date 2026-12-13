#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataAsset.h"
#include "WeatherRig.generated.h"

class UWeatherSubsystem;
class UPointLightComponent;
class UProceduralMeshComponent;
class UAudioComponent;
class UDecalComponent;
class UTexture2D;
class USoundBase;

USTRUCT(BlueprintType)
struct ENVIRONMENTWEATHER_API FWeatherSample
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float Cloud=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float Rain=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float Storm=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float Wind=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float Snow=0;
    /** Fraction of the final cover deposited per second at full snowfall. */
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0",ClampMax="1"))
    float AccumulationRate=.025f;
};

UCLASS(BlueprintType)
class ENVIRONMENTWEATHER_API UWeatherPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weather") FWeatherSample State;
};

struct ENVIRONMENTWEATHER_API FWeatherBlend
{
    FWeatherSample Current, Start, Target;
    float Elapsed=0, Duration=0, Wetness=0, Fill=0;
    float SnowDepth=0;
    double Deposited=0;
    void Set(FWeatherSample State,float Seconds);
    void Advance(float Seconds);
};

UCLASS(Blueprintable)
class ENVIRONMENTWEATHER_API AWeatherRig : public AActor
{
    GENERATED_BODY()
public:
    AWeatherRig();
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weather") TObjectPtr<UWeatherPreset> Preset;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weather",meta=(ClampMin="0")) float BlendSeconds=5;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weather") bool bAutomaticLightning=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weather",meta=(ClampMin="0",ClampMax="1")) float FlashStrength=1;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weather",meta=(ClampMin="0.1",ClampMax="1")) float ParticleDensity=1;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<UMaterialInterface> RainMaterial;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<UMaterialInterface> WetMaterial;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<UMaterialInterface> SnowMaterial;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<UMaterialInterface> FootprintMaterial;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<USoundBase> RainLoop;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<USoundBase> WindLoop;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<USoundBase> ThunderNear;
    UPROPERTY(EditDefaultsOnly,Category="Weather") TObjectPtr<USoundBase> ThunderFar;

    UFUNCTION(BlueprintCallable,Category="Weather") void SetWeather(UWeatherPreset* Target,float Seconds=5);
    UFUNCTION(BlueprintCallable,Category="Weather") void SetConditions(FWeatherSample Target,float Seconds=5);
    UFUNCTION(BlueprintPure,Category="Weather") FWeatherSample GetSample() const {return Blend.Current;}
    UFUNCTION(BlueprintPure,Category="Weather") float GetWetness() const {return Blend.Wetness;}
    UFUNCTION(BlueprintPure,Category="Weather") float GetFill() const {return Blend.Fill;}
    UFUNCTION(BlueprintPure,Category="Weather") float GetFlash() const {return Flash;}
    UFUNCTION(BlueprintPure,Category="Weather") float GetSnowDepth() const {return Blend.SnowDepth;}
    /** A zero target chooses a random visible impact. Returns true for a visible strike. */
    UFUNCTION(BlueprintCallable,Category="Weather") bool Strike(bool bNear,FVector Target);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    static bool SafeTarget(float Distance,bool bExposed,bool bOnScreen,bool bClearSight);
    /** Share the current roof and river heights with impressions on the same surface. */
    void ApplySnowMask(UMaterialInstanceDynamic* Material) const;
    const FWeatherBlend& GetState() const { return Blend; }
    void Resume(const FWeatherBlend& State, UWeatherPreset* Previous);

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Lines;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> StrikeLight;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> RainAudio;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> WindAudio;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UDecalComponent> WetGround;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UDecalComponent> SnowGround;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> SnowMap;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SnowMID;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> HeightMap;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WetMID;
    UPROPERTY(Transient) TObjectPtr<UWeatherSubsystem> Weather;
    TWeakObjectPtr<UWeatherPreset> Applied;
    FWeatherBlend Blend;
    FRandomStream Stream{743901};
    struct FHitRing { FVector Point; float Life, Radius; bool bWater; };
    struct FArc { FVector Start, End; float Thickness; };
    TArray<FHitRing> Hits;
    TArray<FArc> Bolts;
    FVector Eye=FVector::ZeroVector;
    FVector Contact=FVector::ZeroVector;
    float Flash=0, Age=100, NextStrike=5, RainTime=0, HitBudget=0, MaskTimer=0, Inside=0;
    bool bLocal=false, bWetHit=false;
    friend class FWeatherThunderTest;
    FTimerHandle ThunderTimer;
    TMap<FIntPoint,float> Residual;
    bool Ground(FVector& Point,bool& bWater) const;
    void UpdateGround(const FVector& Focus,float DeltaSeconds);
    uint32 SnowRevision=0;
    float SnowMaskTimer=0;
    bool bSnowWater=false;
    void UpdateSnow(const FVector& Focus,float Dt);
    void UpdateAudio(float Seconds);
    void UpdateStorm(float Seconds);
    void DrawStorm(float Seconds,const FVector& Focus);
    void AddBranch(FVector Start,FVector End,float Width,int32 Levels);
    void PlayThunder();
};
