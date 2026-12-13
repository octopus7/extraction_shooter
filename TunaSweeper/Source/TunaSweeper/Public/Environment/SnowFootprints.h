#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SnowFootprints.generated.h"

class AWeatherRig;
class ATunaSweeperTopDownCharacter;
class UDecalComponent;
class UPrimitiveComponent;

/** Local impressions are projected onto a single contact plane, never shared between floors. */
UCLASS()
class TUNASWEEPER_API USnowFootprints final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Tick(float Seconds) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;
    void NotifyStride(ATunaSweeperTopDownCharacter* Character);

    static bool Accept(float Depth,double Up,bool Exposed,bool Water);
    static bool Walking(bool Grounded,bool Rolling,float Speed);
    static int32 PlantedSide(int32 Last,double Left,double Right);
    static float Impression(float Depth,float Initial,float NewPowder);

private:
    struct FTrack
    {
        FVector Point;
        double Deposited;
        float Depth;
        float Age;
    };
    static constexpr int32 MaxTracks=72;
    UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Decals;
    TArray<FTrack> Tracks;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> Disabled,Enabled;
    TWeakObjectPtr<ATunaSweeperTopDownCharacter> Walker;
    FVector Previous=FVector::ZeroVector;
    int32 LastSide=0;
    int32 Next=0;
    bool bSnowActive=false;
    bool bStride=false;
    float SinceStep=100;
    void SetReceivers(bool Snow);
    void Step(ATunaSweeperTopDownCharacter& Player,AWeatherRig& Rig);
    void Stamp(AWeatherRig& Rig,const FHitResult& Hit,FVector Front,int32 Side);
    void Clear();
};
