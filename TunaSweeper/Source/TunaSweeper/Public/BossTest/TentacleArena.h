#pragma once

#include "CoreMinimal.h"
#include "Game/TunaSweeperBossTestGameMode.h"
#include "BossTest/WeakPointView.h"
#include "Impact/TunaSweeperImpactResponseProvider.h"
#include "TentacleArena.generated.h"

class UAudioComponent;
class UProceduralMeshComponent;
class USphereComponent;
class UCapsuleComponent;
class UTunaSweeperVitalsComponent;
struct FTentacleRig;
struct FMireWake;
struct FArenaSeal;
struct FArenaRoar;
class ABossBounty;
struct FMireSurge;
struct FMireJet;
struct FMireNectar;
struct FMireVolley;
struct FMireCover;
struct FTideCaveOpening;
struct FMireFragments;
class USoundBase;

UCLASS()
class TUNASWEEPER_API ATentacleBoss : public AActor, public ITunaSweeperImpactResponseProvider
{
	GENERATED_BODY()
public:
	ATentacleBoss();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

	virtual FTunaSweeperImpactTargetResponse GetImpactResponse_Implementation(const FHitResult& Hit) const override;

	static constexpr float MaxHP = 1200.f;
	float GetHealthFraction() const;
	float GetStaggerFraction() const;
	bool IsExposed() const { return Phase == EPhase::Exposed; }
	bool IsRoaring() const { return Phase == EPhase::Roar; }
	bool IsAwake() const { return Phase != EPhase::Dormant; }
	bool IsDefeated() const { return Phase == EPhase::Dead; }
	float GetImpact() const;
	float GetFootfall() const;
	void ApplyCameraImpacts(FVector& Focus, FRotator& View, float& Distance) const;
	void PlayLiquidImpact(const FVector& Point, bool bWater, float Pitch, float Gain = 1.f) const;
	float GetEntranceTime() const { return Phase == EPhase::Emerging ? PhaseLength-TimeLeft : -1.f; }
	FVector GetWeakPointLocation() const;
	TOptional<FVector> GetTongueFocus() const;

private:
	enum class EPhase { Dormant, Emerging, Roar, Idle, Warning, Slam, Surge, Volley, Jet, Undertow, Falling, Exposed, Recovery, Dead };
	void Enter(EPhase Next, float Duration);
	void Aim(APawn* TargetPawn);
	AActor* CoveringPillar(const APawn* Player) const;
	void Animate(float Progress, float DeltaSeconds, APawn* Player);
	void Plant(int32 Arm, const FVector& Tip, const APawn& Player);
	void Impact(APawn* Player);
	void Splash(const FVector& LocalHit, float Radius);
	void SetRing(int32 Index, const FVector& Target, float Radius, float Charge, float Shock);

	UPROPERTY() TObjectPtr<UTunaSweeperVitalsComponent> Vitals;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Body;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tongue;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Wave;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Spray;
	UPROPERTY() TObjectPtr<UAudioComponent> BreachAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> FootAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> SlamAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> RetortAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> JetAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> SurgeAudio;
	UPROPERTY() TObjectPtr<USoundBase> SlapSound;
	UPROPERTY() TObjectPtr<USoundBase> PodSound;
	UPROPERTY() TObjectPtr<USoundBase> SeedLaunch;
	UPROPERTY() TObjectPtr<USoundBase> SeedSplash;
	UPROPERTY() TObjectPtr<USoundBase> SeedBounce;
	UPROPERTY() TObjectPtr<USoundBase> NectarSound;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MintJet;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MintWarning;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> TongueNectar;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Seeds;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flesh;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Arms;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Markers;
	UPROPERTY() TObjectPtr<USphereComponent> ShellHit;
	UPROPERTY() TObjectPtr<UCapsuleComponent> TongueHit;

	struct FStrike
	{
		int32 Arm;
		FVector Target;
		float Reach = 0;
		float SecondsFromImpact = 0;
	};
	TSharedPtr<FTentacleRig> Rig;
	TSharedPtr<struct FArenaWindup> GroundCues;
	TSharedPtr<FMireSurge> Surge;
	TSharedPtr<FMireJet> Jet;
	TSharedPtr<FMireNectar> Nectar;
	TSharedPtr<FMireVolley> Volley;
	TSharedPtr<FMireFragments> FleshHits;
	TArray<FStrike> Strikes;
	FVector Landing = FVector::ZeroVector;
	FVector Facing = -FVector::ForwardVector;
	EPhase Phase = EPhase::Dormant;
	bool bDefeatedWhileExposed = false;
	float Stagger = 0;
	float TimeLeft = 0;
	float PhaseLength = 1;
	float Age = 0;
	float Yaw = 180;
	float Tuck = 0;
	float JetLean = 0;
	float LastSplat = -1;
	float LastFoot = -1.f;
	float FootWeight = 0.f;
	float FootSide = 0.f;
	int32 AttackIndex = 0;
	int32 ShelteredMoves = 0;
	TWeakObjectPtr<AActor> Shelter;
};

UCLASS()
class TUNASWEEPER_API ATentacleArenaMode : public ATunaSweeperBossTestGameMode
{
	GENERATED_BODY()
public:
	ATentacleArenaMode();
	virtual void BeginPlay() override;
	virtual void ReturnToHub() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> ArenaCamera;
	UPROPERTY(Transient) TObjectPtr<ATentacleBoss> Boss;
	TSharedPtr<FMireWake> Wake;
	TSharedPtr<FArenaSeal> Seal;
	TSharedPtr<FArenaRoar> Roar;
	TSharedPtr<FMireCover> Cover;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> DeathSpill;
	UPROPERTY(Transient) TObjectPtr<ABossBounty> Bounty;
	float GetRoarShake() const;
	void PlayReward();

private:
	friend class ATentacleBoss;
	void StartEntrance();
	void StartBattle();
	void PlayVictory(FVector DrainDirection);
	TSharedPtr<struct FMireSpill> Spill;
	TSharedPtr<FTideCaveOpening> Opening;
	UFUNCTION()
	void OnCoverDamage(AActor* Target, float Damage, const UDamageType* Type, AController* InstigatorController, AActor* Causer);

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> EntryMusic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> BattleMusic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> VictoryMusic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RewardMusic;

	FBossWeakPointView WeakPointView;
	float BattleView = 0;
};

/** Live encounter. Keep the standalone arena available for combat regression tests. */
UCLASS()
class TUNASWEEPER_API ATideCaveGameMode : public ATentacleArenaMode
{
	GENERATED_BODY()
public:
	ATideCaveGameMode();
	virtual void ReturnToHub() override {}
};

UCLASS()
class ATentacleArenaHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};
