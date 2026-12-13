#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "RainBasin.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTexture2D;
class USoundBase;
class UForestWaterContactSubsystem;

USTRUCT(BlueprintType)
struct FRainBasinSite
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FName Level;
    UPROPERTY(EditAnywhere) FVector Bottom = FVector::ZeroVector;
    UPROPERTY(EditAnywhere) FVector2D Radius = FVector2D(130,85);
    UPROPERTY(EditAnywhere,meta=(ClampMin="1",ClampMax="10")) float Depth = 4;
};

UCLASS(BlueprintType)
class TUNASWEEPER_API URainBasinLayout : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,Category="Water") TArray<FRainBasinSite> Sites;
};

/** Location is the low point, in cm. Surface height and mask are shared with the decals it covers. */
UCLASS(Blueprintable)
class TUNASWEEPER_API ARainBasin : public AActor
{
    GENERATED_BODY()
public:
    ARainBasin();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Sheet;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Water") FVector2D Radius = FVector2D(130,85);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Water",meta=(ClampMin="1",ClampMax="10")) float Depth = 4;
    UPROPERTY(EditAnywhere,Category="Water") TObjectPtr<UMaterialInterface> WaterMaterial;
    UPROPERTY(EditAnywhere,Category="Water") TObjectPtr<USoundBase> Footstep;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void UpdateLevel(float Fill,UForestWaterContactSubsystem& Water);
    bool Sample(const FVector& Ground,double& Height) const;
    bool IsActive() const { return Fraction>0 && !IsHidden(); }
    static double Edge(double X,double Y);
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Surface;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Mask;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Overlays;
    TArray<FColor> Cells;
    float Fraction=0.f;
    double WaterZ=0;
    uint32 MaskRevision=0;
    // Exposure can change independently of the water already on the ground.
    TArray<float> LocalFill;
    TBitArray<> OpenCells;
    bool bAdjusting=false;
    double LastSample=0;
    void RefreshMask(UForestWaterContactSubsystem& Water, float Elapsed);
    void Initialize(UForestWaterContactSubsystem& Water);
    void Apply(UMaterialInstanceDynamic* MID,bool Show) const;
};
