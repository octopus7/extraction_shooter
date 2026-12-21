#include "Effect/TunaSweeperMeleeImpactBurstActor.h"

#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Effect/TunaSweeperEffectDefaults.h"

ATunaSweeperMeleeImpactBurstActor::ATunaSweeperMeleeImpactBurstActor()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 0.55f;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	ImpactBurst = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ImpactBurst"));
	ImpactBurst->SetupAttachment(SceneRoot);
	ImpactBurst->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImpactBurst->SetCastShadow(false);
	ImpactBurst->SetAutoActivate(false);

	VisionSubjectComponent = CreateDefaultSubobject<UTunaSweeperVisionSubjectComponent>(TEXT("VisionSubject"));
}

void ATunaSweeperMeleeImpactBurstActor::BeginPlay()
{
	Super::BeginPlay();

	TunaSweeperEffects::SetDefaultSystem(*ImpactBurst, TEXT("/Game/Effects/Melee/NS_MeleeImpact.NS_MeleeImpact"));
	SetBurstColor(BurstColor);
	ImpactBurst->Activate(true);
}

void ATunaSweeperMeleeImpactBurstActor::SetBurstColor(const FLinearColor& InBurstColor)
{
	BurstColor = InBurstColor;
	ImpactBurst->SetVariableLinearColor(TEXT("User.BurstColor"), BurstColor);
}
