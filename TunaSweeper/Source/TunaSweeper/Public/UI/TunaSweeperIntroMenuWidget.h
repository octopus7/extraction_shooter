#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "Settings/TunaSweeperGraphicsSettingsTypes.h"
#include "Subsystem/TunaSweeperItemDataSubsystem.h"
#include "TimerManager.h"
#include "TunaSweeperIntroMenuWidget.generated.h"

class UButton;
class IHttpRequest;
class UBorder;
class UHorizontalBox;
class UImage;
class USizeBox;
class USlider;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;
class UTunaSweeperScreenFadeWidget;
class UTunaSweeperTitleWindParticleWidget;
class UTunaSweeperGraphicsSettingsWidget;
class UTunaSweeperOptionRowWidget;

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API UTunaSweeperIntroMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void PrepareForInitialViewport();

private:
	TSharedPtr<class FLeafPointer> LeafPointer;
	void EnsureOnlineCoopEntry();
	UFUNCTION() void HandleOnlineCoopClicked();
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineCoopButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OnlineCoopButtonText;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> OnlineCoopPanel;
public:
	void PrepareForPauseSettings() { bPauseSettingsMode = true; }
	void ClosePauseSettings();
	FSimpleMulticastDelegate OnPauseSettingsClosed;
	void PrepareForDifficultyAdjustment() { bDifficultyAdjustmentMode = true; }
	void CloseDifficultyAdjustment();

	FSimpleMulticastDelegate OnDifficultyAdjustmentClosed;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	FName StartTargetLevelName = FName(TEXT("BunkerMap"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float StartTransitionFadeSeconds = 0.8f;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MainMenuPanel;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> InternalTestNotice;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SaveSlotPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SaveSlotActionRow;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> StartButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StartButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> CurrentSaveSlotBox;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CurrentSaveSlotText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SlotSelectButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> SlotSelectButtonBox;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> QuitButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> LaboratoryButton;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> LaboratoryPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> LaboratoryBackButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BossDevelopmentButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BossSinglePlayerButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BossMultiplayerButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UImage> DemoBuildImage;

	// Demo notice layout is authored in WBP_IntroMenu so designers can reposition it without C++ changes.
	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DemoNoticePanel;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DemoNoticeTitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DemoNoticeMessageText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UImage> DemoNoticeArtworkImage;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DemoNoticeBackButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DemoNoticeBackButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DemoNoticeConfirmButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro|Demo Notice", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DemoNoticeConfirmButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SaveSlot1Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SaveSlot1Text;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SaveSlot2Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SaveSlot2Text;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SaveSlot3Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SaveSlot3Text;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> PrimarySaveSlotButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PrimarySaveSlotButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> DeleteSaveSlotButtonBox;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DeleteSaveSlotButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DeleteSaveSlotButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UImage> DeleteSaveSlotHoldProgressFill;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UImage> DeleteHoldGaugeFill;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BackToMainMenuButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DeleteConfirmPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmDeleteButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CancelDeleteButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SettingsPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SettingsStatusText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsGraphicsTabButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsInterfaceTabButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsDevelopmentTabButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> GraphicsSettingsPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperGraphicsSettingsWidget> TitleGraphicsSettingsWidget;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InterfaceSettingsPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DailyCombatIntroButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> MotionSicknessPreventionButton;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MasterVolumeSlider;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DevelopmentSettingsPanel;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> EnemyCombatDebugToggleButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DebugDisplayLanguageKoreanButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DebugDisplayLanguageEnglishButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> AlwaysSlowPresentationToggleButton;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> SaveDataManagementSection;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SaveDataManagementStatusText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DeleteCurrentSaveDataButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DeleteCurrentSaveDataButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperOptionRowWidget> InterfaceLanguageOptionRow;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperOptionRowWidget> DebugDisplayLanguageOptionRow;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> WindowedModeButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BorderlessWindowModeButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> FullscreenModeButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Resolution1280Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Resolution1600Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Resolution1920Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Resolution2560Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Resolution3840Button;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DLSSOffButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DLSSQualityButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DLSSBalancedButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DLSSPerformanceButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BackFromSettingsButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> LanguageEnglishButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LanguageEnglishButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> LanguageKoreanButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LanguageKoreanButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> LanguageJapaneseButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LanguageJapaneseButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmInterfaceSettingsButton;

	UPROPERTY(BlueprintReadOnly, Category = "Intro", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CancelInterfaceSettingsButton;

private:
	friend class FTitleScreenAssetTest;
	friend class FMasterVolumeSettingsTest;
	void BeginTitleSnapshot();
	void CaptureTitleSnapshot();
	void ReleaseTitleSnapshot();
	void RestoreSnapshotActors();
	TWeakObjectPtr<class UGameViewportClient> SnapshotViewport;
	TWeakObjectPtr<APlayerController> SnapshotPlayer;
	TArray<TWeakObjectPtr<AActor>> SnapshotHiddenActors;
	FDelegateHandle SnapshotDrawHandle;
	bool bOwnsRenderSuppression = false;
	UPROPERTY(Transient, meta = (BindWidgetOptional)) TObjectPtr<UImage> TitleSnapshot;
	friend class FDifficultySelectionVisualTest;
	friend class FDifficultyCandlestickAdjustmentTest;
	friend class FSaveSlotPresentationTest;
	friend class FTunaSweeperLaboratoryMenuTest;
	void EnsureLaboratoryMenu();
	void RefreshLaboratoryTexts();
	bool IsLaboratoryVisible() const;
	void EnterBossLaboratory(bool bDevelopment);
	UFUNCTION()
	void HandleLaboratoryClicked();
	UFUNCTION()
	void HandleLaboratoryBackClicked();
	UFUNCTION()
	void HandleBossDevelopmentClicked();
	UFUNCTION()
	void HandleBossSinglePlayerClicked();
	UFUNCTION()
	void HandleBossMultiplayerClicked();
	friend class FTunaSweeperCoopPresentationTest;
	UWidget* FindIntroWidget(FName Name) const;
	void BindScreenWidgets();
	void BeginSettingsEntry();
	void BeginSettingsExit();
	void RequestSettingsTab(int32 TabIndex);
	void TickMenuTransitions(float DeltaSeconds);
	void FadeInScreen(UWidget* Screen);
	UPROPERTY(EditDefaultsOnly, Category="Intro|Transitions", meta=(ClampMin="0.1"))
	float SettingsFadeDuration = 0.42f;
	UPROPERTY(EditDefaultsOnly, Category="Intro|Transitions", meta=(ClampMin="0.0"))
	float SettingsTabStagger = 0.09f;
	UPROPERTY(EditDefaultsOnly, Category="Intro|Transitions", meta=(ClampMin="0.05"))
	float SettingsTabFadeDuration = 0.18f;
	float SettingsTransitionTime = -1.0f;
	bool bSettingsExiting = false;
	bool bFinishingSettingsExit = false;
	float TabTransitionTime = -1.0f;
	int32 PendingSettingsTab = 0;
	bool bTabContentSwitched = false;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> FadingScreen;
	float ScreenFadeTime = 0.0f;
	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleSlotSelectClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleTrailerClicked();

	UFUNCTION()
	void HandleDifficultyFarmingClicked();

	UFUNCTION()
	void HandleDifficultyNormalClicked();

	UFUNCTION()
	void HandleDifficultyHardClicked();

	UFUNCTION()
	void HandleDifficultyStartClicked();

	UFUNCTION()
	void HandleDifficultyBackClicked();

	UFUNCTION()
	void HandleSaveSlot1Focused();

	UFUNCTION()
	void HandleSaveSlot2Focused();

	UFUNCTION()
	void HandleSaveSlot3Focused();

	UFUNCTION()
	void HandlePrimarySaveSlotClicked();

	UFUNCTION()
	void HandleDeleteSaveSlotClicked();

	UFUNCTION()
	void HandleDeleteSaveSlotPressed();

	UFUNCTION()
	void HandleDeleteSaveSlotReleased();

	UFUNCTION()
	void HandleBackToMainMenuClicked();

	UFUNCTION()
	void HandleConfirmDeleteClicked();

	UFUNCTION()
	void HandleCancelDeleteClicked();

	UFUNCTION()
	void HandleSettingsGraphicsTabClicked();

	UFUNCTION()
	void HandleSettingsInterfaceTabClicked();

	UFUNCTION()
	void HandleDailyCombatIntroClicked();

	UFUNCTION()
	void HandleMotionSicknessPreventionClicked();

	UFUNCTION()
	void HandleMasterVolumeChanged(float Value);
	void RefreshMasterVolume();
	void FinishMasterVolumePreview(bool bCommit);
	TOptional<int32> PreviewVolumePercent;

	UFUNCTION()
	void HandleSettingsDevelopmentTabClicked();

	UFUNCTION()
	void HandleEnemyCombatDebugToggleClicked();

	UFUNCTION()
	void HandleDebugDisplayLanguageKoreanClicked();

	UFUNCTION()
	void HandleDebugDisplayLanguageEnglishClicked();

	void HandleInterfaceLanguageStepRequested(int32 Delta);
	void HandleDebugDisplayLanguageStepRequested(int32 Delta);

	UFUNCTION()
	void HandleAlwaysSlowPresentationToggleClicked();

	UFUNCTION()
	void HandleDeleteCurrentSaveDataClicked();

	UFUNCTION()
	void HandleWindowedModeClicked();

	UFUNCTION()
	void HandleBorderlessWindowModeClicked();

	UFUNCTION()
	void HandleFullscreenModeClicked();

	UFUNCTION()
	void HandleResolution1280Clicked();

	UFUNCTION()
	void HandleResolution1600Clicked();

	UFUNCTION()
	void HandleResolution1920Clicked();

	UFUNCTION()
	void HandleResolution2560Clicked();

	UFUNCTION()
	void HandleResolution3840Clicked();

	UFUNCTION()
	void HandleDLSSOffClicked();

	UFUNCTION()
	void HandleDLSSQualityClicked();

	UFUNCTION()
	void HandleDLSSBalancedClicked();

	UFUNCTION()
	void HandleDLSSPerformanceClicked();

	UFUNCTION()
	void HandleBackFromSettingsClicked();

	UFUNCTION()
	void HandleLanguageEnglishClicked();

	UFUNCTION()
	void HandleLanguageKoreanClicked();

	UFUNCTION()
	void HandleLanguageJapaneseClicked();

	UFUNCTION()
	void HandleConfirmInterfaceSettingsClicked();

	UFUNCTION()
	void HandleCancelInterfaceSettingsClicked();

	UFUNCTION()
	void HandleVersionCheckCompleted(bool bIsAllowed, const FString& Message, const FString& UpdateUrl);

	void HandleLanguageChanged();

	void ShowMainMenu();
	void ShowDifficultySelection();
	void ShowSaveSlotSelection();
	void ShowSettingsPanel();
	void ShowGraphicsSettingsTab();
	void EnsureGraphicsSettingsWidget();
	void ShowInterfaceSettingsTab();
	void ShowDevelopmentSettingsTab();
	void HideOverlayPanels();
	void SetTitleLogoVisible(bool bVisible);
	void SelectSaveSlot(int32 SaveSlotIndex);
	void RefreshMainMenu();
	void ApplyReferenceTitleStyle();
	void TickTitleSelection(float DeltaSeconds);
	void AnimateTitleSelection(UButton* Selected, float DeltaSeconds);
	UPROPERTY(Transient)
	TObjectPtr<UImage> TitleFishCursor;
	UPROPERTY(Transient)
	TObjectPtr<UImage> TitleGoldLine;
	UPROPERTY(Transient)
	TObjectPtr<UImage> TitleGlint;
	UPROPERTY(Transient)
	TObjectPtr<UButton> TrailerModeButton;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> TitleActions;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TitleLabels;
	float TitleCursorY = 50.f;
	float TitleLightTime = 0.f;
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> TitleMenuStyleTextures;
	void RefreshDifficultySelectionPanel();
	void RefreshSaveSlotMenu();
	void RefreshSettingsPanel();
	void RefreshInterfaceSettingsPanel();
	void RefreshDevelopmentSettingsPanel();
	void RefreshSettingsSelectionStyles(const FIntPoint& CurrentResolution, EWindowMode::Type CurrentWindowMode);
	void RefreshInterfaceSelectionStyles();
	bool CanUseSharedTestSettings() const;
	void RefreshLocalizedTexts();
	void RefreshSaveSlotButton(int32 SaveSlotIndex);
	void ApplySaveSlotButtonStyle(UButton* SlotButton);
	void PresentSaveSlot(int32 Index, const struct FTunaSweeperSaveSlotSummary& Summary, bool bSelected);
	void LoadTitleGraphicsSettings();
	void SaveTitleGraphicsSettings() const;
	void ApplyDLSSSetting(ETunaSweeperTitleDLSSMode DLSSMode);
	void ApplyDLSSModeToRuntime(ETunaSweeperTitleDLSSMode DLSSMode) const;
	bool IsDLSSModeAvailable(ETunaSweeperTitleDLSSMode DLSSMode) const;
	void ApplySettingsChoiceButtonStyle(
		UButton* Button,
		const FVector2D& ButtonSize,
		bool bSelected,
		bool bPrimary = false) const;
	void ApplySettingsTabButtonStyle(UButton* Button, const FVector2D& ButtonSize, bool bSelected);
	FText BuildWindowModeText(EWindowMode::Type WindowMode) const;
	FText BuildDLSSModeText(ETunaSweeperTitleDLSSMode DLSSMode) const;
	FText BuildLanguageNameText(ETunaSweeperItemTextLanguage Language) const;
	FText ResolveUiText(FName StringKey, const FText& FallbackText) const;
	void SetNamedText(FName WidgetName, const FText& Text) const;
	void EnsureDifficultySelectionPanel();
	void SelectDifficultyStage(int32 DifficultyStage);
	void ApplyDemoNoticeVisualStyle();
	void LoadDifficultyDefinitions();
	FText BuildDifficultyTitleText(int32 DifficultyStage) const;
	FText BuildDifficultyDescriptionText(int32 DifficultyStage) const;
	FText BuildCurrentSaveSlotText(int32 SaveSlotIndex) const;
	FString FormatSaveTime(int64 LastSavedAtTicks) const;
	FString FormatPlayTime(float TotalPlaySeconds) const;
	FText BuildSaveSlotDifficultyText(int32 DifficultyStage, bool bDifficultySelected = true) const;
	bool IsSaveSlotSelectionVisible() const;
	bool IsDifficultySelectionVisible() const;
	bool CanDeleteSelectedSaveSlot() const;
	void ApplyDisplaySettings(EWindowMode::Type WindowMode);
	void ApplyResolutionSetting(const FIntPoint& Resolution);
	void ExecuteSelectedSaveSlotDelete();
	void ResetDeleteHoldProgress();
	void SetDeleteHoldProgress(float Progress);
	void ShowDeleteConfirmDialog();
	void HideDeleteConfirmDialog();
	void HideLegacyDeleteHoldGaugeWidgets();
	void EnsureDeleteSaveSlotHoldProgressWidget();
	void ConfigureDeleteSaveSlotHoldProgressFill();
	void ResetTitleViewportLayoutState();
	void RemoveDemoBuildImage();
	void EnsureTitleWindParticleOverlay();
	void RefreshDistributionPresentation();
	void RequestInternalNotice();
	UFUNCTION()
	void OpenInternalNotice();
	void CancelInternalNotice();
	bool ApplyInternalNotice(const FString& Json);
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> NoticeRequest;
	FString GetDistributionChannel() const;
	void EnsureLanguageOptionRows();
	void ApplyUnifiedControlStyles();
	void EnsureDevelopmentToggleButtonContent(
		UButton* ToggleButton,
		FName LabelWidgetName,
		FName IndicatorWidgetName);
	void BeginTravelToLevel(FName TargetLevelName, const FString& Options = FString());
	void BeginStartTravel();
	void ReloadIntroLevel();
	void OpenPendingStartTargetLevel();
	void SetStartTravelControlsEnabled(bool bEnabled);

	struct FDifficultyOptionText
	{
		int32 DifficultyStage = 1;
		FName TitleStringKey;
		FName DescriptionStringKey;
	};

	int32 SelectedSaveSlotIndex = INDEX_NONE;
	int32 SelectedDifficultyStage = INDEX_NONE;
	float DeleteHoldElapsedSeconds = 0.0f;
	bool bDeleteHoldActive = false;
	bool bDeleteConfirmVisible = false;
	bool bStartTravelPending = false;
	bool bShowingInterfaceSettingsTab = false;
	bool bShowingQATab = false;
	UPROPERTY(Transient)
	TObjectPtr<UButton> SettingsQATabButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> DisableQAMenuButton;
	UFUNCTION()
	void HandleDisableQAMenu();
	UPROPERTY(Transient)
	TObjectPtr<UWidget> QASettingsPanel;
	UPROPERTY(Transient)
	TObjectPtr<UButton> CoordinateToggleButton;
	UPROPERTY(Transient)
	TObjectPtr<UButton> ExcludeHeightToggleButton;
	UFUNCTION()
	void HandleQATabClicked();
	UFUNCTION()
	void HandleCoordinateToggle();
	UFUNCTION()
	void HandleExcludeHeightToggle();
	void SetQATabActive(bool bActive);
	void ShowQATab();
	void RefreshQAPanel();
	bool bShowingDevelopmentSettingsTab = false;
	bool bDifficultyDefinitionsLoaded = false;
	bool bDifficultyAdjustmentMode = false;
	bool bPauseSettingsMode = false;
	bool bClosingDifficultyAdjustment = false;
	ETunaSweeperTitleDLSSMode PreferredDLSSMode = ETunaSweeperTitleDLSSMode::Performance;
	float PackRefreshElapsed = 0.f;
	TMap<FString, FString> LanguagePackLabels;
	TArray<FString> AvailableLocalPacks;
	FString PendingLocalPack;
	ETunaSweeperItemTextLanguage PendingInterfaceLanguage = ETunaSweeperItemTextLanguage::English;
	FName PendingStartTargetLevelName = NAME_None;
	FString PendingTravelOptions;
	FTimerHandle StartTravelTimerHandle;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> DifficultySelectPanel;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyBackgroundImage;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DifficultyFarmingButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DifficultyNormalButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DifficultyHardButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DifficultyStartButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DifficultyBackButton;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyFarmingBackgroundImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyNormalBackgroundImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyHardBackgroundImage;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DifficultyFarmingSelectionBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DifficultyNormalSelectionBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> DifficultyHardSelectionBorder;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyFarmingIconImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyNormalIconImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DifficultyHardIconImage;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyDemoNoticeText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyFarmingTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyNormalTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyHardTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyFarmingDescriptionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyNormalDescriptionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyHardDescriptionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyStartButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DifficultyBackButtonText;


	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SettingsTabFadeTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperScreenFadeWidget> StartTravelFadeWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperTitleWindParticleWidget> TitleWindParticleOverlay;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DifficultyBackgroundTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DifficultyCardFrameTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DifficultyFarmingIconTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DifficultyNormalIconTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DifficultyHardIconTexture;

	TArray<FDifficultyOptionText> DifficultyOptionTexts;

	static constexpr float DeleteHoldDurationSeconds = 3.0f;
};
