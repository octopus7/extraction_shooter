#pragma once

#include "CoreMinimal.h"
#include "Interaction/TunaSweeperInteractableActor.h"
#include "GrandfatherClock.generated.h"

class UFloorClockGPT63Astra;

/** Freestanding bedroom clock. Local -X is the front of the cabinet. */
UCLASS(Blueprintable)
class TUNASWEEPER_API AGrandfatherClock : public ATunaSweeperInteractableActor
{
	GENERATED_BODY()
public:
	AGrandfatherClock();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, Category="Clock")
	TSubclassOf<UFloorClockGPT63Astra> PanelClass;
	UPROPERTY(EditDefaultsOnly, Category="Clock")
	TObjectPtr<UStaticMesh> CabinetMesh;
	UPROPERTY(EditDefaultsOnly, Category="Clock")
	TObjectPtr<UStaticMesh> HourMesh;
	UPROPERTY(EditDefaultsOnly, Category="Clock")
	TObjectPtr<UStaticMesh> MinuteMesh;
	UPROPERTY(EditDefaultsOnly, Category="Clock")
	TObjectPtr<UStaticMesh> PendulumMesh;

private:
	UPROPERTY(VisibleAnywhere, Category="Clock")
	TObjectPtr<UStaticMeshComponent> HourHand;
	UPROPERTY(VisibleAnywhere, Category="Clock")
	TObjectPtr<UStaticMeshComponent> MinuteHand;
	UPROPERTY(VisibleAnywhere, Category="Clock")
	TObjectPtr<UStaticMeshComponent> Pendulum;
	void ShowTime(double Minutes);
};
