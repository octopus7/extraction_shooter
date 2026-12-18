#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiftLaunchShot.generated.h"

class ATunaSweeperPlayerController;
class UCameraComponent;
class UMaterialInterface;
class UPointLightComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USoundWave;
enum class ESlateVisibility : uint8;
class UTexture2D;

namespace LiftLaunch
{
    inline constexpr TCHAR ConfirmationPath[] = TEXT("/Game/Audio/SFX/SW_LiftDeparture.SW_LiftDeparture");
    inline constexpr TCHAR SoundPath[] = TEXT("/Game/Audio/SFX/SW_LiftLaunch.SW_LiftLaunch");
    inline constexpr float EnterShaft = .75f;
    inline constexpr float CardBounce = .375f;
    inline constexpr float Cover = 2.f/3.f;
    inline constexpr float Reveal = .25f;
    inline constexpr float Surge = 2.41f;
    inline constexpr float Fire = 3.f;
    inline constexpr float Exterior = Fire - 2.f/24.f;
    inline constexpr float ClearShaft = Exterior - 1.f/24.f;
    inline constexpr float FlyBy = Fire + 4.f/24.f;
    inline constexpr float Finish = 4.75f;
    // Keep the full-width camera frustum clear of the room below the match cut.
    inline constexpr float ShaftBase = 3650.f;
    inline constexpr float MuzzleHeight = ShaftBase + 3530.f;
    float ChairHeight(float Time);
}

/** Local, transient shot in the parked chair's coordinate system. The lift moves its real passenger. */
UCLASS(Transient, NotBlueprintable)
class ALiftLaunchShot : public AActor
{
    GENERATED_BODY()
public:
    ALiftLaunchShot();
    void PrepareSkirt(APawn* Passenger);
    void Start(ATunaSweeperPlayerController* Controller);
    void Frame(float Time);
    void Stop(bool bRestore);

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend class FLiftLaunchWardrobeTest;
    friend class FLiftLaunchFramingTest;
#endif
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void FitSeatedSkirt(APawn* Passenger);
    void RestoreSkirt();
    void AnimateHem(float Time);
    void BuildMechanism();
    void DrawBlast(float Flight);
    void DrawWake(float Time, const FQuat& Facing);

    UPROPERTY() TSoftObjectPtr<UStaticMesh> MaidDrape;
    UPROPERTY() TSoftObjectPtr<UStaticMesh> UniformDrape;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lap;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Hem;
    TWeakObjectPtr<USkeletalMeshComponent> Garment;
    TWeakObjectPtr<USkeletalMesh> GarmentAsset;
    TArray<FIntPoint> CoveredSections;
    int32 SkirtSlot = INDEX_NONE;
    bool bResumeCloth = false;

    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Shaft;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Barrel;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PressureRing;
    UPROPERTY() TObjectPtr<UPointLightComponent> Key;
    UPROPERTY() TObjectPtr<UPointLightComponent> Rim;
    UPROPERTY() TObjectPtr<UPointLightComponent> Fill;
    UPROPERTY() TObjectPtr<UMaterialInterface> Metal;
    UPROPERTY() TObjectPtr<UMaterialInterface> Lamps;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Horizon;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Steam;
    UPROPERTY() TSoftObjectPtr<UTexture2D> Sky;
    UPROPERTY() TSoftObjectPtr<USoundWave> Track;
    UPROPERTY() TSoftObjectPtr<UMaterialInterface> Vapor;
    UPROPERTY() TSoftObjectPtr<UMaterialInterface> Backdrop;
    TWeakObjectPtr<ATunaSweeperPlayerController> Viewer;
    TWeakObjectPtr<AActor> PreviousView;
    TOptional<ESlateVisibility> PreviousHud;
    FVector BoardingFocus = FVector::ZeroVector;
    FVector BoardingDirection = FVector::ForwardVector;
    float ViewDistance = 1200.f;
    float ViewWidth = 1680.f;
    float ViewHeight = 945.f;
    float LastTime = -1.f;
};
