#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TunaSweeperATVGarage.generated.h"

class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** A south-facing service bay. Only the power cabinet owns persistent door state. */
UCLASS()
class TUNASWEEPER_API ATunaSweeperATVGarage : public AActor
{
    GENERATED_BODY()
public:
    ATunaSweeperATVGarage();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;

    bool BlocksSupplyDrop(const FVector& Landing, float Radius) const;

private:
    void ReadPower();
    void ApplyPower(bool bNewPower, bool bInitial);
    void PositionShutter(float Fraction);
    void UpdateRoof();

    UPROPERTY(EditInstanceOnly, Category="Garage")
    FName PowerProgressId;

    UPROPERTY(EditAnywhere, Category="Garage", meta=(ClampMin="0.1", Units="s"))
    float OpenDuration = 1.65f;

    UPROPERTY(VisibleAnywhere, Category="Garage")
    TObjectPtr<UStaticMeshComponent> FrontRoof;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TObjectPtr<UStaticMeshComponent> BackRoof;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TObjectPtr<UStaticMeshComponent> LockedLamp;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TObjectPtr<UStaticMeshComponent> ReadyLamp;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TArray<TObjectPtr<UPointLightComponent>> WorkLights;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TArray<TObjectPtr<UStaticMeshComponent>> Slats;
    UPROPERTY(VisibleAnywhere, Category="Garage")
    TObjectPtr<UBoxComponent> ShutterBlocker;

    bool bPowered = false;
    float OpenTime = 0.f;
};
