#pragma once

#include "CoreMinimal.h"
#include "GenericTeamAgentInterface.h"
#include "GameFramework/PlayerController.h"
#include "Quest/TunaSweeperQuestTypes.h"
#include "Subsystem/TunaSweeperScenarioSubsystem.h"
#include "Subsystem/TunaSweeperItemDataSubsystem.h"
#include "TimerManager.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "UI/TunaSweeperDialogueWidget.h"
#include "TunaSweeperPlayerController.generated.h"

class ACameraActor;
class AVRTutorialDirector;
class ATunaSweeperTopDownCharacter;
class UTunaSweeperGameInstance;
class ATunaSweeperHopperEnemyCharacter;
class UTunaSweeperGameHudWidget;
class UTunaSweeperIntroMenuWidget;
class UTunaSweeperStartupLogoWidget;
class UStartupLanguageGPT62Sol;
class UTunaSweeperPauseMenuWidget;
class UTunaSweeperQuestWidget;
class UTunaSweeperScenarioPresentationWidget;
class UTunaSweeperScreenFadeWidget;
class UInputAction;
class UEnhancedInputComponent;
class ATunaSweeperPickupItemActor;
class ATunaSweeperWardrobeActor;
class ATunaSweeperQuestRewardLockerActor;
class ATunaSweeperDebugArmoryActor;
struct FInputActionValue;

class AWaveDefenseDirector;
class UWaveDefensePanelGPT61Terra;
class UWaveDefenseHUDGPT61Terra;
class AIconEditorTerminal;
class UIconEditorGPT6Astra;
class UEncyclopediaPanelGPT6Astra;
class AEncyclopediaTerminal;
class AGrandfatherClock;
class UFloorClockGPT63Astra;

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API ATunaSweeperPlayerController : public APlayerController, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	ATunaSweeperPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void UpdateHiddenComponents(const FVector& ViewLocation, TSet<FPrimitiveComponentId>& HiddenComponents) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual bool IsMoveInputIgnored() const override;
	virtual void ProcessPlayerInput(float DeltaTime, bool bGamePaused) override;
	virtual void FlushPressedKeys() override;
	virtual void BuildInputStack(TArray<UInputComponent*>& InputStack) override;
	bool StartHopperShot(ATunaSweeperHopperEnemyCharacter* Hopper, bool bEjection, float Duration);
	bool IsHopperShotActive() const { return HopperCamera != nullptr; }
	bool IsViewingHopper(const AActor* Actor) const;
	virtual void Tick(float DeltaTime) override;
	virtual void OnUnPossess() override;
	virtual void SetupInputComponent() override;
	virtual void SetGenericTeamId(const FGenericTeamId& TeamID) override;
	virtual FGenericTeamId GetGenericTeamId() const override;
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	UTunaSweeperGameHudWidget* GetGameHudWidget() const { return GameHudWidget; }

	void TogglePauseMenu();
	void ResumeFromPauseMenu();
	void ExitFromPauseMenu(bool bQuitGame);
	bool IsPauseMenuOpen() const { return PauseMenuWidget != nullptr || IconEditorPanel != nullptr || EncyclopediaPanel != nullptr || ClockPanel != nullptr; }

	static bool IsPauseMenuKey(const FKey& Key, const UWorld* World);

	/** Device-local development preference; it is deliberately separate from save-slot data. */
	static bool GetEnemyCombatDebugPreference();
	static void SetEnemyCombatDebugPreference(bool bEnabled);

	/** Device-local development preference; it keeps the scratch slow-motion presentation active. */
	static bool GetDeveloperAlwaysSlowPresentationPreference();
	static void SetDeveloperAlwaysSlowPresentationPreference(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Debug")
	void SetEnemyCombatDebugEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Debug")
	bool IsEnemyCombatDebugEnabled() const { return bEnemyCombatDebugEnabled; }
	static bool IsQAMenuEnabled();
	static void SetQAMenuEnabled(bool bEnabled);
	static bool IsCoordinateOverlayEnabled();
	static bool IsCoordinateHeightExcluded();
	static void ToggleCoordinateOverlay();
	static void ToggleCoordinateHeight();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ToggleInventoryOnlyPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ToggleMapPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenLootContainerPanel(const FTunaSweeperLootContainerInstance& ContainerInstance);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenStoragePanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenShopPanel(int32 ShopId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenWorkbenchPanel(int32 WorkbenchId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenWorkbenchCraftPanel(int32 WorkbenchId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenWorkbenchDismantlePanel(int32 WorkbenchId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void OpenWorkbenchBlueprintRegisterPanel(int32 WorkbenchId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	bool OpenDifficultyAdjustmentPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	bool OpenResearchPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Wardrobe")
	bool OpenWardrobePanel(ATunaSweeperWardrobeActor* WardrobeActor);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Wardrobe")
	bool TryEquipWardrobeOutfit(FName OutfitId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Wardrobe")
	void CloseWardrobePanel();

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Wardrobe")
	bool IsWardrobeInteractionValid() const;

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|DebugArmory")
	bool OpenDebugArmoryPanel(ATunaSweeperDebugArmoryActor* ArmoryActor);
	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|DebugArmory")
	bool TrySupplyDebugArmoryItem(int32 ItemId, int32 Quantity);
	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|DebugArmory")
	void CloseDebugArmoryPanel();
	UFUNCTION(BlueprintPure, Category = "TunaSweeper|DebugArmory")
	bool IsDebugArmoryInteractionValid() const;
	bool GetDebugArmoryCatalog(TArray<FTunaSweeperItemDefinition>& OutItems) const;

	bool OpenWaveDefensePanel(AWaveDefenseDirector* Director);
	void CloseWaveDefensePanel();
	bool OpenIconEditorPanel(AIconEditorTerminal* Terminal);
	UFUNCTION()
	void CloseIconEditorPanel();
	bool OpenEncyclopedia(AEncyclopediaTerminal* Terminal);
	bool OpenFloorClock(AGrandfatherClock* Clock);
	bool IsFloorClockOpen() const { return ClockPanel != nullptr; }
	void CloseFloorClock();
	bool ConfirmFloorClock(int32 TargetMinute);
	UFUNCTION(BlueprintCallable, Category = "Encyclopedia") void CloseEncyclopedia();
	bool IsEncyclopediaOpen() const { return EncyclopediaPanel != nullptr; }
	bool IsIconEditorOpen() const { return IconEditorPanel != nullptr; }
	
	bool OpenQuestRewardLockerPanel(ATunaSweeperQuestRewardLockerActor* LockerActor);
	bool TryReceiveQuestReward(int32 Index);
	void CloseQuestRewardLockerPanel();
	bool IsQuestRewardLockerInteractionValid() const;

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Workbench")
	void DropWorkbenchOverflowItems(const TArray<FTunaSweeperItemStack>& OverflowItems);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Quest")
	void OpenQuestPanel(int32 QuestId, FName InteractionProviderId = NAME_None);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Memo")
	void OpenMemoPanel(int32 MemoId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Input")
	void ApplyDefaultGameInputMode();
	// Restore the current modal policy without clearing movement/look locks.
	void RestoreInputModeAfterTransientModal() { ApplyDefaultGameInputModeInternal(false); }
	void BeginTutorialChoice(UUserWidget& Choice);
	void EndTutorialChoice(UUserWidget& Choice);
	bool IsTutorialChoiceOpen() const { return TutorialChoice.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Input")
	bool IsInventoryUiOpen() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Housing")
	bool IsHousingPlacementActive() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Housing")
	bool IsHousingModeOpen() const;

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Housing")
	bool OpenHousingMode();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Housing")
	bool StartHousingFacilityPlacement(FName FacilityId, FGuid ExistingInstanceId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Housing")
	bool TryCommitHousingPlacement();

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|Dialogue")
	bool IsDialogueSequenceActive() const { return bDialogueSequenceActive; }
	void SetEndingInputLock(bool bLocked);
	/** Swap the paused camera tick mode for the duration of a local cinematic. */
	bool SetLaunchCameraFullTickWhenPaused(bool bEnabled)
	{
		const bool bPrevious = bShouldPerformFullTickWhenPaused;
		bShouldPerformFullTickWhenPaused = bEnabled;
		return bPrevious;
	}

	bool TryGetCursorWorldPointOnPlane(float PlaneZ, FVector& OutWorldPoint) const;

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Dialogue")
	bool StartDialogueSequence(const TArray<FTunaSweeperDialogueLine>& DialogueLines, FName CompletionFlag);
	bool StartDialogueWithCallback(const TArray<FTunaSweeperDialogueLine>& Lines, FSimpleDelegate OnFinished);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Scenario")
	bool StartScenarioForTrigger(FName TriggerName, bool bForceReplay = false);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Quest")
	bool PlayQuestPresentation(int32 QuestId, ETunaSweeperQuestPresentationTrigger Trigger);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Dialogue")
	void MoveDialogueCameraToFocusLocation(FVector FocusLocation, float BlendSeconds = 0.75f);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Dialogue")
	void ReturnDialogueCameraToPlayer(float BlendSeconds = 0.9f);

	bool TryHandleHoveredItemInteract();

	TArray<FKey> GetQuickSlotKeys(int32 SlotNumber) const;
	TArray<FKey> GetAmmoSelectKeys() const;
	const FVRTutorialInputPrompt& GetVRTrainingInputPrompt() const { return VRTrainingPrompt; }
	bool GetVRTrainingFoodQuickSlot(FTunaSweeperItemSlotReference& OutSlot, TArray<FKey>& OutKeys) const;
	static const FKey& GetInventoryUseKey() { return EKeys::U; }
	bool HandleVRTrainingHudKey(const FKey& Key, bool bRepeat);
	bool ShouldBlockVRTrainingHudClick(const FKey& Key, const FVector2D& ScreenPosition);
	bool TryVRTrainingDoorInteraction();
	void CompleteVRTrainingShot(EVRTutorialInputKind Shot);

protected:
	friend class FTunaWardrobeInteractionTest;
	friend class FTunaQuestRewardLockerInteractionTest;
	friend class FTunaDebugArmoryTest;
	void UpdateDebugArmoryInteraction();
	UPROPERTY(Transient)
	TWeakObjectPtr<ATunaSweeperDebugArmoryActor> ActiveDebugArmoryActor;
	void UpdateWardrobeInteraction();
	void UpdateQuestRewardLockerInteraction();
	UPROPERTY(Transient)
	TWeakObjectPtr<ATunaSweeperQuestRewardLockerActor> ActiveQuestRewardLockerActor;

	UPROPERTY(Transient)
	TWeakObjectPtr<ATunaSweeperWardrobeActor> ActiveWardrobeActor;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperPauseMenuWidget> PauseMenuWidget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSoftClassPtr<UTunaSweeperGameHudWidget> GameHudWidgetClass;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTunaSweeperGameHudWidget> GameHudWidget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	TSoftClassPtr<UTunaSweeperIntroMenuWidget> IntroMenuWidgetClass;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	TObjectPtr<UTunaSweeperIntroMenuWidget> IntroMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperStartupLogoWidget> StartupLogoWidget;

	UPROPERTY(Transient)
	TObjectPtr<UStartupLanguageGPT62Sol> StartupLanguageWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTunaSweeperIntroMenuWidget> DifficultyAdjustmentWidget;

	UPROPERTY(BlueprintReadOnly, Category = "Scenario")
	TObjectPtr<UTunaSweeperScenarioPresentationWidget> ScenarioPresentationWidget;

	UPROPERTY(BlueprintReadOnly, Category = "Scenario")
	TObjectPtr<UTunaSweeperScreenFadeWidget> ScreenFadeWidget;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<UTunaSweeperDialogueWidget> DialogueWidget;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<ACameraActor> DialogueCameraActor;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Quest")
	TSoftClassPtr<UTunaSweeperQuestWidget> QuestWidgetClass;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UTunaSweeperQuestWidget> QuestWidget;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TArray<TSoftObjectPtr<UInputAction>> QuickSlotActions;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> MeleeQuickSlotAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> DropAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Debug")
	TSoftObjectPtr<UInputAction> ToggleEnemyCombatDebugAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot")
	TSoftClassPtr<ATunaSweeperPickupItemActor> PickupItemActorClass;

private:
	TWeakObjectPtr<UUserWidget> TutorialChoice;
	TOptional<ESlateVisibility> TutorialChoiceHudVisibility;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FVRTutorialInputGateTest;
	friend class FTunaRocketItemUseTest;
	friend class FTunaLootWalkTest;
#endif
	void InitializeVRTrainingInput();
	void TrackVRTrainingLootPanel(const FTunaSweeperLootContainerInstance& Container);
	void UpdateLootContainerReach();
	void UpdateVRTrainingFoodPanel();
	void RefreshVRTrainingInput();
	void EndVRTrainingCombatInput();
	FVRTutorialInputPrompt ResolveVRTrainingPrompt(ATunaSweeperTopDownCharacter& Trainee, UTunaSweeperGameInstance& Game);
	TArray<FKey> GetMappedActionKeys(const UInputAction* Action) const;
	bool IsVRTrainingKeyAllowed(const FKey& Key) const;
	bool FilterVRTrainingKey(const FInputKeyEventArgs& Event, bool bWasHeld = false);
	bool CanUseVRTrainingHoveredFood() const;
	void OnVRTrainingConsumableUsed(int32 ItemId, ETunaSweeperItemSlotSource Source);
	TWeakObjectPtr<AVRTutorialDirector> VRTrainingDirector;
	FVRTutorialInputPrompt VRTrainingPrompt;
	TArray<FKey> VRTrainingSupportingKeys;
	TSet<FKey> VRTrainingKeysAwaitingRelease;
	int32 VRTrainingFightCue = 0;
	bool bVRTrainingHipFired = false;
	bool bVRTrainingAimedShot = false;
	int32 VRTrainingFoodAtCrateOpen = INDEX_NONE;
	bool bVRTrainingShowedFoodPanel = false;
	bool bVRTrainingWaitForBagClose = false;
	bool bVRTrainingUsedFoodQuickSlot = false;
	bool bVRTrainingChoseSprint = false;
	bool bVRTrainingSprinted = false;

	void BindPauseMenuKeys(UInputComponent* Controls);
	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> WallJibSeatInput;
	void UpdateHopperShot(float DeltaSeconds);
	void FrameHopperShot();
	void EndHopperShot(bool bRestoreView);
	UPROPERTY(Transient) TObjectPtr<ACameraActor> HopperCamera;
	TWeakObjectPtr<ATunaSweeperHopperEnemyCharacter> HopperSubject;
	TWeakObjectPtr<AActor> HopperReturnView;
	TOptional<FTransform> InterruptedBoardingView;
	float InterruptedBoardingFOV = 0.f;
	TSet<FKey> PhysicalKeysDown;
	TSet<FKey> HopperKeysAwaitingRelease;
	float HopperShotTime = 0.f;
	float HopperShotDuration = 0.f;
	float HopperCameraSide = 1.f;
	bool bHopperEjection = false;
	bool bHopperReturning = false;
	bool bHopperPreviousCursor = false;
	ESlateVisibility HopperPreviousHudVisibility = ESlateVisibility::Visible;
	UPROPERTY(Transient) TObjectPtr<UWaveDefensePanelGPT61Terra> WaveDefensePanel;
	UPROPERTY(Transient) TObjectPtr<UWaveDefenseHUDGPT61Terra> WaveDefenseHUD;
	UPROPERTY(Transient) TObjectPtr<UIconEditorGPT6Astra> IconEditorPanel;
	TWeakObjectPtr<AIconEditorTerminal> ActiveIconEditorTerminal;
	bool bIconEditorPausedGame = false;
	void UpdateIconEditorInteraction();
	UPROPERTY(Transient) TObjectPtr<UEncyclopediaPanelGPT6Astra> EncyclopediaPanel;
	TWeakObjectPtr<AEncyclopediaTerminal> ActiveEncyclopediaTerminal;
	bool bEncyclopediaPausedGame = false;
	void UpdateEncyclopedia();

	UPROPERTY(Transient) TObjectPtr<UFloorClockGPT63Astra> ClockPanel;
	TWeakObjectPtr<AGrandfatherClock> ActiveClock;
	bool bClockPausedGame = false;
	bool CanUseFloorClock(const AGrandfatherClock* Clock) const;
	void UpdateFloorClock();
	friend class FFloorClockInteractionTest;
	void ApplyDefaultGameInputModeInternal(bool bReleaseGameplayInputLocks);

	void EnsureGameHudWidget();
	void EnsureIntroMenuWidget();
	bool TryStartDeveloperLogo();
	bool bDeveloperLogoSkippedByDailyLimit = false;
	void HandleDeveloperLogoFinished(bool bVideoCompleted);
	bool TryShowStartupLanguage();
	void HandleStartupLanguageSelected(ETunaSweeperItemTextLanguage Language);
	void CompleteStartupLanguageTransition();
	void EnsureScenarioPresentationWidget();
	void BindHousingStateChanged();
	void HandleHousingStateChanged();
	void HandleDifficultyAdjustmentWidgetClosed();
	void ApplyInitialTitleDisplaySettings();
	FName TitleDofTag;
	void ApplyLevelBgmState();
	bool ShowBunkerEntryFadeIfNeeded();
	void QueueScenarioTrigger(FName TriggerName);
	void StartPendingScenarioPresentation();
	void HandleQuestScenarioTrigger();
	FName GetCurrentScenarioLevelName() const;
	void HandleDialogueLineActivated(const FTunaSweeperDialogueLine& DialogueLine);
	void HandleDialogueFinished();
	void FinishDialogueCameraReturn();
	void CancelPawnGameplayActions() const;
	bool IsIntroMap() const;
	bool IsOpeningScenarioMap() const;
	bool IsBunkerMap() const;
	bool IsRaidMap() const;
	bool GetMouseAimPointOnPlane(
		float PlaneZ,
		const FVector2D& ScreenOffset,
		FVector& OutAimPoint,
		FHitResult* OutAimHit = nullptr) const;
	bool FindDropLocationNearPlayer(FVector& OutDropLocation) const;
	ATunaSweeperPickupItemActor* SpawnDroppedPickupItem(int32 ItemId, int32 Quantity);
	void HandleQuickSlot(int32 SlotNumber);
	void HandleMeleeQuickSlotPressed();
	void HandleUseHoveredItem();
	void HandleToggleHoveredInventorySortLock();
	void HandleDrop(const FInputActionValue& Value);
	void HandleToggleEnemyCombatDebug(const FInputActionValue& Value);
	void ToggleEnemyCombatDebug();
	void HandleCoordinateOverlay() { ToggleCoordinateOverlay(); }
	void ApplyEnemyCombatDebugVisibility();
	void HandleMeleeQuickSlot(const FInputActionValue& Value);
	void HandleQuickSlot1(const FInputActionValue& Value);
	void HandleQuickSlot2(const FInputActionValue& Value);
	void HandleQuickSlot3(const FInputActionValue& Value);
	void HandleQuickSlot4(const FInputActionValue& Value);
	void HandleQuickSlot5(const FInputActionValue& Value);
	void HandleQuickSlot6(const FInputActionValue& Value);
	void HandleQuickSlot7(const FInputActionValue& Value);
	void HandleQuickSlot8(const FInputActionValue& Value);
	void HandleHousingRotateLeft();
	void HandleHousingRotateRight();
	void HandleHousingCancel();
	void HandleHousingFacilityContextMenuPressed();
	void RestoreGameplayState(float HousingCameraBlendSeconds);
	void BeginHousingCameraMode();
	void EndHousingCameraMode(float BlendSeconds);
	void UpdateHousingCamera(float DeltaTime);
	void SetHousingCharacterVisualHidden(bool bShouldHide) const;
	FVector ResolveHousingCameraFocusLocation() const;
	FRotator ResolveHousingCameraRotation() const;
	FVector CalculateHousingCameraLocation(const FVector& FocusLocation, const FRotator& CameraRotation) const;
	void ClampHousingCameraFocusLocation(FVector& InOutFocusLocation) const;
	FVector2D GetHousingCameraMoveInput() const;
	void HandleHousingMoveForwardPressed();
	void HandleHousingMoveForwardReleased();
	void HandleHousingMoveBackwardPressed();
	void HandleHousingMoveBackwardReleased();
	void HandleHousingMoveRightPressed();
	void HandleHousingMoveRightReleased();
	void HandleHousingMoveLeftPressed();
	void HandleHousingMoveLeftReleased();
	void TryFlushPendingBunkerItemStateSave();
	bool CanFlushPendingBunkerItemStateSave() const;

	FTimerHandle ScenarioTriggerTimerHandle;
	FTimerHandle DialogueCameraReturnTimerHandle;
	FName ActiveDialogueCompletionFlag;
	FSimpleDelegate DialogueReturned;
	FTunaSweeperScenarioPresentation PendingScenarioPresentation;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> HousingCameraActor;
	FVector HousingCameraFocusLocation = FVector::ZeroVector;
	bool bDialogueSequenceActive = false;
	bool bDialogueCameraHasFocus = false;
	bool bHousingCameraActive = false;
	bool bHousingMoveForwardHeld = false;
	bool bHousingMoveBackwardHeld = false;
	bool bHousingMoveRightHeld = false;
	bool bHousingMoveLeftHeld = false;
	bool bEnemyCombatDebugEnabled = false;
};
