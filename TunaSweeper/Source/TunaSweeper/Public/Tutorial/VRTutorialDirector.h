#pragma once

#include "GameFramework/Actor.h"
#include "VRTutorialDirector.generated.h"

class ATunaSweeperDoorActor;
class ATunaSweeperEnemyCharacter;
class ATunaSweeperExtractionPointActor;
class ATunaSweeperSlidingDoorActor;
class UTunaSweeperGameInstance;
enum class ETunaSweeperItemSlotSource : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVRTutorialRadioMessage, FName, StringKey);

/** Runs one disposable training session in the facility. Cues wait for completed gameplay actions. */
UCLASS(Blueprintable)
class TUNASWEEPER_API AVRTutorialDirector : public AActor
{
	GENERATED_BODY()
public:
	AVRTutorialDirector();
	static AVRTutorialDirector* Find(const UObject* WorldContext);

	UPROPERTY(BlueprintAssignable, Category = "Training")
	FVRTutorialRadioMessage OnRadioMessage;

	UFUNCTION(BlueprintPure, Category = "Training")
	FName GetCurrentRadioKey() const;

	bool CanUseHatch() const;
	void CompleteHatchHold();
	void RetryHatch();
	bool OpenRemoteDoor();

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FVRTutorialCourseTest;
	void ObserveInventory();
	void OnConsumed(int32 ItemId, ETunaSweeperItemSlotSource Source);
	void Cue(int32 Number);
	bool SpawnEncounter(int32 Index);
	UFUNCTION()
	void OnEnemyDestroyed(AActor* Actor);
	void MarkAction(int32 CueNumber);
	void Advance(float DeltaSeconds);

	TWeakObjectPtr<UTunaSweeperGameInstance> Game;
	TWeakObjectPtr<ATunaSweeperDoorActor> ManualDoor;
	TWeakObjectPtr<ATunaSweeperSlidingDoorActor> RemoteDoor;
	TWeakObjectPtr<ATunaSweeperExtractionPointActor> Hatch;
	TWeakObjectPtr<AActor> EnemyMarkers[2];
	TWeakObjectPtr<ATunaSweeperEnemyCharacter> Enemies[2];
	uint32 CompletedActions = 0;
	int32 CurrentCue = 0;
	float TimeOnCue = 0.f;
	float SprintDistance = 0.f;
	bool bHasWeapon = false;
	bool bHasAmmo = false;
	bool bNeedsAmmo = false;
	bool bNeedsFood = false;
	bool bOwnsSession = false;
};
