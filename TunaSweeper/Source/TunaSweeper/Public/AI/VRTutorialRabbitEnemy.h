#pragma once

#include "AI/TunaSweeperEnemyCharacter.h"
#include "VRTutorialRabbitEnemy.generated.h"

UCLASS(Blueprintable)
class TUNASWEEPER_API AVRTutorialRabbitEnemy : public ATunaSweeperEnemyCharacter
{
	GENERATED_BODY()

public:
	AVRTutorialRabbitEnemy();

	/** Probability of breaking the spine and neck. The other outcome ejects all four legs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rabbit|Destruction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TorsoSplitChance = 0.5f;

protected:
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
};
