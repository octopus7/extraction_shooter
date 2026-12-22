#include "TunaSweeperTopDownCharacterShared.h"
#include "Component/TunaSweeperOutfitComponent.h"

float ATunaSweeperTopDownCharacter::GetStaminaPercent() const
{
	return MaxStamina > 0.0f
		? FMath::Clamp(CurrentStamina / MaxStamina, 0.0f, 1.0f)
		: 0.0f;
}

void ATunaSweeperTopDownCharacter::SetRetreatWalkGait(TOptional<float> Gait)
{
	const bool bChangedMode = RetreatWalkGait.IsSet() != Gait.IsSet();
	RetreatWalkGait = Gait;
	if (bChangedMode) SetHousingModeVisualHidden(Gait.IsSet());
}

void ATunaSweeperTopDownCharacter::SetHousingModeVisualHidden(bool bShouldHide)
{
	if (bHousingModeVisualHidden == bShouldHide)
	{
		RefreshCharacterVisualVisibility();
		return;
	}

	bHousingModeVisualHidden = bShouldHide;
	RefreshCharacterVisualVisibility();
}

void ATunaSweeperTopDownCharacter::RefreshCarryWeightConditionDebuffs()
{
	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	if (!TunaGameInstance)
	{
		return;
	}

	TunaGameInstance->RefreshCarryWeightState();
	const bool bMovementBlocked = TunaGameInstance->IsCarryWeightMovementBlocked();
	const bool bOverweight = TunaGameInstance->IsCarryWeightOverLimit();
	if (DebuffComponent)
	{
		DebuffComponent->SetConditionalDebuffActive(
			TunaSweeperDebuff::MovementBlockedDebuffId(),
			bMovementBlocked,
			this);
		DebuffComponent->SetConditionalDebuffActive(
			TunaSweeperDebuff::OverweightDebuffId(),
			bOverweight && !bMovementBlocked,
			this);
	}

	if (!bOverweight)
	{
		bSprintLockedUntilReleased = false;
	}

	UpdateMovementSpeed();
}

void ATunaSweeperTopDownCharacter::RefreshCharacterVisualVisibility()
{
	const bool bHideBody = bHousingModeVisualHidden && !RetreatWalkGait.IsSet();
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (CharacterMesh)
	{
		CharacterMesh->SetHiddenInGame(bHideBody);
		CharacterMesh->SetVisibility(!bHideBody, true);
	}

	const bool bHasCharacterMesh = CharacterMesh && CharacterMesh->GetSkeletalMeshAsset();
	if (VisualMesh)
	{
		VisualMesh->SetHiddenInGame(bHideBody || bHasCharacterMesh);
		VisualMesh->SetVisibility(!bHideBody && !bHasCharacterMesh, true);
	}

	if (EquippedWeapon)
	{
		EquippedWeapon->SetActorHiddenInGame(ShouldHideEquippedWeapon());
		ApplyEquippedWeaponAttachmentVisuals();
	}

	if (StaminaGaugeWidgetComponent)
	{
		StaminaGaugeWidgetComponent->SetHiddenInGame(bHousingModeVisualHidden);
		if (bHousingModeVisualHidden)
		{
			StaminaGaugeWidgetComponent->SetVisibility(false);
		}
	}
	if (OutfitComponent) OutfitComponent->RefreshVisibility(bHideBody);
}

void ATunaSweeperTopDownCharacter::CacheBaseSurvivalStats()
{
	if (bBaseSurvivalStatsCached)
	{
		return;
	}

	if (VitalsComponent)
	{
		const FTunaSweeperVitalsState& VitalsState = VitalsComponent->GetVitalsState();
		BaseMaxHealth = FMath::Max(1.0f, VitalsState.MaxHealth);
		BaseMaxFood = FMath::Max(1.0f, VitalsState.MaxFood);
		BaseMaxHydration = FMath::Max(1.0f, VitalsState.MaxHydration);
	}

	BaseMaxStamina = FMath::Max(1.0f, MaxStamina);
	bBaseSurvivalStatsCached = true;
}

void ATunaSweeperTopDownCharacter::ApplyProgressionStatBonuses()
{
	CacheBaseSurvivalStats();

	UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	const FTunaSweeperExperienceLevelStatBonuses Bonuses = TunaGameInstance
		? TunaGameInstance->GetCurrentExperienceLevelStatBonuses()
		: FTunaSweeperExperienceLevelStatBonuses();
	const FTunaSweeperResearchStatBonuses ResearchBonuses = TunaGameInstance && TunaGameInstance->GetSubsystem<UTunaSweeperResearchSubsystem>()
		? TunaGameInstance->GetSubsystem<UTunaSweeperResearchSubsystem>()->GetAppliedStatBonuses()
		: FTunaSweeperResearchStatBonuses();

	if (VitalsComponent)
	{
		VitalsComponent->SetMaxVitals(
			BaseMaxHealth + Bonuses.MaxHealthBonus + ResearchBonuses.MaxHealth,
			BaseMaxFood + Bonuses.MaxFoodBonus + ResearchBonuses.MaxFood,
			BaseMaxHydration + Bonuses.MaxHydrationBonus + ResearchBonuses.MaxHydration,
			true);
	}

	const float OldMaxStamina = FMath::Max(1.0f, MaxStamina);
	const float StaminaRatio = FMath::Clamp(CurrentStamina / OldMaxStamina, 0.0f, 1.0f);
	MaxStamina = FMath::Max(1.0f, TunaSweeperCombatValue::Round(BaseMaxStamina + Bonuses.MaxStaminaBonus + ResearchBonuses.MaxStamina));
	CurrentStamina = TunaSweeperCombatValue::ClampGauge(MaxStamina * StaminaRatio, MaxStamina);
	if (OldMaxStamina != MaxStamina) StaminaRemainder = 0.0;
	RefreshCarryWeightConditionDebuffs();
}

void ATunaSweeperTopDownCharacter::ApplyBunkerPeaceZoneVitalsRules()
{
	const UWorld* World = GetWorld();
	if (!World || !World->GetMapName().EndsWith(TEXT("BunkerMap")) || !VitalsComponent)
	{
		return;
	}

	if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
	{
		TunaGameInstance->ConsumePendingBunkerEntryVitals(VitalsComponent);
	}

	FTunaSweeperVitalsDepletionMultipliers PeaceZoneMultipliers;
	PeaceZoneMultipliers.Health = 1.0f;
	PeaceZoneMultipliers.Food = 0.0f;
	PeaceZoneMultipliers.Hydration = 0.0f;
	VitalsComponent->SetDepletionRateMultipliers(PeaceZoneMultipliers);
}

