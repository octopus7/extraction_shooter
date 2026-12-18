#pragma once

#include "CoreMinimal.h"
#include "Game/TunaSweeperBossTestGameMode.h"
#include "BossTest/WeakPointView.h"
#include "MantisArena.generated.h"

class ACameraActor;
class UNiagaraSystem;
class USoundBase;
class USphereComponent;
class UTunaSweeperVitalsComponent;
struct FMantisRig;
struct FMireWake;
struct FArenaSeal;
struct FArenaRoar;
class ABossBounty;

UCLASS()
class TUNASWEEPER_API AMantisBoss : public AActor
{
	GENERATED_BODY()

public:
	AMantisBoss();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* Controller, AActor* Causer) override;

	enum class EPhase { Dormant, Rise, Roar, Track, Windup, Dash, Clash, Exposed, Recoil, Drum, Defeated };
	EPhase GetPhase() const { return Phase; }
	bool IsRoaring() const { return Phase == EPhase::Roar; }
	bool IsAwake() const { return Phase != EPhase::Dormant; }
	bool IsExposed() const { return Phase == EPhase::Exposed; }
	bool IsDefeated() const { return Phase == EPhase::Defeated; }
	float GetHealthFraction() const;
	float GetActionFraction() const;
	float GetImpact() const { return Impact; }
	FVector GetPearlLocation() const;
	bool IsOpeningPearl() const { return Phase == EPhase::Clash && bHitPillar; }

private:
	void Enter(EPhase Next, float Seconds);
	void AdvancePhase(const FVector& Player);
	bool FacePlayer(const FVector& Player, float DeltaSeconds);
	void LockCharge();
	void SweepPunch(APawn* Player, float Progress);
	void UpdateBubbles(APawn* Player, float PreviousTime);
	void Strike(APawn* Player, float Clearance, float Damage, const FVector& Travel);
	void SurfaceImpact(const FVector& Point, float Radius, bool bPillarStrike = false) const;
	void Animate();
	void ShowRing(int32 Index, const FVector& Center, float Radius, float Charge, float Shock, bool bReveal);

	UPROPERTY() TObjectPtr<UTunaSweeperVitalsComponent> Vitals;
	UPROPERTY() TObjectPtr<USphereComponent> BodyHit;
	UPROPERTY() TObjectPtr<USphereComponent> ClamHit;
	UPROPERTY() TObjectPtr<USphereComponent> PearlHit;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Trail;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Foam;
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> RockDust;
	UPROPERTY(Transient) TObjectPtr<USoundBase> GravelSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> SplashSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> RockStrike;
	UPROPERTY(Transient) TObjectPtr<USoundBase> ImpactRumble;
	UPROPERTY(Transient) TObjectPtr<USoundBase> PearlChime;

	TSharedPtr<FMantisRig> Rig;
	TSharedPtr<struct FArenaWindup> GroundCues;
	TArray<FVector> Pillars;
	TArray<FVector> BubbleCenters;
	EPhase Phase = EPhase::Dormant;
	float Age = 0.f;
	float PhaseTime = 0.f;
	float Duration = 1.f;
	float Impact = 0.f;
	float Fuse = 0.f;
	float BeatInterval = 0.f;
	float Reach = 0.f;
	int32 AttackSerial = 0;
	int32 ChargeNumber = 0;
	bool bHitPillar = false;
	bool bPunchResolved = false;
	FVector Launch = FVector::ZeroVector;
	FVector LaneOrigin = FVector::ZeroVector;
	FVector PillarContact = FVector::ZeroVector;
	FVector PreviousFist = FVector::ZeroVector;
	FVector PreviousPlayer = FVector::ZeroVector;
};

UCLASS()
class TUNASWEEPER_API AMantisArenaMode : public ATunaSweeperBossTestGameMode
{
	GENERATED_BODY()
public:
	AMantisArenaMode();
	virtual void BeginPlay() override;
	virtual void ReturnToHub() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> ArenaCamera;
	UPROPERTY(Transient) TObjectPtr<AMantisBoss> Boss;
	TSharedPtr<FMireWake> Wake;
	TSharedPtr<FArenaSeal> Seal;
	TSharedPtr<FArenaRoar> Roar;
	UPROPERTY(Transient) TObjectPtr<ABossBounty> Bounty;
	float GetRoarShake() const;

private:
	FBossWeakPointView WeakPointView;
	float BattleView = 0.f;
	float CameraDistance = 0.f;
	FVector CameraFocus = FVector::ZeroVector;
};

UCLASS()
class AMantisArenaHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};
