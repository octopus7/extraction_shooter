#include "TunaSweeperIntroMenuWidgetShared.h"
#include "Settings/TunaSweeperLanguage.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "UI/TunaSweeperDebugDisplaySettings.h"
#include "UI/TunaSweeperGraphicsSettingsWidget.h"

void UTunaSweeperIntroMenuWidget::HandleStartClicked()
{
	BeginStartTravel();
}

void UTunaSweeperIntroMenuWidget::HandleSlotSelectClicked()
{
	if (TunaSweeperBuildFlavor::IsDemo())
	{
		return;
	}
	ShowSaveSlotSelection();
}

void UTunaSweeperIntroMenuWidget::HandleSettingsClicked()
{
	ShowSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UTunaSweeperIntroMenuWidget::HandleDifficultyFarmingClicked()
{
	if (DifficultyFarmingButton && GetOwningPlayer())
	{
		DifficultyFarmingButton->SetUserFocus(GetOwningPlayer());
	}
	SelectDifficultyStage(1);
}

void UTunaSweeperIntroMenuWidget::HandleDifficultyNormalClicked()
{
	if (DifficultyNormalButton && GetOwningPlayer())
	{
		DifficultyNormalButton->SetUserFocus(GetOwningPlayer());
	}
	SelectDifficultyStage(2);
}

void UTunaSweeperIntroMenuWidget::HandleDifficultyHardClicked()
{
	if (DifficultyHardButton && GetOwningPlayer())
	{
		DifficultyHardButton->SetUserFocus(GetOwningPlayer());
	}
	SelectDifficultyStage(3);
}

void UTunaSweeperIntroMenuWidget::HandleDifficultyStartClicked()
{
	if (bStartTravelPending)
	{
		return;
	}

	UTunaSweeperGameInstance* TunaGameInstance = Cast<UTunaSweeperGameInstance>(GetGameInstance());
	if (TunaSweeperBuildFlavor::IsDemo() && !bDifficultyAdjustmentMode)
	{
		if (!TunaGameInstance || !TunaGameInstance->DeleteSaveSlotAndStartNewGame(1))
		{
			if (TunaGameInstance)
			{
				if (UTunaSweeperToastSubsystem* ToastSubsystem = TunaGameInstance->GetSubsystem<UTunaSweeperToastSubsystem>())
				{
					ToastSubsystem->ShowToast(ResolveUiText(
						FName(TEXT("ui.toast.save_failed")),
						FText::FromString(TEXT("저장 데이터를 만들지 못했습니다."))));
				}
			}
			return;
		}

		TunaGameInstance->BeginScenarioBunkerEntry(NAME_None);
		BeginTravelToLevel(TunaSweeperBuildFlavor::GetBunkerLevelName());
		return;
	}

	if (SelectedDifficultyStage == INDEX_NONE)
	{
		return;
	}
	if (!TunaGameInstance ||
		!TunaGameInstance->SetActiveSaveSlotDifficultyStage(SelectedDifficultyStage, true))
	{
		return;
	}

	if (bDifficultyAdjustmentMode)
	{
		CloseDifficultyAdjustment();
		return;
	}

	BeginTravelToLevel(TunaGameInstance->ResolveInitialGameplayLevelName());
}

void UTunaSweeperIntroMenuWidget::HandleDifficultyBackClicked()
{
	if (bDifficultyAdjustmentMode)
	{
		CloseDifficultyAdjustment();
		return;
	}

	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleSaveSlot1Focused()
{
	SelectSaveSlot(1);
}

void UTunaSweeperIntroMenuWidget::HandleSaveSlot2Focused()
{
	SelectSaveSlot(2);
}

void UTunaSweeperIntroMenuWidget::HandleSaveSlot3Focused()
{
	SelectSaveSlot(3);
}

void UTunaSweeperIntroMenuWidget::HandlePrimarySaveSlotClicked()
{
	if (SelectedSaveSlotIndex == INDEX_NONE)
	{
		return;
	}

	UTunaSweeperGameInstance* TunaGameInstance = Cast<UTunaSweeperGameInstance>(GetGameInstance());
	if (!TunaGameInstance)
	{
		return;
	}

	TunaGameInstance->SetActiveSaveSlotIndex(SelectedSaveSlotIndex);
	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleDeleteSaveSlotClicked()
{
	HandleDeleteSaveSlotPressed();
}

void UTunaSweeperIntroMenuWidget::HandleDeleteSaveSlotPressed()
{
	if (!CanDeleteSelectedSaveSlot())
	{
		ResetDeleteHoldProgress();
		return;
	}

	bDeleteHoldActive = true;
	DeleteHoldElapsedSeconds = 0.0f;
	SetDeleteHoldProgress(0.0f);
}

void UTunaSweeperIntroMenuWidget::HandleDeleteSaveSlotReleased()
{
	ResetDeleteHoldProgress();
}

void UTunaSweeperIntroMenuWidget::HandleBackToMainMenuClicked()
{
	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleConfirmDeleteClicked()
{
	ExecuteSelectedSaveSlotDelete();
}

void UTunaSweeperIntroMenuWidget::HandleCancelDeleteClicked()
{
	HideDeleteConfirmDialog();
	ResetDeleteHoldProgress();
}

void UTunaSweeperIntroMenuWidget::HandleSettingsGraphicsTabClicked()
{
	RequestSettingsTab(0);
}

void UTunaSweeperIntroMenuWidget::HandleSettingsInterfaceTabClicked()
{
	RequestSettingsTab(1);
}

void UTunaSweeperIntroMenuWidget::HandleSettingsDevelopmentTabClicked()
{
	RequestSettingsTab(2);
}

void UTunaSweeperIntroMenuWidget::HandleDisableQAMenu()
{
	if (!bShowingQATab) return;
	ATunaSweeperPlayerController::SetQAMenuEnabled(false);
	if (auto* Controller = Cast<ATunaSweeperPlayerController>(GetOwningPlayer()))
		Controller->SetEnemyCombatDebugEnabled(false);
	if (UWidget* Tab = FindIntroWidget(TEXT("QATabButtonBox")))
		Tab->SetVisibility(ESlateVisibility::Collapsed);
	ShowGraphicsSettingsTab();
	if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}

void UTunaSweeperIntroMenuWidget::HandleQATabClicked()
{
	RequestSettingsTab(3);
}

void UTunaSweeperIntroMenuWidget::HandleCoordinateToggle()
{
	ATunaSweeperPlayerController::ToggleCoordinateOverlay();
	RefreshQAPanel();
}

void UTunaSweeperIntroMenuWidget::HandleExcludeHeightToggle()
{
	if (!ATunaSweeperPlayerController::IsCoordinateOverlayEnabled()) return;
	ATunaSweeperPlayerController::ToggleCoordinateHeight();
	RefreshQAPanel();
}

void UTunaSweeperIntroMenuWidget::HandleEnemyCombatDebugToggleClicked()
{
	if (!ATunaSweeperPlayerController::IsQAMenuEnabled()) return;
	const bool bEnabled = !ATunaSweeperPlayerController::GetEnemyCombatDebugPreference();
	ATunaSweeperPlayerController::SetEnemyCombatDebugPreference(bEnabled);

	if (ATunaSweeperPlayerController* PlayerController = Cast<ATunaSweeperPlayerController>(GetOwningPlayer()))
	{
		PlayerController->SetEnemyCombatDebugEnabled(bEnabled);
	}

	RefreshQAPanel();
}

void UTunaSweeperIntroMenuWidget::HandleDebugDisplayLanguageKoreanClicked()
{
	TunaSweeperDebugDisplaySettings::SetDebugDisplayLanguage(ETunaSweeperDebugDisplayLanguage::Korean);
	RefreshQAPanel();
}

void UTunaSweeperIntroMenuWidget::HandleDebugDisplayLanguageEnglishClicked()
{
	TunaSweeperDebugDisplaySettings::SetDebugDisplayLanguage(ETunaSweeperDebugDisplayLanguage::English);
	RefreshQAPanel();
}

void UTunaSweeperIntroMenuWidget::HandleInterfaceLanguageStepRequested(int32 Delta)
{
	const auto& Languages = TunaSweeperLanguage::SupportedLanguages;

	int32 CurrentIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Languages); ++Index)
	{
		if (Languages[Index] == PendingInterfaceLanguage)
		{
			CurrentIndex = Index;
			break;
		}
	}
	const int32 OfficialCount = UE_ARRAY_COUNT(Languages);
	if (PendingInterfaceLanguage == ETunaSweeperItemTextLanguage::LocalPack)
	{
		CurrentIndex = OfficialCount + AvailableLocalPacks.IndexOfByKey(PendingLocalPack);
	}
	const int32 Next = FMath::Clamp(CurrentIndex + FMath::Sign(Delta), 0, OfficialCount + AvailableLocalPacks.Num() - 1);
	PendingInterfaceLanguage = Next < OfficialCount ? Languages[Next] : ETunaSweeperItemTextLanguage::LocalPack;
	PendingLocalPack = Next < OfficialCount ? FString() : AvailableLocalPacks[Next - OfficialCount];
	RefreshInterfaceSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleDebugDisplayLanguageStepRequested(int32 Delta)
{
	const ETunaSweeperDebugDisplayLanguage CurrentLanguage =
		TunaSweeperDebugDisplaySettings::GetDebugDisplayLanguage();
	const bool bSelectKorean = Delta > 0 ||
		(CurrentLanguage == ETunaSweeperDebugDisplayLanguage::Korean && Delta == 0);
	TunaSweeperDebugDisplaySettings::SetDebugDisplayLanguage(
		bSelectKorean
			? ETunaSweeperDebugDisplayLanguage::Korean
			: ETunaSweeperDebugDisplayLanguage::English);
	RefreshQAPanel();
}

bool UTunaSweeperIntroMenuWidget::CanUseSharedTestSettings() const
{
	if (!SettingsPanel || !SettingsPanel->IsVisible() || bSettingsExiting || bStartTravelPending) return false;
#if !UE_BUILD_SHIPPING
	if (!bPauseSettingsMode && bShowingDevelopmentSettingsTab) return true;
#endif
	return bShowingQATab && ATunaSweeperPlayerController::IsQAMenuEnabled();
}

void UTunaSweeperIntroMenuWidget::HandleAlwaysSlowPresentationToggleClicked()
{
	if (!CanUseSharedTestSettings()) return;
	const bool bEnabled = !ATunaSweeperPlayerController::GetDeveloperAlwaysSlowPresentationPreference();
	ATunaSweeperPlayerController::SetDeveloperAlwaysSlowPresentationPreference(bEnabled);

	if (const ATunaSweeperPlayerController* PlayerController =
		Cast<ATunaSweeperPlayerController>(GetOwningPlayer()))
	{
		if (APawn* PlayerPawn = PlayerController->GetPawn())
		{
			if (UTunaSweeperScratchComponent* ScratchComponent =
				PlayerPawn->FindComponentByClass<UTunaSweeperScratchComponent>())
			{
				ScratchComponent->SetDeveloperAlwaysSlowPresentationEnabled(bEnabled);
			}
		}
	}

	RefreshDevelopmentSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleDeleteCurrentSaveDataClicked()
{
	if (!CanUseSharedTestSettings()) return;
	UTunaSweeperGameInstance* TunaGameInstance = Cast<UTunaSweeperGameInstance>(GetGameInstance());
	if (!TunaGameInstance)
	{
		return;
	}

	const int32 ActiveSaveSlotIndex = TunaGameInstance->GetActiveSaveSlotIndex();
	if (!TunaGameInstance->GetSaveSlotSummary(ActiveSaveSlotIndex).bHasData)
	{
		RefreshDevelopmentSettingsPanel();
		return;
	}

	const bool bDeleted = TunaGameInstance->DeleteSaveSlot(ActiveSaveSlotIndex);
	if (UTunaSweeperToastSubsystem* ToastSubsystem =
		TunaGameInstance->GetSubsystem<UTunaSweeperToastSubsystem>())
	{
		ToastSubsystem->ShowToast(bDeleted
			? ResolveUiText(
				FName(TEXT("ui.toast.save_slot_deleted")), FText::GetEmpty())
			: ResolveUiText(
				FName(TEXT("ui.toast.save_delete_failed")), FText::GetEmpty()));
	}

	if (bDeleted)
	{
		if (bPauseSettingsMode)
		{
			// ExitFromPauseMenu saves the running session, which would recreate the deleted slot.
			auto* Controller = Cast<ATunaSweeperPlayerController>(GetOwningPlayer());
			ClosePauseSettings();
			if (Controller) Controller->ResumeFromPauseMenu();
			ReloadIntroLevel();
			return;
		}
		ShowMainMenu();
		return;
	}

	RefreshMainMenu();
	RefreshDevelopmentSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleWindowedModeClicked()
{
	ApplyDisplaySettings(EWindowMode::Windowed);
}

void UTunaSweeperIntroMenuWidget::HandleBorderlessWindowModeClicked()
{
	ApplyDisplaySettings(EWindowMode::WindowedFullscreen);
}

void UTunaSweeperIntroMenuWidget::HandleFullscreenModeClicked()
{
	ApplyDisplaySettings(EWindowMode::Fullscreen);
}

void UTunaSweeperIntroMenuWidget::HandleResolution1280Clicked()
{
	ApplyResolutionSetting(FIntPoint(1280, 720));
}

void UTunaSweeperIntroMenuWidget::HandleResolution1600Clicked()
{
	ApplyResolutionSetting(FIntPoint(1600, 900));
}

void UTunaSweeperIntroMenuWidget::HandleResolution1920Clicked()
{
	ApplyResolutionSetting(FIntPoint(1920, 1080));
}

void UTunaSweeperIntroMenuWidget::HandleResolution2560Clicked()
{
	ApplyResolutionSetting(FIntPoint(2560, 1440));
}

void UTunaSweeperIntroMenuWidget::HandleResolution3840Clicked()
{
	ApplyResolutionSetting(FIntPoint(3840, 2160));
}

void UTunaSweeperIntroMenuWidget::HandleDLSSOffClicked()
{
	ApplyDLSSSetting(ETunaSweeperTitleDLSSMode::Off);
}

void UTunaSweeperIntroMenuWidget::HandleDLSSQualityClicked()
{
	ApplyDLSSSetting(ETunaSweeperTitleDLSSMode::Quality);
}

void UTunaSweeperIntroMenuWidget::HandleDLSSBalancedClicked()
{
	ApplyDLSSSetting(ETunaSweeperTitleDLSSMode::Balanced);
}

void UTunaSweeperIntroMenuWidget::HandleDLSSPerformanceClicked()
{
	ApplyDLSSSetting(ETunaSweeperTitleDLSSMode::Performance);
}

void UTunaSweeperIntroMenuWidget::HandleBackFromSettingsClicked()
{
	if (bPauseSettingsMode)
	{
		ClosePauseSettings();
		return;
	}
	if (TitleGraphicsSettingsWidget)
	{
		TitleGraphicsSettingsWidget->DiscardPendingChanges();
	}
	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleLanguageEnglishClicked()
{
	PendingInterfaceLanguage = ETunaSweeperItemTextLanguage::English;
	RefreshInterfaceSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleLanguageKoreanClicked()
{
	PendingInterfaceLanguage = ETunaSweeperItemTextLanguage::Korean;
	RefreshInterfaceSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleLanguageJapaneseClicked()
{
	PendingInterfaceLanguage = ETunaSweeperItemTextLanguage::Japanese;
	RefreshInterfaceSettingsPanel();
}

void UTunaSweeperIntroMenuWidget::HandleConfirmInterfaceSettingsClicked()
{
	if (UTunaSweeperGameInstance* TunaGameInstance = Cast<UTunaSweeperGameInstance>(GetGameInstance()))
	{
		if (PendingInterfaceLanguage == ETunaSweeperItemTextLanguage::LocalPack)
		{
			if (!TunaGameInstance->SelectLocalLanguagePack(PendingLocalPack, true)) return;
		}
		else
		{
			TunaGameInstance->SetCurrentTextLanguage(PendingInterfaceLanguage, true);
		}
	}

	FinishMasterVolumePreview(true);
	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleCancelInterfaceSettingsClicked()
{
	ShowMainMenu();
}

void UTunaSweeperIntroMenuWidget::HandleLanguageChanged()
{
	RefreshLocalizedTexts();
	RefreshMainMenu();
	if (IsSaveSlotSelectionVisible())
	{
		RefreshSaveSlotMenu();
	}
	if (SettingsPanel && SettingsPanel->GetVisibility() == ESlateVisibility::Visible)
	{
		RefreshSettingsPanel();
	}
	if (IsDifficultySelectionVisible())
	{
		RefreshDifficultySelectionPanel();
	}
}

void UTunaSweeperIntroMenuWidget::HandleVersionCheckCompleted(bool bIsAllowed, const FString& Message, const FString& UpdateUrl)
{
	if (bPauseSettingsMode) return;
	if (!bIsAllowed)
	{
		FPlatformMisc::MessageBoxExt(EAppMsgType::Ok, *Message, TEXT("버전 알림"));
		
		if (!UpdateUrl.IsEmpty())
		{
			FPlatformProcess::LaunchURL(*UpdateUrl, nullptr, nullptr);
		}
		
		FGenericPlatformMisc::RequestExit(false);
	}
}
