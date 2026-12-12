#include "Effect/TunaSweeperMeleeImpactBurstActor.h"

#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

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

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Impact(
		TEXT("/Game/Effects/Melee/NS_MeleeImpact.NS_MeleeImpact"));
	if (Impact.Succeeded())
	{
		ImpactBurst->SetAsset(Impact.Object);
	}

	VisionSubjectComponent = CreateDefaultSubobject<UTunaSweeperVisionSubjectComponent>(TEXT("VisionSubject"));
}

void ATunaSweeperMeleeImpactBurstActor::BeginPlay()
{
	Super::BeginPlay();

	SetBurstColor(BurstColor);
	ImpactBurst->Activate(true);
}

void ATunaSweeperMeleeImpactBurstActor::SetBurstColor(const FLinearColor& InBurstColor)
{
	BurstColor = InBurstColor;
	ImpactBurst->SetVariableLinearColor(TEXT("User.BurstColor"), BurstColor);
}
