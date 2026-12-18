#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HopperMk3Combat.generated.h"

class ATunaSweeperHopperEnemyCharacter;
class ATunaSweeperAttackTelegraph;
class UStaticMeshComponent;
class UBoxComponent;
class USoundBase;
class UStaticMesh;
class UPrimitiveComponent;
class USceneComponent;
class UNiagaraSystem;
class UMaterialBillboardComponent;
class UMaterialInterface;

/** Per-encounter state. The Hopper owns the clock, damage, and final death. */
UCLASS(Transient)
class UHopperMk3Combat final : public UObject
{
    GENERATED_BODY()

public:
    bool Initialize(ATunaSweeperHopperEnemyCharacter& Owner);
    void Advance(float DeltaSeconds);
    void Cancel(bool bEndEncounter = true);
    bool IsBusy() const { return Attack != EAttack::Idle; }
    bool BothPodsLost() const { return Pods[0].Health <= 0.f && Pods[1].Health <= 0.f; }
    float HitPart(UPrimitiveComponent* Hit, float Damage);

private:
    enum class EAttack : uint8 { Idle, Ripple, Pincer, Slam, Stomp, Recover };
    struct FPod
    {
        TWeakObjectPtr<UStaticMeshComponent> Lid, Rack;
        TWeakObjectPtr<UBoxComponent> HitBox;
        TWeakObjectPtr<UMaterialBillboardComponent> Smoke[3];
        TWeakObjectPtr<USceneComponent> Tubes[3];
        float Health = 48.f;
        float ExposureDamage = 0.f;
        float Time = 0.f;
        int32 Shots = 0;
        bool bOpening = false;
    };
    struct FMissile
    {
        TWeakObjectPtr<ATunaSweeperAttackTelegraph> Warning;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Origin, Forward, Impact;
        float Age = 0.f;
        float TrailDelay = 0.f;
    };

    void SelectAttack();
    void Start(EAttack Next, AActor& Victim);
    void Recover(float Delay);
    void UpdateSmoke(FPod& Pod, float DeltaSeconds);
    void UpdatePods(float DeltaSeconds);
    void UpdateVolley();
    void Launch(int32 Side, int32 Tube);
    void UpdateMissiles(float DeltaSeconds);
    void UpdateMelee();
    void Pose(float Crouch, float Lean, float Roll, float Lift = 0.f, float ArmPitch = 0.f);
    bool FindGround(const FVector& At, FVector& Out) const;
    ATunaSweeperAttackTelegraph* WarnAt(const FVector& At);
    void Strike(ATunaSweeperAttackTelegraph& Warning, float Radius, float Damage, float PreviousRadius = -1.f);
    void Sound(USoundBase* Cue, const FVector& At, float Volume, float Pitch) const;

    UPROPERTY() TObjectPtr<ATunaSweeperHopperEnemyCharacter> Mech;
    UPROPERTY() TObjectPtr<UStaticMesh> MissileAsset;
    UPROPERTY() TObjectPtr<UMaterialInterface> SmokeAsset;
    UPROPERTY() TObjectPtr<UNiagaraSystem> GroundHit;
    UPROPERTY() TObjectPtr<USoundBase> Latch;
    UPROPERTY() TObjectPtr<USoundBase> LaunchSound;
    UPROPERTY() TObjectPtr<USoundBase> Blast;
    TWeakObjectPtr<AActor> Target;
    TWeakObjectPtr<ATunaSweeperAttackTelegraph> Warning;
    TArray<FMissile> Missiles;
    TSet<TWeakObjectPtr<AActor>> WaveHits;
    FPod Pods[2]; // Authoring L is +Y, R is -Y.
    EAttack Attack = EAttack::Idle;
    float Age = 0.f;
    float NextShot = 0.f;
    float Recovery = 0.f;
    float Recoil = 0.f;
    float PilotReaction = 0.f;
    float WaveRadius = 0.f;
    int32 Round = 0;
    int32 ActiveSide = 0;
    int32 NextSide = 0;
    bool bNextPincer = false;
    bool bNextStomp = false;
    bool bStruck = false;
    bool bFollowThrough = false;
    FVector Axis = FVector::ForwardVector;
    FVector Center = FVector::ZeroVector;
};
