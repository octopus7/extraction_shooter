#pragma once

#include "Game/TunaSweeperGameMode.h"
#include "GameFramework/HUD.h"
#include "TrailerGameMode.generated.h"

class ATunaSweeperTopDownCharacter;
class ALoopRailStation;
class UTunaSweeperScreenFadeWidget;
class ATunaSweeperSupplyDropActor;
class ATunaSweeperWheeledEnemyCharacter;
class ALoopRailTrain;
class ATunaSweeperBreakableAppleCrateActor;
class ATunaSweeperExplosiveBarrelActor;

/** Draws only the loot insert and the end card, below the viewport fade. */
UCLASS()
class ATrailerHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};

/** Runs the title-menu trailer in disposable copies of the base and raid worlds. */
UCLASS()
class TUNASWEEPER_API ATrailerGameMode : public ATunaSweeperGameMode
{
	GENERATED_BODY()
public:
	ATrailerGameMode();
	static constexpr const TCHAR* TravelOptions = TEXT("game=/Script/TunaSweeper.TrailerGameMode");
	virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
	virtual void EndPlay(EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	friend class ATrailerHUD;
	enum class EShot : uint8
	{
		Loot, GrayRobot, SupplyLanding, BlueRobot, Barrel, Apples, Ford, EnterGarage,
		TeaRoom, Wardrobe, ExitGarage, Shop, Trikes, Platform, Carriage, Breakwater, Beach,
		Captain, CaveEntrance, Hatch, Canyon, Bomber, ShipApproach, ExhaustPass, TitleCard
	};
	void FrameShot();
	void StylePlayer(FName OutfitId);
	void RunToGoal();
	void TravelAfterShot();
	float FadeDuration() const;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> InsertArt;
	bool SetUpShot();
	bool PlayShot(float DeltaSeconds);
	bool SetUpTrikes();
	bool ReleaseSupplyDrop();
	TWeakObjectPtr<ATunaSweeperSupplyDropActor> SupplyDrop;
	FVector SupplyLandingPoint;
	FVector SupplyTravelDirection;
	bool PlayTrikes(float DeltaSeconds);

	struct FTrikeRoute
	{
		TWeakObjectPtr<ATunaSweeperWheeledEnemyCharacter> Bike;
		TArray<FVector> Waypoints;
		int32 Next = 0;
		bool bFired = false;
	};
	FTrikeRoute Trikes[2];
	float TrikeClosestPass = MAX_flt;
	void WalkTo(FVector Goal);
	void Shoot(AActor* Actor);
	FVector GroundAt(FVector Point) const;
	void PlacePlayer(FVector Feet);
	void ReturnToTitle();
	void SetTrailerFadeOpacity(float Opacity);

	EShot Shot = EShot::Loot;
	TWeakObjectPtr<ATunaSweeperTopDownCharacter> Player;
	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<ALoopRailStation> Station;
	TWeakObjectPtr<ALoopRailTrain> Train;
	TArray<TWeakObjectPtr<ATunaSweeperBreakableAppleCrateActor>> ExtraCrates;
	TArray<TWeakObjectPtr<ACharacter>> Robots;
	TArray<TWeakObjectPtr<ATunaSweeperExplosiveBarrelActor>> Barrels;
	FVector Goal;
	float Elapsed = 0;
	float NextShot = 0;
	float HoldTime = 0;
	float FadeRemaining = 0;
	bool bAtBlack = false;
	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperScreenFadeWidget> FadePanel;
	bool bReady = false;
	bool bLeaving = false;
	bool bWaitingForRail = false;
	bool bShowStorage = false;
	bool bDodged = false;
	float MechCombatTime = 0.f;
};
