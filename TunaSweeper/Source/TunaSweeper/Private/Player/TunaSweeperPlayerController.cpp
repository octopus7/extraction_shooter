#include "Player/TunaSweeperPlayerController.h"
#include "Interaction/TutorialEntryKiosk.h"
#include "Interaction/WallJibSeat.h"
#include "UI/Astra/IconEditorGPT6Astra.h"
#include "UI/Astra/EncyclopediaGPT6Astra.h"
#include "UI/Astra/FloorClockGPT63Astra.h"

#include "Blueprint/UserWidget.h"
#include "HAL/IConsoleManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "AI/TunaSweeperEnemyCharacter.h"
#include "Component/TunaSweeperEnemySensorDebugComponent.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Components/CapsuleComponent.h"
#include "Subsystem/TunaSweeperOcclusionRevealSubsystem.h"
#include "EnhancedInputComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "EngineUtils.h"
#include "EngineUtils.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Subsystem/TunaSweeperProgressTelemetrySubsystem.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "Housing/TunaSweeperHousingAreaActor.h"
#include "Interaction/TunaSweeperPickupItemActor.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Subsystem/TunaSweeperKeyboardInputSubsystem.h"
#include "Subsystem/TunaSweeperBgmSubsystem.h"
#include "Subsystem/TunaSweeperHousingSubsystem.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"
#include "Subsystem/TunaSweeperQuestSubsystem.h"
#include "Subsystem/TunaSweeperAchievementSubsystem.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperIntroMenuWidget.h"
#include "Title/TitleTransfer.h"
#include "Scenario/TrailerGameMode.h"
#include "UI/TunaSweeperStartupLogoWidget.h"
#include "UI/Sol62/StartupLanguageGPT62Sol.h"
#include "UI/TunaSweeperStartupLogoFlow.h"
#include "UI/TunaSweeperPauseMenuWidget.h"
#include "UI/TunaSweeperQuestWidget.h"
#include "UI/TunaSweeperScenarioPresentationWidget.h"
#include "UI/TunaSweeperScreenFadeWidget.h"
#include "TimerManager.h"

namespace TunaSweeperDropPlacement
{
	constexpr float DropRootHeight = 8.0f;
	constexpr float GroundTraceUp = 500.0f;
	constexpr float GroundTraceDown = 900.0f;
	constexpr float MinGroundNormalZ = 0.72f;
	constexpr float ClearanceRadius = 38.0f;
	constexpr float ClearanceHalfHeight = 48.0f;
	constexpr float ClearanceBottomLift = 4.0f;
	constexpr float ExistingPickupSpacing = 74.0f;
	constexpr float CandidateDistances[] = { 118.0f, 156.0f, 204.0f, 264.0f };
	constexpr float CandidateAngles[] = { 0.0f, 32.0f, -32.0f, 64.0f, -64.0f, 104.0f, -104.0f, 180.0f };

	FVector GetPlanarForwardVector(const APawn* Pawn)
	{
		FVector Forward = Pawn ? Pawn->GetActorForwardVector() : FVector::ForwardVector;
		Forward.Z = 0.0f;
		if (!Forward.Normalize())
		{
			return FVector::ForwardVector;
		}
		return Forward;
	}

	bool IsGroundHitUsable(const FHitResult& Hit)
	{
		if (!Hit.bBlockingHit || Hit.ImpactNormal.Z < MinGroundNormalZ)
		{
			return false;
		}

		const UPrimitiveComponent* HitComponent = Hit.GetComponent();
		return HitComponent && HitComponent->GetCollisionObjectType() == ECC_WorldStatic;
	}

	bool HasExistingPickupTooClose(UWorld* World, const FVector& Location)
	{
		if (!World)
		{
			return true;
		}

		for (TActorIterator<ATunaSweeperPickupItemActor> ActorIt(World); ActorIt; ++ActorIt)
		{
			const ATunaSweeperPickupItemActor* PickupItemActor = *ActorIt;
			if (IsValid(PickupItemActor) &&
				FVector::DistSquared2D(PickupItemActor->GetActorLocation(), Location) < FMath::Square(ExistingPickupSpacing))
			{
				return true;
			}
		}

		return false;
	}

	bool HasBlockingOverlap(UWorld* World, const FVector& FloorLocation)
	{
		if (!World)
		{
			return true;
		}

		FCollisionObjectQueryParams ObjectQueryParams;
		ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldStatic);
		ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldDynamic);
		ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn);
		ObjectQueryParams.AddObjectTypesToQuery(ECC_PhysicsBody);

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TunaSweeperDropPlacementOverlap), false);
		const FVector ClearanceCenter =
			FloorLocation + FVector(0.0f, 0.0f, ClearanceHalfHeight + ClearanceBottomLift);
		TArray<FOverlapResult> Overlaps;
		const bool bHasOverlap = World->OverlapMultiByObjectType(
			Overlaps,
			ClearanceCenter,
			FQuat::Identity,
			ObjectQueryParams,
			FCollisionShape::MakeCapsule(ClearanceRadius, ClearanceHalfHeight),
			QueryParams);
		return bHasOverlap;
	}
}

namespace TunaSweeperHoveredItemInteraction
{
	bool TryFindEquipmentTarget(
		UTunaSweeperGameInstance* TunaGameInstance,
		const FTunaSweeperItemSlotReference& SourceSlot,
		bool bRequireEmptyTarget,
		FTunaSweeperItemSlotReference& OutTargetSlot)
	{
		if (!TunaGameInstance || SourceSlot.Source == ETunaSweeperItemSlotSource::Equipment)
		{
			return false;
		}

		const TArray<FTunaSweeperInventorySlot>& EquipmentSlots = TunaGameInstance->GetEquipmentSlots();
		for (int32 SlotIndex = 0; SlotIndex < EquipmentSlots.Num(); ++SlotIndex)
		{
			if (bRequireEmptyTarget != EquipmentSlots[SlotIndex].IsEmpty())
			{
				continue;
			}

			FTunaSweeperItemSlotReference TargetSlot;
			TargetSlot.Source = ETunaSweeperItemSlotSource::Equipment;
			TargetSlot.SlotIndex = SlotIndex;
			if (TunaGameInstance->CanMoveItemBetweenSlots(SourceSlot, TargetSlot))
			{
				OutTargetSlot = TargetSlot;
				return true;
			}
		}

		return false;
	}

	bool TryFindFirstInventoryTarget(
		UTunaSweeperGameInstance* TunaGameInstance,
		const FTunaSweeperItemSlotReference& SourceSlot,
		FTunaSweeperItemSlotReference& OutTargetSlot)
	{
		if (!TunaGameInstance)
		{
			return false;
		}

		if (TunaGameInstance->TryFindFirstStackTargetSlot(
			SourceSlot,
			ETunaSweeperItemSlotSource::Inventory,
			OutTargetSlot))
		{
			return true;
		}

		const TArray<FTunaSweeperInventorySlot>& InventorySlots = TunaGameInstance->GetInventorySlots();
		for (int32 SlotIndex = 0; SlotIndex < InventorySlots.Num(); ++SlotIndex)
		{
			if (!InventorySlots[SlotIndex].IsEmpty())
			{
				continue;
			}

			FTunaSweeperItemSlotReference TargetSlot;
			TargetSlot.Source = ETunaSweeperItemSlotSource::Inventory;
			TargetSlot.SlotIndex = SlotIndex;
			if (TunaGameInstance->CanMoveItemBetweenSlots(SourceSlot, TargetSlot))
			{
				OutTargetSlot = TargetSlot;
				return true;
			}
		}

		return false;
	}

	bool TryFindFirstStorageTarget(
		UTunaSweeperGameInstance* TunaGameInstance,
		const FTunaSweeperItemSlotReference& SourceSlot,
		FTunaSweeperItemSlotReference& OutTargetSlot)
	{
		if (!TunaGameInstance)
		{
			return false;
		}

		if (TunaGameInstance->TryFindFirstStackTargetSlot(
			SourceSlot,
			ETunaSweeperItemSlotSource::Storage,
			OutTargetSlot))
		{
			return true;
		}

		const TArray<FTunaSweeperInventorySlot>& StorageSlots = TunaGameInstance->GetStorageSlots();
		for (int32 SlotIndex = 0; SlotIndex < FMath::Min(StorageSlots.Num(), TunaGameInstance->GetAccessibleStorageSlotCount()); ++SlotIndex)
		{
			if (!StorageSlots[SlotIndex].IsEmpty())
			{
				continue;
			}

			FTunaSweeperItemSlotReference TargetSlot;
			TargetSlot.Source = ETunaSweeperItemSlotSource::Storage;
			TargetSlot.SlotIndex = SlotIndex;
			if (TunaGameInstance->CanMoveItemBetweenSlots(SourceSlot, TargetSlot))
			{
				OutTargetSlot = TargetSlot;
				return true;
			}
		}

		return false;
	}

	bool IsCarriedInventorySource(ETunaSweeperItemSlotSource Source)
	{
		return Source == ETunaSweeperItemSlotSource::Inventory ||
			Source == ETunaSweeperItemSlotSource::Equipment ||
			Source == ETunaSweeperItemSlotSource::AuxiliaryBag;
	}

	void ShowInsufficientSpaceMessage()
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				TEXT("\uACF5\uAC04\uC774 \uBD80\uC871\uD569\uB2C8\uB2E4"));
		}
	}
}

namespace TunaSweeperIntroMap
{
	void ApplyDepthOfField(FName Tag)
	{
		// Keep scalability changes underneath this temporary layer, including changes made in the menu.
		auto SetGather = [Tag](const TCHAR* Name, int32 Value)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				Variable->Set(Value, ECVF_SetByTemp, Tag);
			}
		};
		SetGather(TEXT("r.DOF.Gather.PostfilterMethod"), 1); // Median 3x3
		SetGather(TEXT("r.DOF.Gather.AccumulatorQuality"), 1);
		SetGather(TEXT("r.DOF.Gather.RingCount"), 5);
	}
}

namespace TunaSweeperEnemyCombatDebugSettings
{
	const TCHAR* SectionName = TEXT("TunaSweeper.DevelopmentSettings");
	const TCHAR* EnabledKey = TEXT("bEnemyCombatDebugEnabled");
	const TCHAR* DeveloperAlwaysSlowPresentationEnabledKey = TEXT("bDeveloperAlwaysSlowPresentationEnabled");
}

namespace TunaSweeperDialoguePresentation
{
	const FName LevelEnteredTrigger(TEXT("level_entered"));
	const FName QuestStateChangedTrigger(TEXT("quest_state_changed"));
	constexpr float CameraReturnBlendSeconds = 0.9f;
	constexpr float DialogueCameraDistance = 1200.0f;
	const FRotator DialogueCameraRotation(-60.0f, 0.0f, 0.0f);

	FVector CalculateCameraLocationForFocus(const FVector& FocusLocation)
	{
		return FocusLocation - DialogueCameraRotation.Vector() * DialogueCameraDistance;
	}
}

namespace TunaSweeperHousingCamera
{
	constexpr float BlendSeconds = 0.35f;
	constexpr float Distance = 1900.0f;
	constexpr float PitchDegrees = -68.0f;
	constexpr float FOV = 70.0f;
	constexpr float MoveSpeed = 900.0f;
}

DEFINE_LOG_CATEGORY_STATIC(LogTunaSweeperHousingInput, Log, All);

void ATunaSweeperPlayerController::SetGenericTeamId(const FGenericTeamId& TeamID)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (UTunaSweeperFactionComponent* FactionComponent =
			ControlledPawn->FindComponentByClass<UTunaSweeperFactionComponent>())
		{
			FactionComponent->SetFactionId(TeamID.GetId());
		}
	}
}

FGenericTeamId ATunaSweeperPlayerController::GetGenericTeamId() const
{
	const APawn* ControlledPawn = GetPawn();
	const UTunaSweeperFactionComponent* FactionComponent = ControlledPawn
		? ControlledPawn->FindComponentByClass<UTunaSweeperFactionComponent>()
		: nullptr;
	return FactionComponent && TunaSweeperFactionIds::IsValid(FactionComponent->GetFactionId())
		? FGenericTeamId(FactionComponent->GetFactionId())
		: FGenericTeamId::NoTeam;
}

ETeamAttitude::Type ATunaSweeperPlayerController::GetTeamAttitudeTowards(const AActor& Other) const
{
	const UWorld* World = GetWorld();
	const UTunaSweeperFactionSubsystem* FactionSubsystem =
		World ? World->GetSubsystem<UTunaSweeperFactionSubsystem>() : nullptr;
	const APawn* ControlledPawn = GetPawn();
	if (!FactionSubsystem || !ControlledPawn)
	{
		return ETeamAttitude::Neutral;
	}

	switch (FactionSubsystem->GetFactionAttitude(ControlledPawn, &Other))
	{
	case ETunaSweeperFactionAttitude::Friendly:
		return ETeamAttitude::Friendly;
	case ETunaSweeperFactionAttitude::Hostile:
		return ETeamAttitude::Hostile;
	default:
		return ETeamAttitude::Neutral;
	}
}

ATunaSweeperPlayerController::ATunaSweeperPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	GameHudWidgetClass = TSoftClassPtr<UTunaSweeperGameHudWidget>(FSoftObjectPath(TEXT("/Game/UI/WBP_GameHud.WBP_GameHud_C")));
	IntroMenuWidgetClass = TSoftClassPtr<UTunaSweeperIntroMenuWidget>(FSoftObjectPath(TEXT("/Game/UI/WBP_IntroMenu.WBP_IntroMenu_C")));
	QuestWidgetClass = TSoftClassPtr<UTunaSweeperQuestWidget>(FSoftObjectPath(TEXT("/Game/UI/WBP_Quest.WBP_Quest_C")));
	MeleeQuickSlotAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Input/IA_MeleeQuickSlot.IA_MeleeQuickSlot")));
	DropAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Input/IA_Drop.IA_Drop")));
	ToggleEnemyCombatDebugAction = TSoftObjectPtr<UInputAction>(
		FSoftObjectPath(TEXT("/Game/Input/IA_ToggleEnemyCombatDebug.IA_ToggleEnemyCombatDebug")));
	PickupItemActorClass = TSoftClassPtr<ATunaSweeperPickupItemActor>(
		FSoftObjectPath(TEXT("/Game/Interaction/BP_PickupItem.BP_PickupItem_C")));

	QuickSlotActions.Reserve(8);
	for (int32 SlotNumber = 1; SlotNumber <= 8; ++SlotNumber)
	{
		QuickSlotActions.Add(TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Input/IA_QuickSlot%d.IA_QuickSlot%d"),
			SlotNumber,
			SlotNumber))));
	}
}

void ATunaSweeperPlayerController::UpdateHiddenComponents(const FVector& ViewLocation, TSet<FPrimitiveComponentId>& HiddenComponents)
{
	Super::UpdateHiddenComponents(ViewLocation, HiddenComponents);
	const ACharacter* ControlledCharacter = GetCharacter();
	if (!ControlledCharacter || GetViewTarget() != ControlledCharacter) return;
	if (auto* Reveal = GetWorld()->GetSubsystem<UTunaSweeperOcclusionRevealSubsystem>())
	{
		Reveal->GatherOccludingDoorMeshes(ViewLocation, *ControlledCharacter->GetCapsuleComponent(), HiddenComponents);
	}
}

namespace
{
	bool ReadQAFlag(const TCHAR* Key)
	{
		bool bValue = false;
		if (GConfig) GConfig->GetBool(TEXT("TunaSweeper.QA"), Key, bValue, GGameUserSettingsIni);
		return bValue;
	}

	void ToggleQAFlag(const TCHAR* Key)
	{
		if (!GConfig) return;
		GConfig->SetBool(TEXT("TunaSweeper.QA"), Key, !ReadQAFlag(Key), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

bool ATunaSweeperPlayerController::IsQAMenuEnabled()
{
	return ReadQAFlag(TEXT("MenuEnabled"));
}

void ATunaSweeperPlayerController::SetQAMenuEnabled(bool bEnabled)
{
	if (!GConfig) return;
	GConfig->SetBool(TEXT("TunaSweeper.QA"), TEXT("MenuEnabled"), bEnabled, GGameUserSettingsIni);
	if (!bEnabled)
	{
		GConfig->SetBool(TEXT("TunaSweeper.QA"), TEXT("Coordinates"), false, GGameUserSettingsIni);
		SetEnemyCombatDebugPreference(false);
	}
	else
	{
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

bool ATunaSweeperPlayerController::IsCoordinateOverlayEnabled() { return IsQAMenuEnabled() && ReadQAFlag(TEXT("Coordinates")); }
bool ATunaSweeperPlayerController::IsCoordinateHeightExcluded() { return ReadQAFlag(TEXT("ExcludeHeight")); }
void ATunaSweeperPlayerController::ToggleCoordinateOverlay() { if (IsQAMenuEnabled()) ToggleQAFlag(TEXT("Coordinates")); }
void ATunaSweeperPlayerController::ToggleCoordinateHeight() { if (IsCoordinateOverlayEnabled()) ToggleQAFlag(TEXT("ExcludeHeight")); }

bool ATunaSweeperPlayerController::GetEnemyCombatDebugPreference()
{
	if (!IsQAMenuEnabled()) return false;
	bool bEnabled = false;
	if (GConfig)
	{
		GConfig->GetBool(
			TunaSweeperEnemyCombatDebugSettings::SectionName,
			TunaSweeperEnemyCombatDebugSettings::EnabledKey,
			bEnabled,
			GGameUserSettingsIni);
	}

	return bEnabled;
}

void ATunaSweeperPlayerController::SetEnemyCombatDebugPreference(bool bEnabled)
{
	if (!GConfig)
	{
		return;
	}

	GConfig->SetBool(
		TunaSweeperEnemyCombatDebugSettings::SectionName,
		TunaSweeperEnemyCombatDebugSettings::EnabledKey,
		bEnabled,
		GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool ATunaSweeperPlayerController::GetDeveloperAlwaysSlowPresentationPreference()
{
	bool bEnabled = false;
	if (GConfig)
	{
		GConfig->GetBool(
			TunaSweeperEnemyCombatDebugSettings::SectionName,
			TunaSweeperEnemyCombatDebugSettings::DeveloperAlwaysSlowPresentationEnabledKey,
			bEnabled,
			GGameUserSettingsIni);
	}

	return bEnabled;
}

void ATunaSweeperPlayerController::SetDeveloperAlwaysSlowPresentationPreference(bool bEnabled)
{
	if (!GConfig)
	{
		return;
	}

	GConfig->SetBool(
		TunaSweeperEnemyCombatDebugSettings::SectionName,
		TunaSweeperEnemyCombatDebugSettings::DeveloperAlwaysSlowPresentationEnabledKey,
		bEnabled,
		GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ATunaSweeperPlayerController::BeginPlay()
{
	Super::BeginPlay();
	InitializeVRTrainingInput();
	ATutorialEntryKiosk::RecordTutorialArrival(this);
	if (IsLocalController() && GetGameInstance())
	{
		if (auto* Achievements = GetGameInstance()->GetSubsystem<UTunaSweeperAchievementSubsystem>())
			Achievements->HandleGameplayWorldReady(GetWorld());
	}

	bShowMouseCursor = true;

	ApplyDefaultGameInputMode();
	if (GetWorld()->GetAuthGameMode<ATrailerGameMode>())
	{
		bShowMouseCursor = false;
		// Only the storage insert needs the full inventory HUD in a trailer world.
		if (GetWorld()->GetMapName().EndsWith(TEXT("BunkerMap")))
		{
			EnsureGameHudWidget();
			if (GameHudWidget) GameHudWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		ApplyLevelBgmState();
		return;
	}
	BindHousingStateChanged();
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UTunaSweeperQuestSubsystem* QuestSubsystem = GameInstance->GetSubsystem<UTunaSweeperQuestSubsystem>())
		{
			QuestSubsystem->OnQuestProgressChanged.RemoveAll(this);
			QuestSubsystem->OnQuestProgressChanged.AddUObject(this, &ATunaSweeperPlayerController::HandleQuestScenarioTrigger);
		}
	}

	if (IsIntroMap())
	{
		ApplyInitialTitleDisplaySettings();
		UTitleTransfer::Prepare(*this);
		if (TryStartDeveloperLogo())
		{
			// The logo owns the black startup frame and releases the title only after completion.
		}
		else if (GetWorld())
		{
			GetWorldTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateUObject(this, &ATunaSweeperPlayerController::EnsureIntroMenuWidget));
		}
		else
		{
			EnsureIntroMenuWidget();
		}
	}
	else if (IsOpeningScenarioMap())
	{
		EnsureScenarioPresentationWidget();
	}
	else
	{
		ApplyLevelBgmState();
		EnsureGameHudWidget();
		SetEnemyCombatDebugEnabled(GetEnemyCombatDebugPreference());
		const bool bCompletedPendingBunkerEntry = ShowBunkerEntryFadeIfNeeded();
		if (!IsBunkerMap() || bCompletedPendingBunkerEntry)
		{
			QueueScenarioTrigger(TunaSweeperDialoguePresentation::LevelEnteredTrigger);
		}
	}
}

void ATunaSweeperPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (!TitleDofTag.IsNone())
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TitleDofTag, ECVF_SetByTemp);
		TitleDofTag = NAME_None;
	}
	EndVRTrainingCombatInput();
	if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>()) Game->OnConsumableUsed.RemoveAll(this);
	EndHopperShot(false);
	CloseFloorClock();
	CloseEncyclopedia();
	CloseIconEditorPanel();
	if (StartupLogoWidget)
	{
		StartupLogoWidget->OnFinished.Unbind();
		StartupLogoWidget->Stop();
		StartupLogoWidget->RemoveFromParent();
		StartupLogoWidget = nullptr;
	}
	if (StartupLanguageWidget)
	{
		StartupLanguageWidget->OnLanguageSelected.Unbind();
		StartupLanguageWidget->RemoveFromParent();
		StartupLanguageWidget = nullptr;
		if (ScreenFadeWidget)
		{
			ScreenFadeWidget->RemoveFromParent();
			ScreenFadeWidget = nullptr;
		}
	}
	ActiveWardrobeActor.Reset();
	ActiveQuestRewardLockerActor.Reset();
	ActiveDebugArmoryActor.Reset();
	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
		PauseMenuWidget = nullptr;
		SetPause(false);
	}
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UTunaSweeperHousingSubsystem* HousingSubsystem = GameInstance->GetSubsystem<UTunaSweeperHousingSubsystem>())
		{
			HousingSubsystem->OnHousingStateChanged.RemoveAll(this);
		}
		if (UTunaSweeperQuestSubsystem* QuestSubsystem = GameInstance->GetSubsystem<UTunaSweeperQuestSubsystem>())
		{
			QuestSubsystem->OnQuestProgressChanged.RemoveAll(this);
		}
	}

	EndHousingCameraMode(0.0f);
	Super::EndPlay(EndPlayReason);
}

void ATunaSweeperPlayerController::BindHousingStateChanged()
{
	UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (!HousingSubsystem)
	{
		return;
	}

	HousingSubsystem->OnHousingStateChanged.RemoveAll(this);
	HousingSubsystem->OnHousingStateChanged.AddUObject(this, &ATunaSweeperPlayerController::HandleHousingStateChanged);
}

void ATunaSweeperPlayerController::HandleHousingStateChanged()
{
	if (!IsHousingModeOpen())
	{
		RestoreGameplayState(TunaSweeperHousingCamera::BlendSeconds);
	}
}

void ATunaSweeperPlayerController::ApplyInitialTitleDisplaySettings()
{
	if (!IsLocalController() || !GEngine)
	{
		return;
	}

	UGameUserSettings* GameUserSettings = GEngine->GetGameUserSettings();
	if (!GameUserSettings)
	{
		return;
	}

	GameUserSettings->ApplySettings(false);
	TitleDofTag = FName(TEXT("IntroMapDOF"), GetUniqueID());
	TunaSweeperIntroMap::ApplyDepthOfField(TitleDofTag);
}

void ATunaSweeperPlayerController::ApplyLevelBgmState()
{
	if (!IsLocalController())
	{
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UTunaSweeperBgmSubsystem* BgmSubsystem = GameInstance
		? GameInstance->GetSubsystem<UTunaSweeperBgmSubsystem>()
		: nullptr;
	if (!BgmSubsystem)
	{
		return;
	}

	if (IsBunkerMap())
	{
		BgmSubsystem->PlayBunkerBgm();
	}
	else if (IsRaidMap())
	{
		BgmSubsystem->StopBgm();
	}
}

void ATunaSweeperPlayerController::BindPauseMenuKeys(UInputComponent* Controls)
{
	Controls->BindKey(EKeys::Escape, IE_Pressed, this, &ATunaSweeperPlayerController::TogglePauseMenu).bExecuteWhenPaused = true;
	if (IsPauseMenuKey(EKeys::K, GetWorld()))
		Controls->BindKey(EKeys::K, IE_Pressed, this, &ATunaSweeperPlayerController::TogglePauseMenu).bExecuteWhenPaused = true;
}

void ATunaSweeperPlayerController::BuildInputStack(TArray<UInputComponent*>& InputStack)
{
	// Discard events already queued before a cinematic camera cut this frame.
	if (IsHopperShotActive()) return;
	const APawn* ControlledPawn = GetPawn();
	if (ControlledPawn && Cast<AWallJibSeat>(ControlledPawn->GetAttachParentActor()))
	{
		// Keep possession, the current camera and the normal mapped X action. The pawn,
		// quick slots and other gameplay bindings resume as soon as the rider detaches.
		if (WallJibSeatInput && InputEnabled()) InputStack.Add(WallJibSeatInput);
		return;
	}
	Super::BuildInputStack(InputStack);
}

void ATunaSweeperPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindKey(GetInventoryUseKey(), IE_Pressed, this, &ATunaSweeperPlayerController::HandleUseHoveredItem);
		InputComponent->BindKey(EKeys::L, IE_Pressed, this, &ATunaSweeperPlayerController::HandleToggleHoveredInventorySortLock);
		InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ATunaSweeperPlayerController::HandleMeleeQuickSlotPressed);
		InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingRotateLeft);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingRotateRight);
		BindPauseMenuKeys(InputComponent);
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingFacilityContextMenuPressed);
		InputComponent->BindKey(EKeys::W, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingMoveForwardPressed);
		InputComponent->BindKey(EKeys::W, IE_Released, this, &ATunaSweeperPlayerController::HandleHousingMoveForwardReleased);
		InputComponent->BindKey(EKeys::S, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingMoveBackwardPressed);
		InputComponent->BindKey(EKeys::S, IE_Released, this, &ATunaSweeperPlayerController::HandleHousingMoveBackwardReleased);
		InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingMoveRightPressed);
		InputComponent->BindKey(EKeys::D, IE_Released, this, &ATunaSweeperPlayerController::HandleHousingMoveRightReleased);
		InputComponent->BindKey(EKeys::A, IE_Pressed, this, &ATunaSweeperPlayerController::HandleHousingMoveLeftPressed);
		InputComponent->BindKey(EKeys::A, IE_Released, this, &ATunaSweeperPlayerController::HandleHousingMoveLeftReleased);
	}

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInputComponent)
	{
		return;
	}

	auto BindQuickSlotInputAction = [this, EnhancedInputComponent](int32 SlotIndex, auto Handler)
	{
		if (!QuickSlotActions.IsValidIndex(SlotIndex))
		{
			return;
		}

		if (UInputAction* LoadedQuickSlotAction = QuickSlotActions[SlotIndex].LoadSynchronous())
		{
			EnhancedInputComponent->BindAction(LoadedQuickSlotAction, ETriggerEvent::Started, this, Handler);
		}
	};

	BindQuickSlotInputAction(0, &ATunaSweeperPlayerController::HandleQuickSlot1);
	BindQuickSlotInputAction(1, &ATunaSweeperPlayerController::HandleQuickSlot2);
	BindQuickSlotInputAction(2, &ATunaSweeperPlayerController::HandleQuickSlot3);
	BindQuickSlotInputAction(3, &ATunaSweeperPlayerController::HandleQuickSlot4);
	BindQuickSlotInputAction(4, &ATunaSweeperPlayerController::HandleQuickSlot5);
	BindQuickSlotInputAction(5, &ATunaSweeperPlayerController::HandleQuickSlot6);
	BindQuickSlotInputAction(6, &ATunaSweeperPlayerController::HandleQuickSlot7);
	BindQuickSlotInputAction(7, &ATunaSweeperPlayerController::HandleQuickSlot8);

	if (UInputAction* LoadedMeleeQuickSlotAction = MeleeQuickSlotAction.LoadSynchronous())
	{
		EnhancedInputComponent->BindAction(LoadedMeleeQuickSlotAction, ETriggerEvent::Started, this, &ATunaSweeperPlayerController::HandleMeleeQuickSlot);
	}

	if (UInputAction* LoadedDropAction = DropAction.LoadSynchronous())
	{
		EnhancedInputComponent->BindAction(LoadedDropAction, ETriggerEvent::Started, this, &ATunaSweeperPlayerController::HandleDrop);
		WallJibSeatInput = NewObject<UEnhancedInputComponent>(this);
		WallJibSeatInput->RegisterComponent();
		WallJibSeatInput->BindAction(LoadedDropAction, ETriggerEvent::Started, this, &ATunaSweeperPlayerController::HandleDrop);
		BindPauseMenuKeys(WallJibSeatInput);
	}

	InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &ATunaSweeperPlayerController::HandleCoordinateOverlay);

	if (UInputAction* LoadedToggleDebugAction = ToggleEnemyCombatDebugAction.LoadSynchronous())
	{
		EnhancedInputComponent->BindAction(
			LoadedToggleDebugAction,
			ETriggerEvent::Started,
			this,
			&ATunaSweeperPlayerController::HandleToggleEnemyCombatDebug);
	}
	else if (InputComponent)
	{
		// The editor bootstrap creates the Enhanced Input asset. Keep F8 usable in a running editor session
		// that predates the asset creation without double-binding once the asset exists.
		InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ATunaSweeperPlayerController::ToggleEnemyCombatDebug);
	}
}

void ATunaSweeperPlayerController::PlayerTick(float DeltaTime)
{
	UpdateVRTrainingFoodPanel();
	// Close before Enhanced Input can act on a stale hovered slot.
	UpdateLootContainerReach();
	Super::PlayerTick(DeltaTime);
	if (IsHopperShotActive())
	{
		UpdateHopperShot(DeltaTime);
		return;
	}
	if (GetWorld()->GetAuthGameMode<ATrailerGameMode>()) return;
	if (EncyclopediaPanel || ClockPanel) return;
	UpdateIconEditorInteraction();
	if (IconEditorPanel) return;
	UpdateWardrobeInteraction();
	UpdateQuestRewardLockerInteraction();
	UpdateDebugArmoryInteraction();

	if (bEnemyCombatDebugEnabled)
	{
		for (TActorIterator<ATunaSweeperEnemyCharacter> EnemyIt(GetWorld()); EnemyIt; ++EnemyIt)
		{
			if (UTunaSweeperEnemySensorDebugComponent* SensorDebug = EnemyIt->GetSensorDebugComponent();
				SensorDebug && !SensorDebug->IsSensorDebugVisible())
			{
				SensorDebug->SetSensorDebugVisible(true);
			}
		}
	}

	if (bHousingCameraActive && !IsHousingModeOpen())
	{
		RestoreGameplayState(TunaSweeperHousingCamera::BlendSeconds);
	}

	ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	if (!ControlledCharacter || ControlledCharacter->IsDead())
	{
		return;
	}

	if (IsOpeningScenarioMap())
	{
		return;
	}

	if (IsInventoryUiOpen() || IsTutorialChoiceOpen())
	{
		return;
	}

	if (bDialogueSequenceActive)
	{
		return;
	}

	if (IsHousingModeOpen())
	{
		UpdateHousingCamera(DeltaTime);
		if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
			: nullptr)
		{
			HousingSubsystem->UpdateHousingMode(this);
		}
		return;
	}

	TryFlushPendingBunkerItemStateSave();
	// Cursor deprojection runs outside the engine look-input path, so honor its modal UI lock here too.
	if (IsLookInputIgnored() || ControlledCharacter->IsAimExternallyControlled()) return;

	FVector AimPoint;
	FHitResult AimHit;
	const FVector2D AimScreenOffset = ControlledCharacter->GetWeaponRecoilCrosshairScreenOffset();
	if (GetMouseAimPointOnPlane(ControlledCharacter->GetWeaponAimPlaneZ(), AimScreenOffset, AimPoint, &AimHit))
	{
		if (AimHit.bBlockingHit &&
			AimHit.GetActor() &&
			AimHit.GetComponent() &&
			AimHit.GetComponent()->GetCollisionObjectType() != ECC_WorldStatic)
		{
			ControlledCharacter->SetAimWorldHit(AimPoint, AimHit);
		}
		else
		{
			ControlledCharacter->SetAimWorldPoint(AimPoint);
		}
	}
}

void ATunaSweeperPlayerController::EnsureGameHudWidget()
{
	if (GameHudWidget || !IsLocalController())
	{
		return;
	}

	TSubclassOf<UTunaSweeperGameHudWidget> LoadedHudWidgetClass = GameHudWidgetClass.LoadSynchronous();
	if (!LoadedHudWidgetClass)
	{
		return;
	}

	GameHudWidget = CreateWidget<UTunaSweeperGameHudWidget>(this, LoadedHudWidgetClass);
	if (GameHudWidget)
	{
		GameHudWidget->AddToViewport(10);
	}
}

void ATunaSweeperPlayerController::EnsureIntroMenuWidget()
{
	if (IntroMenuWidget || StartupLogoWidget || StartupLanguageWidget || !IsLocalController())
	{
		return;
	}
	if (TryShowStartupLanguage())
	{
		return;
	}

	TSubclassOf<UTunaSweeperIntroMenuWidget> LoadedIntroMenuWidgetClass = IntroMenuWidgetClass.LoadSynchronous();
	if (!LoadedIntroMenuWidgetClass)
	{
		return;
	}

	IntroMenuWidget = CreateWidget<UTunaSweeperIntroMenuWidget>(this, LoadedIntroMenuWidgetClass);
	if (IntroMenuWidget)
	{
		IntroMenuWidget->PrepareForInitialViewport();
		IntroMenuWidget->AddToViewport(50);
		UTunaSweeperProgressTelemetrySubsystem::Observe(GetGameInstance(), ETunaSweeperStartupCheckpoint::TitleScreen);
		IntroMenuWidget->ForceLayoutPrepass();
		ScreenFadeWidget = CreateWidget<UTunaSweeperScreenFadeWidget>(
			this,
			UTunaSweeperScreenFadeWidget::StaticClass());
		if (ScreenFadeWidget)
		{
			ScreenFadeWidget->AddToViewport(1000);
			ScreenFadeWidget->StartFadeFromBlack(TunaSweeperStartupLogo::TitleEntryFadeSeconds(bDeveloperLogoSkippedByDailyLimit));
		}

		if (auto* Transfer = FindComponentByClass<UTitleTransfer>())
		{
			Transfer->Start(ScreenFadeWidget ? TunaSweeperStartupLogo::TitleEntryFadeSeconds(bDeveloperLogoSkippedByDailyLimit) : 0.f);
		}

		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UTunaSweeperBgmSubsystem* BgmSubsystem = GameInstance->GetSubsystem<UTunaSweeperBgmSubsystem>())
			{
				BgmSubsystem->PlayTitleBgm();
			}
		}

		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(IntroMenuWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
		IntroMenuWidget->SetKeyboardFocus();
	}
}

void ATunaSweeperPlayerController::EnsureScenarioPresentationWidget()
{
	if (ScenarioPresentationWidget || !IsLocalController())
	{
		return;
	}

	ScenarioPresentationWidget = CreateWidget<UTunaSweeperScenarioPresentationWidget>(
		this,
		UTunaSweeperScenarioPresentationWidget::StaticClass());
	if (ScenarioPresentationWidget)
	{
		ScenarioPresentationWidget->AddToViewport(60);

		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(ScenarioPresentationWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
	}
}

bool ATunaSweeperPlayerController::ShowBunkerEntryFadeIfNeeded()
{
	if (!IsBunkerMap() || !IsLocalController())
	{
		return false;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance || !TunaGameInstance->CompletePendingScenarioBunkerEntryIfNeeded())
	{
		return false;
	}

	ScreenFadeWidget = CreateWidget<UTunaSweeperScreenFadeWidget>(
		this,
		UTunaSweeperScreenFadeWidget::StaticClass());
	if (ScreenFadeWidget)
	{
		ScreenFadeWidget->AddToViewport(100);
		ScreenFadeWidget->StartFadeFromBlack(1.1f);
	}

	return true;
}

void ATunaSweeperPlayerController::QueueScenarioTrigger(FName TriggerName)
{
	if (!IsLocalController() || bDialogueSequenceActive || TriggerName.IsNone() ||
		!PendingScenarioPresentation.ScenarioId.IsNone())
	{
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UTunaSweeperScenarioSubsystem* ScenarioSubsystem = GameInstance
		? GameInstance->GetSubsystem<UTunaSweeperScenarioSubsystem>()
		: nullptr;
	if (!ScenarioSubsystem || !ScenarioSubsystem->TryResolveScenario(
		TriggerName,
		GetCurrentScenarioLevelName(),
		false,
		PendingScenarioPresentation))
	{
		return;
	}

	if (PendingScenarioPresentation.StartDelaySeconds > 0.0f && GetWorld())
	{
		GetWorldTimerManager().SetTimer(
			ScenarioTriggerTimerHandle,
			this,
			&ATunaSweeperPlayerController::StartPendingScenarioPresentation,
			PendingScenarioPresentation.StartDelaySeconds,
			false);
		return;
	}
	StartPendingScenarioPresentation();
}

void ATunaSweeperPlayerController::StartPendingScenarioPresentation()
{
	FTunaSweeperScenarioPresentation Presentation = MoveTemp(PendingScenarioPresentation);
	PendingScenarioPresentation = FTunaSweeperScenarioPresentation();
	StartDialogueSequence(Presentation.DialogueLines, Presentation.CompletionFlag);
}

bool ATunaSweeperPlayerController::StartScenarioForTrigger(FName TriggerName, bool bForceReplay)
{
	if (!IsLocalController() || bDialogueSequenceActive || TriggerName.IsNone())
	{
		return false;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UTunaSweeperScenarioSubsystem* ScenarioSubsystem = GameInstance
		? GameInstance->GetSubsystem<UTunaSweeperScenarioSubsystem>()
		: nullptr;
	FTunaSweeperScenarioPresentation Presentation;
	if (!ScenarioSubsystem || !ScenarioSubsystem->TryResolveScenario(
		TriggerName,
		GetCurrentScenarioLevelName(),
		bForceReplay,
		Presentation))
	{
		return false;
	}

	if (bForceReplay)
	{
		const UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
		if (TunaGameInstance && TunaGameInstance->IsScenarioProgressFlagSet(Presentation.CompletionFlag))
		{
			Presentation.CompletionFlag = NAME_None;
		}
	}
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(ScenarioTriggerTimerHandle);
	}
	PendingScenarioPresentation = FTunaSweeperScenarioPresentation();
	return StartDialogueSequence(Presentation.DialogueLines, Presentation.CompletionFlag);
}

void ATunaSweeperPlayerController::HandleQuestScenarioTrigger()
{
	QueueScenarioTrigger(TunaSweeperDialoguePresentation::QuestStateChangedTrigger);
}

FName ATunaSweeperPlayerController::GetCurrentScenarioLevelName() const
{
	const UWorld* World = GetWorld();
	return World ? FName(*World->GetMapName()) : NAME_None;
}

bool ATunaSweeperPlayerController::StartDialogueSequence(
	const TArray<FTunaSweeperDialogueLine>& DialogueLines,
	FName CompletionFlag)
{
	if (!IsLocalController() || bDialogueSequenceActive || DialogueLines.IsEmpty())
	{
		return false;
	}

	if (!DialogueWidget)
	{
		DialogueWidget = CreateWidget<UTunaSweeperDialogueWidget>(
			this,
			UTunaSweeperDialogueWidget::StaticClass());
	}

	if (!DialogueWidget)
	{
		return false;
	}

	CancelPawnGameplayActions();
	bDialogueSequenceActive = true;
	bDialogueCameraHasFocus = false;
	ActiveDialogueCompletionFlag = CompletionFlag;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	bShowMouseCursor = true;

	DialogueWidget->SetLineActivatedDelegate(FTunaSweeperDialogueLineActivatedDelegate::CreateUObject(
		this,
		&ATunaSweeperPlayerController::HandleDialogueLineActivated));
	DialogueWidget->SetFinishedDelegate(FTunaSweeperDialogueFinishedDelegate::CreateUObject(
		this,
		&ATunaSweeperPlayerController::HandleDialogueFinished));

	if (!DialogueWidget->IsInViewport())
	{
		DialogueWidget->AddToViewport(90);
	}

	const UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	const float CharactersPerSecond = TunaGameInstance
		? TunaGameInstance->GetDialogueCharactersPerSecond()
		: 5.0f;
	TArray<FTunaSweeperDialogueLine> PresentedLines = DialogueLines;
	const auto* Scenarios = TunaGameInstance ? TunaGameInstance->GetSubsystem<UTunaSweeperScenarioSubsystem>() : nullptr;
	if (!CompletionFlag.IsNone() && IsBunkerMap() && Scenarios && CompletionFlag == Scenarios->GetBaseMoleIntroductionFlag())
	{
		for (TActorIterator<ATutorialEntryKiosk> It(GetWorld()); It; ++It)
		{
			auto& ExitLine = PresentedLines.AddDefaulted_GetRef();
			ExitLine.SpeakerName = TunaGameInstance->ResolveLocalizedText(TEXT("ui.tutorial.speaker_mole"), FText::GetEmpty());
			ExitLine.DialogueText = TunaGameInstance->ResolveLocalizedText(TEXT("ui.tutorial.mole_exit"), FText::GetEmpty());
			ExitLine.bUseCameraFocus = true;
			ExitLine.CameraFocusLocation = It->GetExitFocusLocation();
			break;
		}
	}
	DialogueWidget->StartDialogue(PresentedLines, CharactersPerSecond);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(DialogueWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	DialogueWidget->SetKeyboardFocus();
	return true;
}

bool ATunaSweeperPlayerController::StartDialogueWithCallback(const TArray<FTunaSweeperDialogueLine>& Lines, FSimpleDelegate OnFinished)
{
	if (!StartDialogueSequence(Lines, NAME_None)) return false;
	DialogueReturned = MoveTemp(OnFinished);
	return true;
}

bool ATunaSweeperPlayerController::PlayQuestPresentation(
	int32 QuestId,
	ETunaSweeperQuestPresentationTrigger Trigger)
{
	if (!IsLocalController() || (QuestId <= 0) || bDialogueSequenceActive)
	{
		return false;
	}

	UGameInstance* GameInstance = GetGameInstance();
	const UTunaSweeperQuestSubsystem* QuestSubsystem = GameInstance
		? GameInstance->GetSubsystem<UTunaSweeperQuestSubsystem>()
		: nullptr;
	if (!QuestSubsystem)
	{
		return false;
	}

	TArray<FTunaSweeperQuestPresentationLineView> LineViews;
	if (!QuestSubsystem->GetQuestPresentationLines(QuestId, Trigger, LineViews))
	{
		return false;
	}

	TArray<FTunaSweeperDialogueLine> DialogueLines;
	DialogueLines.Reserve(LineViews.Num());
	for (const FTunaSweeperQuestPresentationLineView& LineView : LineViews)
	{
		FTunaSweeperDialogueLine DialogueLine;
		DialogueLine.SpeakerName = LineView.SpeakerName;
		DialogueLine.DialogueText = LineView.DialogueText;
		DialogueLine.bUseCameraFocus = LineView.bUseCameraFocus;
		DialogueLine.CameraFocusLocation = LineView.CameraFocusLocation;
		DialogueLine.CameraBlendSeconds = LineView.CameraBlendSeconds;
		DialogueLines.Add(DialogueLine);
	}

	if (GameHudWidget)
	{
		GameHudWidget->SetHudMode(ETunaSweeperHudMode::None);
	}

	return StartDialogueSequence(DialogueLines, NAME_None);
}

void ATunaSweeperPlayerController::HandleDialogueLineActivated(const FTunaSweeperDialogueLine& DialogueLine)
{
	if (DialogueLine.bUseCameraFocus)
	{
		MoveDialogueCameraToFocusLocation(DialogueLine.CameraFocusLocation, DialogueLine.CameraBlendSeconds);
	}
}

void ATunaSweeperPlayerController::HandleDialogueFinished()
{
	if (DialogueWidget)
	{
		DialogueWidget->RemoveFromParent();
		DialogueWidget = nullptr;
	}

	if (!ActiveDialogueCompletionFlag.IsNone())
	{
		if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
		{
			TunaGameInstance->MarkScenarioProgressFlag(ActiveDialogueCompletionFlag, true);
		}
	}

	const float ReturnBlendSeconds = bDialogueCameraHasFocus
		? TunaSweeperDialoguePresentation::CameraReturnBlendSeconds
		: 0.0f;
	ReturnDialogueCameraToPlayer(ReturnBlendSeconds);

	if (ReturnBlendSeconds > 0.0f && GetWorld())
	{
		GetWorldTimerManager().SetTimer(
			DialogueCameraReturnTimerHandle,
			this,
			&ATunaSweeperPlayerController::FinishDialogueCameraReturn,
			ReturnBlendSeconds,
			false);
	}
	else
	{
		FinishDialogueCameraReturn();
	}
}

void ATunaSweeperPlayerController::MoveDialogueCameraToFocusLocation(FVector FocusLocation, float BlendSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !IsLocalController())
	{
		return;
	}

	if (!DialogueCameraActor)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		DialogueCameraActor = World->SpawnActor<ACameraActor>(
			ACameraActor::StaticClass(),
			FTransform::Identity,
			SpawnParameters);
	}

	if (!DialogueCameraActor)
	{
		return;
	}

	DialogueCameraActor->SetActorLocationAndRotation(
		TunaSweeperDialoguePresentation::CalculateCameraLocationForFocus(FocusLocation),
		TunaSweeperDialoguePresentation::DialogueCameraRotation);
	if (UCameraComponent* CameraComponent = DialogueCameraActor->GetCameraComponent())
	{
		CameraComponent->SetFieldOfView(70.0f);
		CameraComponent->SetAspectRatio(2.0f);
		CameraComponent->SetConstraintAspectRatio(true);
	}

	SetViewTargetWithBlend(DialogueCameraActor, FMath::Max(0.0f, BlendSeconds), VTBlend_Cubic);
	bDialogueCameraHasFocus = true;
}

void ATunaSweeperPlayerController::ReturnDialogueCameraToPlayer(float BlendSeconds)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		SetViewTargetWithBlend(ControlledPawn, FMath::Max(0.0f, BlendSeconds), VTBlend_Cubic);
	}
}

void ATunaSweeperPlayerController::FinishDialogueCameraReturn()
{
	if (DialogueCameraActor)
	{
		DialogueCameraActor->Destroy();
		DialogueCameraActor = nullptr;
	}

	ActiveDialogueCompletionFlag = NAME_None;
	bDialogueCameraHasFocus = false;
	bDialogueSequenceActive = false;
	ApplyDefaultGameInputMode();
	FSimpleDelegate Finished = MoveTemp(DialogueReturned);
	DialogueReturned.Unbind();
	Finished.ExecuteIfBound();
}

void ATunaSweeperPlayerController::CancelPawnGameplayActions() const
{
	if (ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		ControlledCharacter->CancelActiveGameplayActions();
	}
}

bool ATunaSweeperPlayerController::IsIntroMap() const
{
	const UWorld* World = GetWorld();
	return World && World->GetMapName().EndsWith(TEXT("IntroMap"));
}

bool ATunaSweeperPlayerController::IsOpeningScenarioMap() const
{
	const UWorld* World = GetWorld();
	return World && World->GetMapName().EndsWith(TEXT("OpeningScenarioMap"));
}

bool ATunaSweeperPlayerController::IsBunkerMap() const
{
	const UWorld* World = GetWorld();
	return World && World->GetMapName().EndsWith(TEXT("BunkerMap"));
}

bool ATunaSweeperPlayerController::IsRaidMap() const
{
	const UWorld* World = GetWorld();
	return World && TunaSweeperBuildFlavor::IsRaidGameplayLevelName(FName(*World->GetMapName()));
}

bool ATunaSweeperPlayerController::FindDropLocationNearPlayer(FVector& OutDropLocation) const
{
	const APawn* ControlledPawn = GetPawn();
	UWorld* World = GetWorld();
	if (!ControlledPawn || !World)
	{
		return false;
	}

	const FVector PlayerLocation = ControlledPawn->GetActorLocation();
	const FVector Forward = TunaSweeperDropPlacement::GetPlanarForwardVector(ControlledPawn);
	FCollisionQueryParams GroundQueryParams(SCENE_QUERY_STAT(TunaSweeperDropPlacementGroundTrace), false);
	GroundQueryParams.AddIgnoredActor(ControlledPawn);

	for (const float Distance : TunaSweeperDropPlacement::CandidateDistances)
	{
		for (const float AngleDegrees : TunaSweeperDropPlacement::CandidateAngles)
		{
			const FVector CandidateDirection = Forward.RotateAngleAxis(AngleDegrees, FVector::UpVector);
			const FVector CandidateLocation = PlayerLocation + CandidateDirection * Distance;
			const FVector TraceStart = CandidateLocation + FVector(0.0f, 0.0f, TunaSweeperDropPlacement::GroundTraceUp);
			const FVector TraceEnd = CandidateLocation - FVector(0.0f, 0.0f, TunaSweeperDropPlacement::GroundTraceDown);

			FHitResult GroundHit;
			if (!World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_Visibility, GroundQueryParams) ||
				!TunaSweeperDropPlacement::IsGroundHitUsable(GroundHit))
			{
				continue;
			}

			const FVector FloorLocation = GroundHit.ImpactPoint;
			if (TunaSweeperDropPlacement::HasBlockingOverlap(World, FloorLocation) ||
				TunaSweeperDropPlacement::HasExistingPickupTooClose(World, FloorLocation))
			{
				continue;
			}

			OutDropLocation = FloorLocation + FVector(0.0f, 0.0f, TunaSweeperDropPlacement::DropRootHeight);
			return true;
		}
	}

	return false;
}

ATunaSweeperPickupItemActor* ATunaSweeperPlayerController::SpawnDroppedPickupItem(int32 ItemId, int32 Quantity)
{
	UWorld* World = GetWorld();
	if (!World || ItemId == INDEX_NONE || Quantity <= 0)
	{
		return nullptr;
	}

	FVector DropLocation;
	if (!FindDropLocationNearPlayer(DropLocation))
	{
		return nullptr;
	}

	TSubclassOf<ATunaSweeperPickupItemActor> LoadedPickupClass = ATunaSweeperPickupItemActor::StaticClass();
	if (UClass* SoftPickupClass = PickupItemActorClass.LoadSynchronous())
	{
		if (SoftPickupClass->IsChildOf(ATunaSweeperPickupItemActor::StaticClass()))
		{
			LoadedPickupClass = SoftPickupClass;
		}
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.Instigator = GetPawn();

	ATunaSweeperPickupItemActor* SpawnedPickupItem = World->SpawnActor<ATunaSweeperPickupItemActor>(
		LoadedPickupClass,
		DropLocation,
		FRotator::ZeroRotator,
		SpawnParameters);
	if (SpawnedPickupItem)
	{
		SpawnedPickupItem->SetItemStack(ItemId, Quantity);
	}

	return SpawnedPickupItem;
}

bool ATunaSweeperPlayerController::TryHandleHoveredItemInteract()
{
	if (IsIntroMap() || IsOpeningScenarioMap())
	{
		return false;
	}

	if (bDialogueSequenceActive)
	{
		return true;
	}

	if (const ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsDead())
		{
			return true;
		}
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return false;
	}

	if (!TunaGameInstance->HasHoveredItemSlot())
	{
		if (!GameHudWidget || !GameHudWidget->IsWorkbenchPanelOpen())
		{
			return false;
		}

		const ETunaSweeperWorkbenchMode WorkbenchMode = GameHudWidget->GetWorkbenchPanelMode();
		if (TunaGameInstance->HasSelectedInventoryItem())
		{
			const FTunaSweeperItemSlotReference SelectedSlot = TunaGameInstance->GetSelectedItemSlotReference();
			if (WorkbenchMode == ETunaSweeperWorkbenchMode::Dismantle &&
				GameHudWidget->TryAssignWorkbenchDismantleCandidateToTarget(SelectedSlot))
			{
				return true;
			}
			if (WorkbenchMode == ETunaSweeperWorkbenchMode::BlueprintRegister &&
				GameHudWidget->TryAssignWorkbenchBlueprintItemToTarget(SelectedSlot))
			{
				return true;
			}
		}

		if (WorkbenchMode == ETunaSweeperWorkbenchMode::Dismantle)
		{
			return GameHudWidget->TryAssignFocusedWorkbenchDismantleCandidateToTarget();
		}
		if (WorkbenchMode == ETunaSweeperWorkbenchMode::BlueprintRegister)
		{
			return GameHudWidget->TryAssignFocusedWorkbenchBlueprintItemToTarget();
		}
		return false;
	}

	const FTunaSweeperItemSlotReference HoveredSlot = TunaGameInstance->GetHoveredItemSlotReference();
	if (GameHudWidget && GameHudWidget->IsShopPanelOpen())
	{
		if (HoveredSlot.Source == ETunaSweeperItemSlotSource::Shop)
		{
			TunaGameInstance->TryBuyActiveShopSlot(HoveredSlot.SlotIndex);
			return true;
		}

		GameHudWidget->TrySellSelectedShopItem();
		return true;
	}

	if (GameHudWidget && GameHudWidget->IsWorkbenchPanelOpen())
	{
		const ETunaSweeperWorkbenchMode WorkbenchMode = GameHudWidget->GetWorkbenchPanelMode();
		if (WorkbenchMode == ETunaSweeperWorkbenchMode::Craft &&
			HoveredSlot.Source == ETunaSweeperItemSlotSource::WorkbenchRecipe)
		{
			TunaGameInstance->TryCraftActiveWorkbenchRecipe(HoveredSlot.SlotIndex);
		}
		else if (WorkbenchMode == ETunaSweeperWorkbenchMode::Dismantle)
		{
			GameHudWidget->TryAssignWorkbenchDismantleCandidateToTarget(HoveredSlot) ||
				GameHudWidget->TryAssignFocusedWorkbenchDismantleCandidateToTarget();
		}
		else if (WorkbenchMode == ETunaSweeperWorkbenchMode::BlueprintRegister)
		{
			GameHudWidget->TryAssignWorkbenchBlueprintItemToTarget(HoveredSlot) ||
				GameHudWidget->TryAssignFocusedWorkbenchBlueprintItemToTarget();
		}
		return true;
	}

	FTunaSweeperItemInstance HoveredItemInstance;
	if (!TunaGameInstance->TryGetSlotItemInstance(HoveredSlot, HoveredItemInstance))
	{
		TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		return true;
	}

	FTunaSweeperItemSlotReference TargetSlot;
	if (GameHudWidget &&
		GameHudWidget->IsStoragePanelOpen() &&
		TunaSweeperHoveredItemInteraction::IsCarriedInventorySource(HoveredSlot.Source))
	{
		if (TunaSweeperHoveredItemInteraction::TryFindFirstStorageTarget(TunaGameInstance, HoveredSlot, TargetSlot))
		{
			TunaGameInstance->MoveItemBetweenSlots(HoveredSlot, TargetSlot);
			TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		}
		else
		{
			TunaSweeperHoveredItemInteraction::ShowInsufficientSpaceMessage();
		}
		return true;
	}

	if (HoveredSlot.Source == ETunaSweeperItemSlotSource::Inventory)
	{
		if (TunaSweeperHoveredItemInteraction::TryFindEquipmentTarget(TunaGameInstance, HoveredSlot, true, TargetSlot) ||
			TunaSweeperHoveredItemInteraction::TryFindEquipmentTarget(TunaGameInstance, HoveredSlot, false, TargetSlot))
		{
			TunaGameInstance->MoveItemBetweenSlots(HoveredSlot, TargetSlot);
			TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		}
		return true;
	}

	if (HoveredSlot.Source == ETunaSweeperItemSlotSource::LootContainer)
	{
		if (TunaSweeperHoveredItemInteraction::TryFindEquipmentTarget(TunaGameInstance, HoveredSlot, true, TargetSlot) ||
			TunaSweeperHoveredItemInteraction::TryFindFirstInventoryTarget(TunaGameInstance, HoveredSlot, TargetSlot))
		{
			TunaGameInstance->MoveItemBetweenSlots(HoveredSlot, TargetSlot);
			TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		}
		else
		{
			TunaSweeperHoveredItemInteraction::ShowInsufficientSpaceMessage();
		}
		return true;
	}

	if (HoveredSlot.Source == ETunaSweeperItemSlotSource::Storage)
	{
		if (TunaSweeperHoveredItemInteraction::TryFindEquipmentTarget(TunaGameInstance, HoveredSlot, true, TargetSlot) ||
			TunaSweeperHoveredItemInteraction::TryFindFirstInventoryTarget(TunaGameInstance, HoveredSlot, TargetSlot))
		{
			TunaGameInstance->MoveItemBetweenSlots(HoveredSlot, TargetSlot);
			TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		}
		else
		{
			TunaSweeperHoveredItemInteraction::ShowInsufficientSpaceMessage();
		}
		return true;
	}

	return true;
}

void ATunaSweeperPlayerController::HandleToggleEnemyCombatDebug(const FInputActionValue& Value)
{
	ToggleEnemyCombatDebug();
}

void ATunaSweeperPlayerController::ToggleEnemyCombatDebug()
{
	if (!IsLocalController() || !IsQAMenuEnabled())
	{
		return;
	}

	SetEnemyCombatDebugEnabled(!bEnemyCombatDebugEnabled);
}

void ATunaSweeperPlayerController::SetEnemyCombatDebugEnabled(bool bEnabled)
{
	bEnemyCombatDebugEnabled = bEnabled && IsQAMenuEnabled();
	SetEnemyCombatDebugPreference(bEnemyCombatDebugEnabled);
	ApplyEnemyCombatDebugVisibility();
}

void ATunaSweeperPlayerController::ApplyEnemyCombatDebugVisibility()
{
	if (GameHudWidget)
	{
		GameHudWidget->SetEnemyCombatDebugVisible(bEnemyCombatDebugEnabled);
	}

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ATunaSweeperEnemyCharacter> EnemyIt(World); EnemyIt; ++EnemyIt)
		{
			if (UTunaSweeperEnemySensorDebugComponent* SensorDebug = EnemyIt->GetSensorDebugComponent())
			{
				SensorDebug->SetSensorDebugVisible(bEnemyCombatDebugEnabled);
			}
		}
	}
}

void ATunaSweeperPlayerController::HandleQuickSlot(int32 SlotNumber)
{
	if (IsOpeningScenarioMap())
	{
		return;
	}

	if (bDialogueSequenceActive)
	{
		return;
	}

	if (IsInventoryUiOpen())
	{
		return;
	}

	if (ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsDead())
		{
			return;
		}

		if (SlotNumber == 1 || SlotNumber == 2)
		{
			ControlledCharacter->SelectWeaponSlot(SlotNumber);
			return;
		}
	}

	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance)
	{
		return;
	}

	if (UTunaSweeperKeyboardInputSubsystem* KeyboardInputSubsystem = GameInstance->GetSubsystem<UTunaSweeperKeyboardInputSubsystem>())
	{
		KeyboardInputSubsystem->ReceiveQuickSlotKeyInput(SlotNumber, GetPawn());
	}
}

void ATunaSweeperPlayerController::HandleMeleeQuickSlotPressed()
{
	if (IsOpeningScenarioMap() || bDialogueSequenceActive || IsInventoryUiOpen())
	{
		return;
	}

	ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	if (!ControlledCharacter || ControlledCharacter->IsDead())
	{
		return;
	}

	ControlledCharacter->SelectMeleeWeapon();
}

void ATunaSweeperPlayerController::HandleUseHoveredItem()
{
	if (!CanUseVRTrainingHoveredFood()) return;
	if (IsIntroMap() || IsOpeningScenarioMap())
	{
		return;
	}

	if (bDialogueSequenceActive)
	{
		return;
	}

	if (const ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsDead())
		{
			return;
		}
	}

	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
	{
		const FTunaSweeperItemSlotReference HoveredSlot = TunaGameInstance->GetHoveredItemSlotReference();
		if (ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
		{
			if (ControlledCharacter->StartItemUseFromSlot(HoveredSlot))
			{
				TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
				if (GameHudWidget && GameHudWidget->IsInventoryUiOpen())
				{
					GameHudWidget->SetHudMode(ETunaSweeperHudMode::None);
					RestoreGameplayState(0.0f);
				}
			}
		}
	}
}

void ATunaSweeperPlayerController::HandleToggleHoveredInventorySortLock()
{
	if (IsIntroMap() || IsOpeningScenarioMap())
	{
		return;
	}

	if (bDialogueSequenceActive)
	{
		return;
	}

	if (const ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsDead())
		{
			return;
		}
	}

	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
	{
		TunaGameInstance->ToggleHoveredInventorySlotSortLock();
	}
}

void ATunaSweeperPlayerController::HandleDrop(const FInputActionValue&)
{
	// X belongs to the rider while mounted; never fall through to cancel/drop, even if the exit is blocked.
	if (auto* RiderCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()); RiderCharacter && RiderCharacter->IsMountedInVehicle())
	{
		if (!RiderCharacter->IsDead() && !IsPauseMenuOpen() && !IsInventoryUiOpen() && !IsDialogueSequenceActive() && !IsHousingModeOpen())
		{
			RiderCharacter->TryDismountVehicle();
		}
		return;
	}
	if (IsIntroMap() || IsOpeningScenarioMap())
	{
		return;
	}

	if (bDialogueSequenceActive)
	{
		return;
	}

	if (const ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsDead())
		{
			return;
		}
	}

	if (ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		if (ControlledCharacter->IsCancelableActionActive())
		{
			ControlledCharacter->CancelActiveCancelableAction();
			return;
		}
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance || !TunaGameInstance->HasHoveredItemSlot())
	{
		return;
	}

	const FTunaSweeperItemSlotReference HoveredSlot = TunaGameInstance->GetHoveredItemSlotReference();
	FTunaSweeperItemInstance ItemInstance;
	if (!TunaGameInstance->TryGetSlotItemInstance(HoveredSlot, ItemInstance))
	{
		TunaGameInstance->ClearHoveredItemSlot(HoveredSlot);
		return;
	}

	ATunaSweeperPickupItemActor* SpawnedPickupItem = SpawnDroppedPickupItem(ItemInstance.ItemId, ItemInstance.Quantity);
	if (!SpawnedPickupItem)
	{
		return;
	}

	FTunaSweeperItemInstance RemovedItemInstance;
	if (!TunaGameInstance->RemoveItemFromSlot(HoveredSlot, RemovedItemInstance))
	{
		SpawnedPickupItem->Destroy();
		return;
	}

	SpawnedPickupItem->SetItemStack(RemovedItemInstance.ItemId, RemovedItemInstance.Quantity);
}

void ATunaSweeperPlayerController::HandleMeleeQuickSlot(const FInputActionValue&)
{
	HandleMeleeQuickSlotPressed();
}

void ATunaSweeperPlayerController::HandleQuickSlot1(const FInputActionValue&)
{
	HandleQuickSlot(1);
}

void ATunaSweeperPlayerController::HandleQuickSlot2(const FInputActionValue&)
{
	HandleQuickSlot(2);
}

void ATunaSweeperPlayerController::HandleQuickSlot3(const FInputActionValue&)
{
	HandleQuickSlot(3);
}

void ATunaSweeperPlayerController::HandleQuickSlot4(const FInputActionValue&)
{
	HandleQuickSlot(4);
}

void ATunaSweeperPlayerController::HandleQuickSlot5(const FInputActionValue&)
{
	HandleQuickSlot(5);
}

void ATunaSweeperPlayerController::HandleQuickSlot6(const FInputActionValue&)
{
	HandleQuickSlot(6);
}

void ATunaSweeperPlayerController::HandleQuickSlot7(const FInputActionValue&)
{
	HandleQuickSlot(7);
}

void ATunaSweeperPlayerController::HandleQuickSlot8(const FInputActionValue&)
{
	HandleQuickSlot(8);
}

void ATunaSweeperPlayerController::HandleHousingRotateLeft()
{
	if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr)
	{
		HousingSubsystem->RotateActivePlacement(-1);
	}
}

void ATunaSweeperPlayerController::HandleHousingRotateRight()
{
	if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr)
	{
		HousingSubsystem->RotateActivePlacement(1);
	}
}

void ATunaSweeperPlayerController::HandleHousingCancel()
{
	if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr)
	{
		if (HousingSubsystem->HasActivePlacement())
		{
			HousingSubsystem->CancelPlacement();
		}
		else
		{
			HousingSubsystem->CloseHousingMode();
			RestoreGameplayState(TunaSweeperHousingCamera::BlendSeconds);
		}
	}
}

void ATunaSweeperPlayerController::HandleHousingFacilityContextMenuPressed()
{
	if (!IsHousingModeOpen())
	{
		return;
	}

	EnsureGameHudWidget();
	if (!GameHudWidget)
	{
		return;
	}

	if (IsHousingPlacementActive())
	{
		GameHudWidget->HideHousingFacilityContextMenu();
		return;
	}

	UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (!HousingSubsystem)
	{
		GameHudWidget->HideHousingFacilityContextMenu();
		return;
	}

	FTunaSweeperHousingPlacedFacilitySaveData PlacedFacility;
	if (!HousingSubsystem->TryGetPlacedFacilityAtMouse(this, PlacedFacility) || !PlacedFacility.InstanceId.IsValid())
	{
		GameHudWidget->HideHousingFacilityContextMenu();
		UE_LOG(LogTunaSweeperHousingInput, Verbose, TEXT("Housing context menu ignored: no placed facility under cursor."));
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetMousePosition(MouseX, MouseY);
	GameHudWidget->ShowHousingFacilityContextMenu(PlacedFacility.InstanceId, FVector2D(MouseX, MouseY));
}

void ATunaSweeperPlayerController::RestoreGameplayState(float HousingCameraBlendSeconds)
{
	EndHousingCameraMode(HousingCameraBlendSeconds);
	ApplyDefaultGameInputMode();
	bShowMouseCursor = true;
	TryFlushPendingBunkerItemStateSave();
}

void ATunaSweeperPlayerController::BeginHousingCameraMode()
{
	UWorld* World = GetWorld();
	if (!World || !IsLocalController())
	{
		return;
	}

	if (!HousingCameraActor)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HousingCameraActor = World->SpawnActor<ACameraActor>(
			ACameraActor::StaticClass(),
			FTransform::Identity,
			SpawnParameters);
	}

	if (!HousingCameraActor)
	{
		return;
	}

	HousingCameraFocusLocation = ResolveHousingCameraFocusLocation();
	ClampHousingCameraFocusLocation(HousingCameraFocusLocation);
	const FRotator CameraRotation = ResolveHousingCameraRotation();
	HousingCameraActor->SetActorLocationAndRotation(
		CalculateHousingCameraLocation(HousingCameraFocusLocation, CameraRotation),
		CameraRotation);
	if (UCameraComponent* CameraComponent = HousingCameraActor->GetCameraComponent())
	{
		CameraComponent->SetFieldOfView(TunaSweeperHousingCamera::FOV);
	}

	SetHousingCharacterVisualHidden(true);
	SetViewTargetWithBlend(HousingCameraActor, TunaSweeperHousingCamera::BlendSeconds, VTBlend_Cubic);
	bHousingCameraActive = true;
}

void ATunaSweeperPlayerController::EndHousingCameraMode(float BlendSeconds)
{
	SetHousingCharacterVisualHidden(false);
	bHousingMoveForwardHeld = false;
	bHousingMoveBackwardHeld = false;
	bHousingMoveRightHeld = false;
	bHousingMoveLeftHeld = false;

	if (!bHousingCameraActive)
	{
		return;
	}

	if (APawn* ControlledPawn = GetPawn())
	{
		SetViewTargetWithBlend(ControlledPawn, FMath::Max(0.0f, BlendSeconds), VTBlend_Cubic);
	}

	bHousingCameraActive = false;
}

void ATunaSweeperPlayerController::UpdateHousingCamera(float DeltaTime)
{
	if (!bHousingCameraActive)
	{
		BeginHousingCameraMode();
	}

	if (!HousingCameraActor)
	{
		return;
	}

	const FVector2D MoveInput = GetHousingCameraMoveInput();
	if (!MoveInput.IsNearlyZero())
	{
		const FRotator AreaYawRotation(0.0f, ResolveHousingCameraRotation().Yaw, 0.0f);
		const FVector Forward = FRotationMatrix(AreaYawRotation).GetScaledAxis(EAxis::X).GetSafeNormal2D();
		const FVector Right = FRotationMatrix(AreaYawRotation).GetScaledAxis(EAxis::Y).GetSafeNormal2D();
		FVector MoveDirection = Forward * MoveInput.Y + Right * MoveInput.X;
		if (!MoveDirection.Normalize())
		{
			MoveDirection = FVector::ZeroVector;
		}
		HousingCameraFocusLocation += MoveDirection * TunaSweeperHousingCamera::MoveSpeed * FMath::Max(0.0f, DeltaTime);
		ClampHousingCameraFocusLocation(HousingCameraFocusLocation);
	}

	const FRotator CameraRotation = ResolveHousingCameraRotation();
	HousingCameraActor->SetActorLocationAndRotation(
		CalculateHousingCameraLocation(HousingCameraFocusLocation, CameraRotation),
		CameraRotation);
}

void ATunaSweeperPlayerController::SetHousingCharacterVisualHidden(bool bShouldHide) const
{
	if (ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn()))
	{
		ControlledCharacter->SetHousingModeVisualHidden(bShouldHide);
	}
}

FVector ATunaSweeperPlayerController::ResolveHousingCameraFocusLocation() const
{
	const UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (const ATunaSweeperHousingAreaActor* HousingArea = HousingSubsystem
		? HousingSubsystem->GetActiveHousingArea()
		: nullptr)
	{
		return HousingArea->GetWorldLocationForFootprintCenter(
			FIntPoint::ZeroValue,
			FIntPoint(
				FMath::Max(1, HousingArea->GetGridSizeX()),
				FMath::Max(1, HousingArea->GetGridSizeY())));
	}

	if (const APawn* ControlledPawn = GetPawn())
	{
		return ControlledPawn->GetActorLocation();
	}

	return FVector::ZeroVector;
}

FRotator ATunaSweeperPlayerController::ResolveHousingCameraRotation() const
{
	const UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (const ATunaSweeperHousingAreaActor* HousingArea = HousingSubsystem
		? HousingSubsystem->GetActiveHousingArea()
		: nullptr)
	{
		return FRotator(TunaSweeperHousingCamera::PitchDegrees, HousingArea->GetAreaYawRotation().Yaw, 0.0f);
	}

	const APawn* ControlledPawn = GetPawn();
	return FRotator(
		TunaSweeperHousingCamera::PitchDegrees,
		ControlledPawn ? ControlledPawn->GetActorRotation().Yaw : 0.0f,
		0.0f);
}

FVector ATunaSweeperPlayerController::CalculateHousingCameraLocation(
	const FVector& FocusLocation,
	const FRotator& CameraRotation) const
{
	return FocusLocation - CameraRotation.Vector() * TunaSweeperHousingCamera::Distance;
}

void ATunaSweeperPlayerController::ClampHousingCameraFocusLocation(FVector& InOutFocusLocation) const
{
	const UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	const ATunaSweeperHousingAreaActor* HousingArea = HousingSubsystem
		? HousingSubsystem->GetActiveHousingArea()
		: nullptr;
	if (!HousingArea)
	{
		return;
	}

	const float CellSize = FMath::Max(1.0f, HousingArea->GetCellSize());
	const float HalfWidth = static_cast<float>(FMath::Max(1, HousingArea->GetGridSizeX())) * CellSize * 0.5f;
	const float HalfHeight = static_cast<float>(FMath::Max(1, HousingArea->GetGridSizeY())) * CellSize * 0.5f;
	FVector LocalLocation = HousingArea->GetActorTransform().InverseTransformPosition(InOutFocusLocation);
	LocalLocation.X = FMath::Clamp(LocalLocation.X, -HalfWidth, HalfWidth);
	LocalLocation.Y = FMath::Clamp(LocalLocation.Y, -HalfHeight, HalfHeight);
	LocalLocation.Z = 0.0f;
	InOutFocusLocation = HousingArea->GetActorTransform().TransformPosition(LocalLocation);
}

FVector2D ATunaSweeperPlayerController::GetHousingCameraMoveInput() const
{
	if (!IsHousingModeOpen())
	{
		return FVector2D::ZeroVector;
	}

	const float RightValue = (bHousingMoveRightHeld ? 1.0f : 0.0f) - (bHousingMoveLeftHeld ? 1.0f : 0.0f);
	const float ForwardValue = (bHousingMoveForwardHeld ? 1.0f : 0.0f) - (bHousingMoveBackwardHeld ? 1.0f : 0.0f);
	return FVector2D(RightValue, ForwardValue).GetClampedToMaxSize(1.0f);
}

void ATunaSweeperPlayerController::HandleHousingMoveForwardPressed()
{
	bHousingMoveForwardHeld = IsHousingModeOpen();
}

void ATunaSweeperPlayerController::HandleHousingMoveForwardReleased()
{
	bHousingMoveForwardHeld = false;
}

void ATunaSweeperPlayerController::HandleHousingMoveBackwardPressed()
{
	bHousingMoveBackwardHeld = IsHousingModeOpen();
}

void ATunaSweeperPlayerController::HandleHousingMoveBackwardReleased()
{
	bHousingMoveBackwardHeld = false;
}

void ATunaSweeperPlayerController::HandleHousingMoveRightPressed()
{
	bHousingMoveRightHeld = IsHousingModeOpen();
}

void ATunaSweeperPlayerController::HandleHousingMoveRightReleased()
{
	bHousingMoveRightHeld = false;
}

void ATunaSweeperPlayerController::HandleHousingMoveLeftPressed()
{
	bHousingMoveLeftHeld = IsHousingModeOpen();
}

void ATunaSweeperPlayerController::HandleHousingMoveLeftReleased()
{
	bHousingMoveLeftHeld = false;
}

void ATunaSweeperPlayerController::ToggleInventoryOnlyPanel()
{
	if (IsHousingModeOpen())
	{
		if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
			: nullptr)
		{
			HousingSubsystem->CloseHousingMode();
		}
		RestoreGameplayState(TunaSweeperHousingCamera::BlendSeconds);
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		const bool bWasGameplayMode = GameHudWidget->GetHudMode() == ETunaSweeperHudMode::None;
		GameHudWidget->ToggleInventoryOnlyPanel();
		if (GameHudWidget->GetHudMode() == ETunaSweeperHudMode::Inventory)
		{
			CancelPawnGameplayActions();
		}
		else if (!bWasGameplayMode)
		{
			RestoreGameplayState(0.0f);
		}
	}
}

void ATunaSweeperPlayerController::ToggleMapPanel()
{
	if (IsIntroMap() || IsOpeningScenarioMap() || bDialogueSequenceActive || IsHousingModeOpen())
	{
		return;
	}

	EnsureGameHudWidget();
	if (!GameHudWidget)
	{
		return;
	}

	const bool bMapAlreadyOpen = GameHudWidget->GetHudMode() == ETunaSweeperHudMode::Map;
	GameHudWidget->SetHudMode(bMapAlreadyOpen ? ETunaSweeperHudMode::None : ETunaSweeperHudMode::Map);
	if (!bMapAlreadyOpen)
	{
		CancelPawnGameplayActions();
	}
	else
	{
		RestoreGameplayState(0.0f);
	}
}

void ATunaSweeperPlayerController::UpdateLootContainerReach()
{
	if (!GameHudWidget || !GameHudWidget->IsWorldLootPanelOpen()) return;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	const auto* Box = Game ? Cast<ATunaSweeperLootContainerActor>(Game->GetActiveLootContainerOwner()) : nullptr;
	const auto* Interaction = Box ? Box->GetInteractableComponent() : nullptr;
	if (!IsValid(Interaction) || !Interaction->CanReachFrom(GetPawn()))
	{
		GameHudWidget->SetHudMode(ETunaSweeperHudMode::None);
	}
}

void ATunaSweeperPlayerController::OpenLootContainerPanel(const FTunaSweeperLootContainerInstance& ContainerInstance)
{
	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowLootContainerPanel(ContainerInstance);
		TrackVRTrainingLootPanel(ContainerInstance);
		CancelPawnGameplayActions();
	}
}

void ATunaSweeperPlayerController::OpenStoragePanel()
{
	if (!IsBunkerMap())
	{
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowStoragePanel();
		CancelPawnGameplayActions();
	}
}

void ATunaSweeperPlayerController::OpenShopPanel(int32 ShopId)
{
	if (!IsBunkerMap())
	{
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowShopPanel(ShopId);
		CancelPawnGameplayActions();
	}
}

void ATunaSweeperPlayerController::OpenWorkbenchPanel(int32 WorkbenchId)
{
	OpenWorkbenchCraftPanel(WorkbenchId);
}

void ATunaSweeperPlayerController::OpenWorkbenchCraftPanel(int32 WorkbenchId)
{
	if (!IsBunkerMap())
	{
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowWorkbenchPanel(WorkbenchId, ETunaSweeperWorkbenchMode::Craft);
		CancelPawnGameplayActions();
	}
}

void ATunaSweeperPlayerController::OpenWorkbenchDismantlePanel(int32 WorkbenchId)
{
	if (!IsBunkerMap())
	{
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowWorkbenchPanel(WorkbenchId, ETunaSweeperWorkbenchMode::Dismantle);
		CancelPawnGameplayActions();
	}
}

void ATunaSweeperPlayerController::OpenWorkbenchBlueprintRegisterPanel(int32 WorkbenchId)
{
	if (!IsBunkerMap())
	{
		return;
	}

	EnsureGameHudWidget();

	if (GameHudWidget)
	{
		GameHudWidget->ShowWorkbenchPanel(WorkbenchId, ETunaSweeperWorkbenchMode::BlueprintRegister);
		CancelPawnGameplayActions();
	}
}

bool ATunaSweeperPlayerController::OpenDifficultyAdjustmentPanel()
{
	if (!IsLocalController() || !IsBunkerMap() || bDialogueSequenceActive || IsHousingModeOpen() ||
		IsPauseMenuOpen() || EncyclopediaPanel || IconEditorPanel || WaveDefensePanel)
	{
		return false;
	}

	EnsureGameHudWidget();
	if (GameHudWidget)
	{
		GameHudWidget->SetHudMode(ETunaSweeperHudMode::None);
	}

	if (DifficultyAdjustmentWidget && DifficultyAdjustmentWidget->IsInViewport())
	{
		ApplyDefaultGameInputModeInternal(false);
		return true;
	}

	TSubclassOf<UTunaSweeperIntroMenuWidget> LoadedIntroMenuWidgetClass = IntroMenuWidgetClass.LoadSynchronous();
	if (!LoadedIntroMenuWidgetClass)
	{
		return false;
	}

	DifficultyAdjustmentWidget = CreateWidget<UTunaSweeperIntroMenuWidget>(this, LoadedIntroMenuWidgetClass);
	if (!DifficultyAdjustmentWidget)
	{
		return false;
	}

	DifficultyAdjustmentWidget->OnDifficultyAdjustmentClosed.RemoveAll(this);
	DifficultyAdjustmentWidget->OnDifficultyAdjustmentClosed.AddUObject(
		this,
		&ATunaSweeperPlayerController::HandleDifficultyAdjustmentWidgetClosed);
	DifficultyAdjustmentWidget->PrepareForDifficultyAdjustment();
	DifficultyAdjustmentWidget->AddToViewport(80);
	DifficultyAdjustmentWidget->ForceLayoutPrepass();

	CancelPawnGameplayActions();
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	ApplyDefaultGameInputModeInternal(false);
	return true;
}

void ATunaSweeperPlayerController::HandleDifficultyAdjustmentWidgetClosed()
{
	if (DifficultyAdjustmentWidget)
	{
		DifficultyAdjustmentWidget->OnDifficultyAdjustmentClosed.RemoveAll(this);
		DifficultyAdjustmentWidget = nullptr;
	}

	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	ApplyDefaultGameInputModeInternal(false);
}

void ATunaSweeperPlayerController::SetEndingInputLock(bool bLocked)
{
	bDialogueSequenceActive = bLocked;
	if (bLocked) CancelPawnGameplayActions();
	if (GameHudWidget) GameHudWidget->SetVisibility(bLocked ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (bLocked && QuestWidget) QuestWidget->RemoveFromParent();
	SetCinematicMode(bLocked, false, true, true, true);
}

bool ATunaSweeperPlayerController::OpenResearchPanel()
{
	if (!IsLocalController() || !IsBunkerMap())
	{
		return false;
	}

	EnsureGameHudWidget();
	if (!GameHudWidget)
	{
		return false;
	}

	GameHudWidget->SetHudMode(ETunaSweeperHudMode::Research);
	CancelPawnGameplayActions();
	ApplyDefaultGameInputMode();
	bShowMouseCursor = true;
	return GameHudWidget->GetHudMode() == ETunaSweeperHudMode::Research;
}

void ATunaSweeperPlayerController::DropWorkbenchOverflowItems(const TArray<FTunaSweeperItemStack>& OverflowItems)
{
	for (const FTunaSweeperItemStack& OverflowItem : OverflowItems)
	{
		SpawnDroppedPickupItem(OverflowItem.ItemId, OverflowItem.Quantity);
	}
}

void ATunaSweeperPlayerController::OpenQuestPanel(int32 QuestId, FName InteractionProviderId)
{
	if (!IsLocalController())
	{
		return;
	}

	EnsureGameHudWidget();
	if (!GameHudWidget)
	{
		return;
	}

	GameHudWidget->ShowQuestPanel(QuestId, InteractionProviderId);
	CancelPawnGameplayActions();
	ApplyDefaultGameInputMode();
	bShowMouseCursor = true;
}

void ATunaSweeperPlayerController::OpenMemoPanel(int32 MemoId)
{
	if (!IsLocalController())
	{
		return;
	}

	EnsureGameHudWidget();
	if (!GameHudWidget)
	{
		return;
	}

	GameHudWidget->ShowMemoPanel(MemoId);
	CancelPawnGameplayActions();
	ApplyDefaultGameInputMode();
}

bool ATunaSweeperPlayerController::OpenHousingMode()
{
	if (!IsLocalController() || IsIntroMap() || IsOpeningScenarioMap() || bDialogueSequenceActive)
	{
		return false;
	}

	UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (!HousingSubsystem)
	{
		return false;
	}

	EnsureGameHudWidget();
	if (GameHudWidget)
	{
		GameHudWidget->SetHudMode(ETunaSweeperHudMode::None);
	}

	if (!HousingSubsystem->OpenHousingMode(this))
	{
		return false;
	}

	CancelPawnGameplayActions();
	BeginHousingCameraMode();
	ApplyDefaultGameInputMode();
	bShowMouseCursor = true;
	return true;
}

bool ATunaSweeperPlayerController::StartHousingFacilityPlacement(FName FacilityId, FGuid ExistingInstanceId)
{
	if (FacilityId.IsNone())
	{
		UE_LOG(LogTunaSweeperHousingInput, Warning, TEXT("StartHousingFacilityPlacement failed: facility id is none."));
		return false;
	}

	UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	if (!HousingSubsystem)
	{
		UE_LOG(LogTunaSweeperHousingInput, Warning, TEXT("StartHousingFacilityPlacement failed for %s: housing subsystem is missing."), *FacilityId.ToString());
		return false;
	}

	if (!HousingSubsystem->IsHousingModeOpen())
	{
		if (!OpenHousingMode())
		{
			UE_LOG(LogTunaSweeperHousingInput, Warning, TEXT("StartHousingFacilityPlacement failed for %s: could not open housing mode."), *FacilityId.ToString());
			return false;
		}
	}
	else if (!bHousingCameraActive)
	{
		BeginHousingCameraMode();
	}

	const bool bStartedPlacement = HousingSubsystem->StartPlacement(FacilityId, ExistingInstanceId);
	if (bStartedPlacement)
	{
		UpdateHousingCamera(0.0f);
		ApplyDefaultGameInputMode();
		bShowMouseCursor = true;
	}
	else
	{
		UE_LOG(
			LogTunaSweeperHousingInput,
			Warning,
			TEXT("StartHousingFacilityPlacement failed for %s: subsystem rejected placement start. ExistingInstanceId=%s"),
			*FacilityId.ToString(),
			*ExistingInstanceId.ToString());
	}

	return bStartedPlacement;
}

void ATunaSweeperPlayerController::ApplyDefaultGameInputMode()
{
	ApplyDefaultGameInputModeInternal(true);
}

void ATunaSweeperPlayerController::BeginTutorialChoice(UUserWidget& Choice)
{
	TutorialChoice = &Choice;
	CancelPawnGameplayActions();
	FlushPressedKeys();
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	// The viewport HUD paints over the player-screen layer. Keep it readable and let pointer events reach the choice.
	if (GameHudWidget && GameHudWidget->IsVisible())
	{
		TutorialChoiceHudVisibility = GameHudWidget->GetVisibility();
		GameHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	RestoreInputModeAfterTransientModal();
}

void ATunaSweeperPlayerController::EndTutorialChoice(UUserWidget& Choice)
{
	if (TutorialChoice.Get() != &Choice) return;
	TutorialChoice.Reset();
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	if (TutorialChoiceHudVisibility.IsSet() && GameHudWidget && GameHudWidget->GetVisibility() == ESlateVisibility::HitTestInvisible)
	{
		GameHudWidget->SetVisibility(TutorialChoiceHudVisibility.GetValue());
	}
	TutorialChoiceHudVisibility.Reset();
	if (IsDialogueSequenceActive()) return;
	if (ULocalPlayer* Local = GetLocalPlayer(); Local && FSlateApplication::IsInitialized())
	{
		if (auto User = Local->GetSlateUser()) FSlateApplication::Get().SetUserFocusToGameViewport(User->GetUserIndex());
	}
	RestoreInputModeAfterTransientModal();
}

void ATunaSweeperPlayerController::ApplyDefaultGameInputModeInternal(bool bReleaseGameplayInputLocks)
{
	if (UUserWidget* Choice = TutorialChoice.Get())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Choice->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
		return;
	}
	if (DifficultyAdjustmentWidget && DifficultyAdjustmentWidget->IsInViewport())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(DifficultyAdjustmentWidget->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
		return;
	}
	if (EncyclopediaPanel || ClockPanel)
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(ClockPanel ? ClockPanel->TakeWidget() : EncyclopediaPanel->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
		return;
	}
	if (IconEditorPanel)
	{
		FInputModeUIOnly IconInputMode;
		IconInputMode.SetWidgetToFocus(IconEditorPanel->TakeWidget());
		IconInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(IconInputMode);
		bShowMouseCursor = true;
		return;
	}
	if (PauseMenuWidget)
	{
		FInputModeUIOnly PauseInputMode;
		PauseInputMode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
		PauseInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(PauseInputMode);
		bShowMouseCursor = true;
		return;
	}
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
	if (bReleaseGameplayInputLocks)
	{
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);
	}
}

bool ATunaSweeperPlayerController::IsInventoryUiOpen() const
{
	return GameHudWidget && GameHudWidget->IsInventoryUiOpen();
}

bool ATunaSweeperPlayerController::IsHousingPlacementActive() const
{
	const UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	return HousingSubsystem && HousingSubsystem->HasActivePlacement();
}

bool ATunaSweeperPlayerController::IsHousingModeOpen() const
{
	const UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr;
	return HousingSubsystem && HousingSubsystem->IsHousingModeOpen();
}

void ATunaSweeperPlayerController::TryFlushPendingBunkerItemStateSave()
{
	if (!CanFlushPendingBunkerItemStateSave())
	{
		return;
	}

	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
	{
		TunaGameInstance->FlushPendingBunkerItemStateSave();
	}
}

bool ATunaSweeperPlayerController::CanFlushPendingBunkerItemStateSave() const
{
	if (!IsLocalController() ||
		!IsBunkerMap() ||
		IsIntroMap() ||
		IsOpeningScenarioMap() ||
		bDialogueSequenceActive ||
		IsInventoryUiOpen() ||
		IsHousingModeOpen())
	{
		return false;
	}

	const ATunaSweeperTopDownCharacter* ControlledCharacter = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	return ControlledCharacter && !ControlledCharacter->IsDead();
}

bool ATunaSweeperPlayerController::TryCommitHousingPlacement()
{
	if (UTunaSweeperHousingSubsystem* HousingSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UTunaSweeperHousingSubsystem>()
		: nullptr)
	{
		return HousingSubsystem->TryCommitPlacement(this);
	}

	return false;
}

bool ATunaSweeperPlayerController::TryGetCursorWorldPointOnPlane(float PlaneZ, FVector& OutWorldPoint) const
{
	return GetMouseAimPointOnPlane(PlaneZ, FVector2D::ZeroVector, OutWorldPoint);
}

bool ATunaSweeperPlayerController::GetMouseAimPointOnPlane(
	float PlaneZ,
	const FVector2D& ScreenOffset,
	FVector& OutAimPoint,
	FHitResult* OutAimHit) const
{
	if (OutAimHit)
	{
		*OutAimHit = FHitResult();
	}

	FVector WorldLocation;
	FVector WorldDirection;
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!GetMousePosition(MouseX, MouseY) ||
		!DeprojectScreenPositionToWorld(
			MouseX + ScreenOffset.X,
			MouseY + ScreenOffset.Y,
			WorldLocation,
			WorldDirection))
	{
		return false;
	}

	bool bHasPlaneAimPoint = false;
	if (!FMath::IsNearlyZero(WorldDirection.Z))
	{
		const float DistanceToPlane = (PlaneZ - WorldLocation.Z) / WorldDirection.Z;
		if (DistanceToPlane >= 0.0f)
		{
			OutAimPoint = WorldLocation + WorldDirection * DistanceToPlane;
			bHasPlaneAimPoint = true;
		}
	}

	UWorld* World = GetWorld();
	if (World)
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TunaSweeperMouseAim), true);
		if (const APawn* ControlledPawn = GetPawn())
		{
			QueryParams.AddIgnoredActor(ControlledPawn);
		}

		FHitResult Hit;
		const FVector TraceEnd = WorldLocation + WorldDirection * 100000.0f;
		if (World->LineTraceSingleByChannel(Hit, WorldLocation, TraceEnd, ECC_Visibility, QueryParams) && Hit.bBlockingHit)
		{
			if (!bHasPlaneAimPoint)
			{
				OutAimPoint = Hit.ImpactPoint;
			}
			if (OutAimHit)
			{
				*OutAimHit = Hit;
			}
			return true;
		}
	}

	return bHasPlaneAimPoint;
}
