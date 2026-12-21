#include "Effect/TunaSweeperMeleeSwingTrailActor.h"

#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Effect/TunaSweeperEffectDefaults.h"

ATunaSweeperMeleeSwingTrailActor::ATunaSweeperMeleeSwingTrailActor()
{
	PrimaryActorTick.bCanEverTick = false;
	// Leave a short margin after the 0.28 s sweep, including when rendering is culled.
	InitialLifeSpan = 0.35f;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	SwingTrail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SwingTrail"));
	SwingTrail->SetupAttachment(SceneRoot);
	SwingTrail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SwingTrail->SetCastShadow(false);
	SwingTrail->SetAutoActivate(false);

	VisionSubjectComponent = CreateDefaultSubobject<UTunaSweeperVisionSubjectComponent>(TEXT("VisionSubject"));
}

void ATunaSweeperMeleeSwingTrailActor::BeginPlay()
{
	Super::BeginPlay();
	TunaSweeperEffects::SetDefaultSystem(*SwingTrail, TEXT("/Game/Effects/Melee/NS_MeleeSweep.NS_MeleeSweep"));
	SwingTrail->Activate(true);
}
