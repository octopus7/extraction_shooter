#include "Component/TunaSweeperLaserSightComponent.h"

#include "Engine/World.h"
#include "Game/TunaSweeperBossTestGameMode.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName LaserColorName(TEXT("User.LaserColor"));
}

UTunaSweeperLaserSightComponent::UTunaSweeperLaserSightComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bAutoActivate = false;
	SetAutoActivate(false);
	SetHiddenInGame(true);
	SetVisibility(false, true);

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> LaserSightSystem(
		TEXT("/Game/FX/NS_LaserSight.NS_LaserSight"));
	if (LaserSightSystem.Succeeded())
	{
		SetAsset(LaserSightSystem.Object);
	}

	ApplyLaserSightParameters();
}

void UTunaSweeperLaserSightComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->GetAuthGameMode<ATunaSweeperBossTestGameMode>() && GetAsset())
	{
		// Preserve the weapon's authored colour, including per-blueprint overrides.
		const FNiagaraVariableBase Color(FNiagaraTypeDefinition::GetColorDef(), LaserColorName);
		ArenaBeamColor = GetOverrideParameters().GetParameterOptionalValue<FLinearColor>(Color);
		if (!ArenaBeamColor)
			ArenaBeamColor = GetAsset()->GetExposedParameters().GetParameterOptionalValue<FLinearColor>(Color);
	}
	ApplyLaserSightParameters();
	SetLaserSightEnabled(bLaserSightEnabled);
}

void UTunaSweeperLaserSightComponent::SetBeamEnd(const FVector& InBeamEnd)
{
	BeamEnd = InBeamEnd;
	ApplyLaserSightParameters();
}

void UTunaSweeperLaserSightComponent::SetLaserSightDebugEnabled(bool bEnabled)
{
	bLaserSightDebugEnabled = bEnabled;
}

void UTunaSweeperLaserSightComponent::SetLaserSightEnabled(bool bEnabled)
{
	bLaserSightEnabled = bEnabled;
	SetHiddenInGame(!bLaserSightEnabled);
	SetVisibility(bLaserSightEnabled, true);

	if (bLaserSightEnabled)
	{
		ApplyLaserSightParameters();
		Activate(true);
	}
	else
	{
		DeactivateImmediate();
	}
}

void UTunaSweeperLaserSightComponent::ApplyLaserSightParameters()
{
	SetVariableVec3(FName(TEXT("User.BeamEnd")), BeamEnd);
	if (!ArenaBeamColor) return;
	const auto* Arena = GetWorld()->GetAuthGameMode<ATunaSweeperBossTestGameMode>();
	const float Intensity = Arena ? Arena->GetArenaLaserIntensity() : 1.f;
	if (AppliedIntensity == Intensity) return;
	AppliedIntensity = Intensity;
	FLinearColor Tint = *ArenaBeamColor * Intensity;
	Tint.A = ArenaBeamColor->A;
	SetVariableLinearColor(LaserColorName, Tint);
}
