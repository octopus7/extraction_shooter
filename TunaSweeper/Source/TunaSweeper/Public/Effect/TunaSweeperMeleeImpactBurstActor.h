#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TunaSweeperMeleeImpactBurstActor.generated.h"

class UNiagaraComponent;
class USceneComponent;
class UTunaSweeperVisionSubjectComponent;

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API ATunaSweeperMeleeImpactBurstActor : public AActor
{
	GENERATED_BODY()

public:
	ATunaSweeperMeleeImpactBurstActor();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Effect")
	void SetBurstColor(const FLinearColor& InBurstColor);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> ImpactBurst;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTunaSweeperVisionSubjectComponent> VisionSubjectComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|Effect")
	FLinearColor BurstColor = FLinearColor(0.0f, 1.0f, 1.0f, 1.0f);
};
