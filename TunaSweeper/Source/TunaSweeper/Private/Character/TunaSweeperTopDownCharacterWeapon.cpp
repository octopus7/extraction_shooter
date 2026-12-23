#include "TunaSweeperTopDownCharacterShared.h"
#include "Subsystem/TunaSweeperAchievementSubsystem.h"
#include "Combat/TunaSweeperWeaponBurnResolver.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Settings/TunaSweeperRaidLevels.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
	bool PreservesLoadedAmmoOnFire(FName Level)
	{
		static const FName Basement(TEXT("L_Basement"));
		const FName Map = TunaSweeperRaidLevels::ShortName(Level);
		return Map == Basement || Map == TunaSweeperBuildFlavor::GetBunkerLevelName();
	}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaAmmoExemptionTest, "TunaSweeper.Combat.AmmoExemption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaAmmoExemptionTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Base preserves rounds"), PreservesLoadedAmmoOnFire(TEXT("BunkerMap")));
	TestTrue(TEXT("Basement preserves rounds"), PreservesLoadedAmmoOnFire(TEXT("/Game/Environment/Basement/Maps/L_Basement")));
	TestTrue(TEXT("PIE basement preserves rounds"), PreservesLoadedAmmoOnFire(TEXT("UEDPIE_0_L_Basement")));
	TestFalse(TEXT("Facility basement is unrelated"), PreservesLoadedAmmoOnFire(TEXT("L_Facility_Basement")));
	TestFalse(TEXT("Raid spends rounds"), PreservesLoadedAmmoOnFire(TEXT("RaidForest_Wildwood")));
	return true;
}
#endif

void ATunaSweeperTopDownCharacter::EnsureEquippedWeaponActor()
{
	if (EquippedWeapon || !GetWorld())
	{
		return;
	}

	TSubclassOf<ATunaSweeperWeapon> LoadedWeaponClass = ResolveEquippedWeaponClass();
	if (!LoadedWeaponClass)
	{
		LoadedWeaponClass = ATunaSweeperWeapon::StaticClass();
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	EquippedWeapon = GetWorld()->SpawnActor<ATunaSweeperWeapon>(LoadedWeaponClass, GetActorTransform(), SpawnParameters);
	if (EquippedWeapon && WeaponAttachPoint)
	{
		EquippedWeapon->AttachToComponent(WeaponAttachPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		if (bMeleeWeaponSelected)
		{
			EquippedWeapon->ConfigureMeleeVisual();
		}
		else
		{
			if (EquippedWeapon->GetClass() == ATunaSweeperWeapon::StaticClass())
			{
				EquippedWeapon->ConfigureGunVisual();
			}
		}
		ApplyEquippedWeaponVisual();
		EquippedWeapon->SetActorHiddenInGame(ShouldHideEquippedWeapon());
		ApplyEquippedWeaponAttachmentVisuals();
	}
}

TSubclassOf<ATunaSweeperWeapon> ATunaSweeperTopDownCharacter::ResolveEquippedWeaponClass() const
{
	if (bMeleeWeaponSelected)
	{
		return ATunaSweeperWeapon::StaticClass();
	}

	const TSoftClassPtr<ATunaSweeperWeapon> FallbackWeaponClass(
		TunaSweeperEquippedWeaponVisual::AssaultRifleClassPath);
	TSoftClassPtr<ATunaSweeperWeapon> WeaponClassToLoad = FallbackWeaponClass;

	FTunaSweeperItemInstance WeaponInstance;
	FTunaSweeperItemDefinition WeaponDefinition;
	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
		TunaGameInstance &&
		SelectedWeaponSlotNumber > 0 &&
		TunaGameInstance->TryGetEquipmentWeaponSlotItem(SelectedWeaponSlotNumber, WeaponInstance, WeaponDefinition) &&
		WeaponDefinition.CategoryTag == TunaSweeperEquippedWeaponVisual::GunCategoryTag)
	{
		if (UTunaSweeperItemDataSubsystem* ItemDataSubsystem = TunaGameInstance->GetSubsystem<UTunaSweeperItemDataSubsystem>())
		{
			FSoftObjectPath MappedWeaponClassPath;
			if (ItemDataSubsystem->TryGetWeaponActorClassPath(WeaponDefinition.Id, MappedWeaponClassPath))
			{
				WeaponClassToLoad = TSoftClassPtr<ATunaSweeperWeapon>(MappedWeaponClassPath);
			}
		}
	}

	if (TSubclassOf<ATunaSweeperWeapon> LoadedWeaponClass = WeaponClassToLoad.LoadSynchronous())
	{
		return LoadedWeaponClass;
	}

	return FallbackWeaponClass.LoadSynchronous();
}

void ATunaSweeperTopDownCharacter::SetLiftWeaponHidden(bool bHiddenForRide)
{
	bLiftWeaponHidden = bHiddenForRide;
	if (IsValid(EquippedWeapon))
	{
		EquippedWeapon->SetActorHiddenInGame(ShouldHideEquippedWeapon());
		ApplyEquippedWeaponAttachmentVisuals();
	}
}

void ATunaSweeperTopDownCharacter::SetTunnelArrivalLaserHidden(bool bHiddenForArrival)
{
	bHideTunnelArrivalLaser = bHiddenForArrival;
	UpdateEquippedWeaponLaserSightBeam();
}

void ATunaSweeperTopDownCharacter::ApplyEquippedWeaponAttachmentVisuals()
{
	UpdateEquippedWeaponLaserSightBeam();
}

void ATunaSweeperTopDownCharacter::UpdateEquippedWeaponLaserSightBeam()
{
	if (!EquippedWeapon)
	{
		return;
	}

	const bool bShouldEnableLaserSight = !bHideTrailerLaser && !bHideTunnelArrivalLaser &&
		!ShouldHideEquippedWeapon() && IsSelectedWeaponLaserSightEquipped();
	if (EquippedWeapon->IsLaserSightEnabled() != bShouldEnableLaserSight)
	{
		EquippedWeapon->SetLaserSightEnabled(bShouldEnableLaserSight);
	}

	if (bShouldEnableLaserSight)
	{
		// A scripted movement waypoint can pass between the character and the muzzle.
		const bool bUseWorldPoint = bHasAimWorldPoint && (!bExternalAimControl ||
			FVector::DotProduct(AimWorldPoint - EquippedWeapon->GetMuzzleWorldLocation(), AimDirection) > 30.f);
		EquippedWeapon->UpdateLaserSightBeam(AimDirection, AimWorldPoint, bUseWorldPoint, AimIntentActor.Get());
	}
}

bool ATunaSweeperTopDownCharacter::IsSelectedWeaponLaserSightEquipped() const
{
	if (bMeleeWeaponSelected || SelectedWeaponSlotNumber <= 0)
	{
		return false;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return false;
	}

	FTunaSweeperItemInstance WeaponInstance;
	FTunaSweeperItemDefinition WeaponDefinition;
	if (!TunaGameInstance->TryGetEquipmentWeaponSlotItem(SelectedWeaponSlotNumber, WeaponInstance, WeaponDefinition))
	{
		return false;
	}

	const FGuid* AttachmentUid = WeaponInstance.AttachmentSlots.Find(
		TunaSweeperEquippedWeaponVisual::TacticalAttachmentSlotTag);
	if (!AttachmentUid || !AttachmentUid->IsValid())
	{
		return false;
	}

	FTunaSweeperItemInstance AttachmentInstance;
	FTunaSweeperItemDefinition AttachmentDefinition;
	UTunaSweeperItemDataSubsystem* ItemDataSubsystem = TunaGameInstance->GetSubsystem<UTunaSweeperItemDataSubsystem>();
	return ItemDataSubsystem &&
		TunaGameInstance->TryGetItemInstance(*AttachmentUid, AttachmentInstance) &&
		ItemDataSubsystem->TryGetItemDefinition(AttachmentInstance.ItemId, AttachmentDefinition) &&
		AttachmentDefinition.bProvidesLaserSight &&
		AttachmentDefinition.AttachmentSlotTag == TunaSweeperEquippedWeaponVisual::TacticalAttachmentSlotTag &&
		WeaponDefinition.AttachmentSlotTags.Contains(AttachmentDefinition.AttachmentSlotTag) &&
		(AttachmentDefinition.CompatibleWeaponTypeTags.IsEmpty() ||
			AttachmentDefinition.CompatibleWeaponTypeTags.Contains(WeaponDefinition.WeaponTypeTag));
}

void ATunaSweeperTopDownCharacter::ClearEquippedWeaponActor()
{
	CancelMeleeSwing();

	if (EquippedWeapon)
	{
		// An unfired intermediate slot must not erase the previous shot's remaining delay.
		PreviousWeaponCooldownEndTime = FMath::Max(PreviousWeaponCooldownEndTime, EquippedWeapon->GetFireCooldownEndTime());
		EquippedWeapon->Destroy();
		EquippedWeapon = nullptr;
	}

	bWeaponAttachedForRoll = false;
	SavedWeaponAttachParent.Reset();
	SavedWeaponAttachSocketName = NAME_None;
	SavedWeaponRelativeTransform = FTransform::Identity;
}

void ATunaSweeperTopDownCharacter::FireWeapon(bool bTriggerPressed)
{
	if (IsGameplayActionInputLocked())
	{
		CancelActiveGameplayActions();
		return;
	}

	auto* TrainingPC = Cast<ATunaSweeperPlayerController>(GetController());
	EVRTutorialInputKind PracticeShot = EVRTutorialInputKind::None;
	if (TrainingPC)
	{
		const auto& Prompt = TrainingPC->GetVRTrainingInputPrompt();
		if (Prompt.IsCombatPractice())
		{
			if (!Prompt.AllowsCombatShot(bTriggerPressed, bIsAiming)) return;
			PracticeShot = Prompt.Kind;
		}
	}

	if (bIsDead || !CanUseSelectedWeaponSlot())
	{
		if (bMeleeWeaponSelected)
		{
			StartMeleeAttack();
		}
		return;
	}

	if (bIsReloading)
	{
		CancelReload();
	}
	if (bIsUsingItem)
	{
		CancelItemUse();
	}

	EnsureEquippedWeaponActor();
	if (!EquippedWeapon)
	{
		return;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return;
	}

	FName ProjectileHitEffectId = NAME_None;
	FName ImpactProfileId = NAME_None;
	FName WeaponTypeTag = NAME_None;
	float ProjectileDamageMultiplier = 1.0f;
	int32 ProjectileDamageBonus = 0;
	FTunaSweeperItemDefinition AmmoDefinition;
	FTunaSweeperItemInstance WeaponInstance;
	FTunaSweeperItemDefinition WeaponDefinition;
	if (TunaGameInstance->TryGetEquipmentWeaponSlotItem(SelectedWeaponSlotNumber, WeaponInstance, WeaponDefinition))
	{
		WeaponTypeTag = WeaponDefinition.WeaponTypeTag;
		const int32 LoadedAmmoItemId = WeaponInstance.LoadedAmmoItemId;
		if (LoadedAmmoItemId != INDEX_NONE)
		{
			if (UTunaSweeperItemDataSubsystem* ItemDataSubsystem = TunaGameInstance->GetSubsystem<UTunaSweeperItemDataSubsystem>())
			{
				if (ItemDataSubsystem->TryGetItemDefinition(LoadedAmmoItemId, AmmoDefinition))
				{
					ImpactProfileId = AmmoDefinition.ImpactProfileId;
					ProjectileHitEffectId = AmmoDefinition.ProjectileHitEffectId;
					ProjectileDamageMultiplier =
						TunaSweeperDataValues::ToRatioFloat(AmmoDefinition.ProjectileDamageMultiplier);
					ProjectileDamageBonus = AmmoDefinition.ProjectileDamageBonus;
				}
			}
		}
	}

	const UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() < PreviousWeaponCooldownEndTime)
	{
		return;
	}
	const bool bPreserveLoadedAmmo = PreservesLoadedAmmoOnFire(FName(*World->GetMapName()));
	if (TunaGameInstance->GetWeaponLoadedAmmoCount(SelectedWeaponSlotNumber) <= 0)
	{
		EquippedWeapon->TryPlayEmptyFirePresentation();
		return;
	}

	const UTunaSweeperResearchSubsystem* Research = TunaGameInstance->GetSubsystem<UTunaSweeperResearchSubsystem>();
	const FTunaSweeperResearchBurnBonuses BurnBonuses = Research
		? Research->GetAppliedBurnBonuses(WeaponTypeTag, AmmoDefinition.AmmoTypeTag)
		: FTunaSweeperResearchBurnBonuses();
	const FTunaSweeperBurnSpec BurnSpec = TunaSweeperBurn::ResolveWeaponBurnSpec(WeaponDefinition, AmmoDefinition, BurnBonuses);

	const float SpreadHalfAngleDegrees = ResolveWeaponSpreadHalfAngleDegrees(WeaponTypeTag);
	const bool bFired = EquippedWeapon->FireWithAimIntent(
		AimDirection,
		this,
		ImpactProfileId,
		ProjectileHitEffectId,
		WeaponTypeTag,
		ProjectileDamageMultiplier,
		ProjectileDamageBonus,
		SpreadHalfAngleDegrees,
		AimWorldPoint,
		bHasAimWorldPoint,
		bHasAimIntent ? AimIntentActor.Get() : nullptr,
		bHasAimIntent ? AimIntentComponent.Get() : nullptr,
		AimIntentWorldPoint,
		bHasAimIntent,
		-1.0f,
		false,
		BurnSpec,
		AmmoDefinition.PenetrationTier);
	if (!bFired)
	{
		return;
	}
	if (IsLocallyControlled())
	{
		if (auto* Achievements = TunaGameInstance->GetSubsystem<UTunaSweeperAchievementSubsystem>())
			Achievements->ReportWeaponFired(WeaponInstance.ItemId);
	}

	if (!bPreserveLoadedAmmo && !TunaGameInstance->TryConsumeLoadedAmmoForWeaponSlot(SelectedWeaponSlotNumber))
	{
		return;
	}

	if (!bPreserveLoadedAmmo && PracticeShot != EVRTutorialInputKind::None) TrainingPC->CompleteVRTrainingShot(PracticeShot);
	AddWeaponSpreadRecoilShot(WeaponTypeTag);
}

bool ATunaSweeperTopDownCharacter::CanUseSelectedWeaponSlot()
{
	if (SelectedWeaponSlotNumber <= 0)
	{
		return false;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	return TunaGameInstance && TunaGameInstance->IsEquipmentWeaponSlotOccupied(SelectedWeaponSlotNumber);
}

bool ATunaSweeperTopDownCharacter::CanUseSelectedMeleeWeapon()
{
	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	return TunaGameInstance && TunaGameInstance->IsEquipmentMeleeSlotOccupied();
}

bool ATunaSweeperTopDownCharacter::SelectWeaponSlot(int32 SlotNumber)
{
	if (bIsDead || SlotNumber < 1 || SlotNumber > 2)
	{
		return false;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance || !TunaGameInstance->IsEquipmentWeaponSlotOccupied(SlotNumber))
	{
		return false;
	}

	if (SelectedWeaponSlotNumber != SlotNumber || bMeleeWeaponSelected)
	{
		CancelReload();
		CancelItemUse();
		CloseAmmoSelection();
		CancelMeleeSwing();
		ClearEquippedWeaponActor();
		ResetWeaponSpreadRecoil();
	}

	SelectedWeaponSlotNumber = SlotNumber;
	bMeleeWeaponSelected = false;
	TunaGameInstance->SetRuntimeSelectedWeaponSlotNumber(SlotNumber);
	EnsureEquippedWeaponActor();
	return true;
}

bool ATunaSweeperTopDownCharacter::SelectMeleeWeapon()
{
	if (bIsDead || !CanUseSelectedMeleeWeapon())
	{
		return false;
	}

	if (!bMeleeWeaponSelected || SelectedWeaponSlotNumber != 0)
	{
		CancelReload();
		CancelItemUse();
		CloseAmmoSelection();
		CancelMeleeSwing();
		ClearEquippedWeaponActor();
		ResetWeaponSpreadRecoil();
	}

	SelectedWeaponSlotNumber = 0;
	bMeleeWeaponSelected = true;
	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
	{
		TunaGameInstance->SetRuntimeSelectedMeleeWeapon();
	}
	EnsureEquippedWeaponActor();
	return true;
}

bool ATunaSweeperTopDownCharacter::RestoreRuntimeSelectedWeaponSelection()
{
	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return false;
	}

	bool bRestoreMeleeWeapon = false;
	int32 RestoreWeaponSlotNumber = 1;
	if (!TunaGameInstance->TryGetRuntimeSelectedWeaponSelection(bRestoreMeleeWeapon, RestoreWeaponSlotNumber))
	{
		return false;
	}

	return bRestoreMeleeWeapon
		? SelectMeleeWeapon()
		: SelectWeaponSlot(RestoreWeaponSlotNumber);
}

void ATunaSweeperTopDownCharacter::RefreshSelectedWeaponAfterInventoryChanged()
{
	if (UTunaSweeperGameInstance* Game = GetGameInstance<UTunaSweeperGameInstance>())
	{
		const int32 FirstGunSlot = Game->GetFirstOccupiedWeaponSlotNumber();
		const bool bPreviouslyHadGun = bHadEquippedGun;
		bHadEquippedGun = FirstGunSlot != INDEX_NONE;
		if (!bPreviouslyHadGun && bHadEquippedGun && SelectWeaponSlot(FirstGunSlot))
		{
			return;
		}
	}

	if (SelectedWeaponSlotNumber > 0 && CanUseSelectedWeaponSlot())
	{
		ApplyEquippedWeaponAttachmentVisuals();
		return;
	}
	if (bMeleeWeaponSelected && CanUseSelectedMeleeWeapon())
	{
		ApplyEquippedWeaponAttachmentVisuals();
		return;
	}

	CancelReload();
	CancelItemUse();
	CloseAmmoSelection();
	CancelMeleeSwing();
	SelectedWeaponSlotNumber = 0;
	bMeleeWeaponSelected = false;
	ClearEquippedWeaponActor();
	ResetWeaponSpreadRecoil();
}

void ATunaSweeperTopDownCharacter::HandleInventoryStateChanged()
{
	RefreshSelectedWeaponAfterInventoryChanged();
	RefreshCarryWeightConditionDebuffs();
}

void ATunaSweeperTopDownCharacter::UpdateWeaponSpreadRecoil(float DeltaSeconds)
{
	FName SelectedWeaponTypeTag = NAME_None;
	if (!TryGetSelectedWeaponTypeTag(SelectedWeaponTypeTag))
	{
		ResetWeaponSpreadRecoil();
		return;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	FTunaSweeperWeaponSpreadRecoilDefinition RecoilDefinition;
	if (!TunaGameInstance || !TunaGameInstance->TryGetWeaponSpreadRecoilDefinition(SelectedWeaponTypeTag, RecoilDefinition))
	{
		ResetWeaponSpreadRecoil();
		return;
	}

	if (EquippedWeapon)
	{
		EquippedWeapon->ConfigureRuntimeSpreadRecoil(SelectedWeaponTypeTag, RecoilDefinition);
	}
}

void ATunaSweeperTopDownCharacter::ResetWeaponSpreadRecoil()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->ResetRuntimeSpreadRecoil();
	}
}

bool ATunaSweeperTopDownCharacter::TryGetSelectedWeaponTypeTag(FName& OutWeaponTypeTag) const
{
	OutWeaponTypeTag = NAME_None;
	if (bMeleeWeaponSelected || SelectedWeaponSlotNumber <= 0)
	{
		return false;
	}

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return false;
	}

	FTunaSweeperItemInstance WeaponInstance;
	FTunaSweeperItemDefinition WeaponDefinition;
	if (!TunaGameInstance->TryGetEquipmentWeaponSlotItem(SelectedWeaponSlotNumber, WeaponInstance, WeaponDefinition) ||
		WeaponDefinition.WeaponTypeTag.IsNone())
	{
		return false;
	}

	OutWeaponTypeTag = WeaponDefinition.WeaponTypeTag;
	return true;
}

float ATunaSweeperTopDownCharacter::ResolveWeaponSpreadHalfAngleDegrees(FName WeaponTypeTag) const
{
	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	FTunaSweeperWeaponSpreadRecoilDefinition RecoilDefinition;
	if (!EquippedWeapon ||
		!TunaGameInstance ||
		!TunaGameInstance->TryGetWeaponSpreadRecoilDefinition(WeaponTypeTag, RecoilDefinition))
	{
		return 0.0f;
	}

	EquippedWeapon->ConfigureRuntimeSpreadRecoil(WeaponTypeTag, RecoilDefinition);
	return bIsAiming
		? EquippedWeapon->GetRuntimeAimedSpreadHalfAngleDegrees()
		: EquippedWeapon->GetRuntimeSpreadHalfAngleDegrees() * FMath::Max(1.0f, HipFireSpreadMultiplier);
}

void ATunaSweeperTopDownCharacter::AddWeaponSpreadRecoilShot(FName WeaponTypeTag)
{
	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	FTunaSweeperWeaponSpreadRecoilDefinition RecoilDefinition;
	if (!EquippedWeapon ||
		!TunaGameInstance ||
		!TunaGameInstance->TryGetWeaponSpreadRecoilDefinition(WeaponTypeTag, RecoilDefinition))
	{
		return;
	}

	EquippedWeapon->ConfigureRuntimeSpreadRecoil(WeaponTypeTag, RecoilDefinition);
	EquippedWeapon->AddRuntimeSpreadRecoilShot();
}
