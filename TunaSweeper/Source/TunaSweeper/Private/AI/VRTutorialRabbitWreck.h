#pragma once

#include "GameFramework/Actor.h"
#include "VRTutorialRabbitWreck.generated.h"

class UMaterialInstanceDynamic;
class UNiagaraSystem;
class UStaticMeshComponent;

/** A short-lived visual actor. Its physics bodies survive the enemy's normal kill and cleanup. */
UCLASS(Transient, NotPlaceable)
class AVRTutorialRabbitWreck : public AActor
{
	GENERATED_BODY()

public:
	AVRTutorialRabbitWreck();
	void BreakApart(TConstArrayView<TObjectPtr<UStaticMeshComponent>> Sources, bool bSplitTorso, UNiagaraSystem* Sparks);

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	void HeatCut(UStaticMeshComponent& Part, FName Slot);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HotCut;

	float AgeSeconds = 0.f;
};
