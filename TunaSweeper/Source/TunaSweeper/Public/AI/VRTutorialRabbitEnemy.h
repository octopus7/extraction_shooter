#pragma once

#include "AI/TunaSweeperEnemyCharacter.h"
#include "VRTutorialRabbitEnemy.generated.h"

UCLASS(Blueprintable)
class TUNASWEEPER_API AVRTutorialRabbitEnemy : public ATunaSweeperEnemyCharacter
{
	GENERATED_BODY()

public:
	AVRTutorialRabbitEnemy();
	void ConfigureTrainingEncounter(int32 ArmorContentsId);
	void SetTrainingPaused(bool bPaused);
	virtual bool IsStandardCombatSuppressed() const override;

	/** Probability of breaking the spine and neck. The other outcome ejects all four legs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rabbit|Destruction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TorsoSplitChance = 0.5f;

protected:
	explicit AVRTutorialRabbitEnemy(bool bUseCompactChassis);
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnDeathPresentationStarted() override;

private:
	void LoadRobotMeshes();

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> RobotParts;

	UPROPERTY(EditDefaultsOnly, Category = "Rabbit|Destruction")
	TSoftObjectPtr<UNiagaraSystem> SeverSparks;

	float GaitPhase = 0.f;
	float GaitWeight = 0.f;
	bool bCompactChassis = false;
	bool bTrainingPaused = false;
	bool bMovementTickedBeforePause = false;
};

UCLASS(Blueprintable)
class TUNASWEEPER_API ACompactVRTutorialRabbitEnemy : public AVRTutorialRabbitEnemy
{
	GENERATED_BODY()

public:
	ACompactVRTutorialRabbitEnemy();
	virtual bool UsesElevatedCursorAim() const override { return false; }
	static bool IsChassisCursorHit(const AActor* Target, const UPrimitiveComponent* Component);
};
