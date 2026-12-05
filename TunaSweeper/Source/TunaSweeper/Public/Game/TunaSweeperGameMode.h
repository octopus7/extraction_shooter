#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TunaSweeperGameMode.generated.h"

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API ATunaSweeperGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATunaSweeperGameMode();
#if WITH_EDITOR
	virtual void StartPlay() override;
#endif
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;

private:
	TWeakObjectPtr<class AVillageTunnelPlayerStart> PendingTunnelStart;
	bool bLiftArrivalMissingStart = false;
	TWeakObjectPtr<AController> PendingLiftAchievementPlayer;
};
