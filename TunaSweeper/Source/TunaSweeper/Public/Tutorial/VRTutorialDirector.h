#pragma once

#include "GameFramework/Actor.h"
#include "VRTutorialDirector.generated.h"

class ATunaSweeperDoorActor;
class ATunaSweeperExtractionPointActor;
class ATunaSweeperSlidingDoorActor;
class AVRTutorialDoorPanel;
class AVRTutorialRabbitEnemy;
class UTunaSweeperInteractableComponent;
class UTunaSweeperGameInstance;
enum class ETunaSweeperItemSlotSource : uint8;
enum class EVRTutorialInputKind : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVRTutorialRadioMessage, FName, StringKey);

/** Runs optional encounters and location-specific radio guidance in one disposable training session. */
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
	int32 GetCurrentRadioNumber() const { return CurrentCue; }
	bool IsFoodPracticeArea() const { return Area == EArea::FoodCrate; }
	UTunaSweeperInteractableComponent* GetTrainingDoorInteraction() const;

	void CompleteHatchHold();
	void BeginHatchReturn() { bHatchReturnRequested = true; }
	void RetryHatch();
	bool OpenRemoteDoor();
	void SetCombatPracticePaused(bool bPaused);
	void SetCombatPracticeRadio(EVRTutorialInputKind Kind, bool bChosen);
	bool IsEncounterActive(int32 CueNumber) const;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FVRTutorialCourseTest;
	enum class EArea : uint8 { Entry, FirstEncounter, FoodCrate, Hallway, ManualDoor, PoweredDoor, SecondEncounter, Exit };
	enum class EEncounter : uint8 { Waiting, Active, Defeated };

	void ObserveInventory();
	void OnConsumed(int32 ItemId, ETunaSweeperItemSlotSource Source);
	void Cue(int32 Number);
	void SpawnEncounter(int32 Index);
	UFUNCTION()
	void OnEnemyDestroyed(AActor* Actor);
	void UpdateCourse(const FVector& PlayerLocation, float DeltaSeconds);
	int32 SuggestedRadio() const;

	TWeakObjectPtr<UTunaSweeperGameInstance> Game;
	TWeakObjectPtr<ATunaSweeperDoorActor> ManualDoor;
	TWeakObjectPtr<ATunaSweeperSlidingDoorActor> RemoteDoor;
	TWeakObjectPtr<AVRTutorialDoorPanel> RemotePanel;
	TWeakObjectPtr<AActor> FoodCrate;
	TWeakObjectPtr<ATunaSweeperExtractionPointActor> Hatch;
	TWeakObjectPtr<AActor> EnemyMarkers[2];
	TWeakObjectPtr<AVRTutorialRabbitEnemy> TrainingEnemies[2];
	bool bCombatPracticePaused = false;
	FName CombatPracticeRadio;
	EEncounter Encounters[2] = { EEncounter::Waiting, EEncounter::Waiting };
	EArea Area = EArea::Entry;
	int32 CurrentCue = 0;
	int32 LastSpokenCue = 0;
	float TimeOnCue = 0.f;
	bool bEquippedWithAmmo = false;
	bool bPistolLoaded = false;
	bool bHasReloaded = false;
	bool bJacketEquipped = false;
	bool bFoodInBag = false;
	bool bFoodInQuickSlot = false;
	bool bAteFood = false;
	bool bUsedFoodQuickSlot = false;
	bool bPlayingDragRadio = false;
	bool bHasVest = false;
	bool bInitializedVitals = false;
	bool bNeedsAmmo = false;
	bool bOwnsSession = false;
	bool bHatchReturnRequested = false;
};
