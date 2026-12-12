#include "Interaction/GrandfatherClock.h"
#include "Components/StaticMeshComponent.h"
#include "Game/TunaSweeperGameInstance.h"
#include "UI/Astra/FloorClockGPT63Astra.h"

AGrandfatherClock::AGrandfatherClock()
{
	PrimaryActorTick.bCanEverTick = true;
	VisualMesh->SetRelativeScale3D(FVector::OneVector);
	VisualMesh->SetStaticMesh(nullptr);
	HourHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HourHand"));
	MinuteHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MinuteHand"));
	Pendulum = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pendulum"));
	for (auto* Part : {HourHand.Get(), MinuteHand.Get(), Pendulum.Get()})
	{
		Part->SetupAttachment(SceneRoot);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
	HourHand->SetRelativeLocation(FVector(-24, 0, 147));
	MinuteHand->SetRelativeLocation(FVector(-25, 0, 147));
	Pendulum->SetRelativeLocation(FVector(-16, 0, 109));
	InteractableComponent->SetRelativeLocation(FVector(-24, 0, 183));
	ConfigureInteractionDefaults(ETunaSweeperInteractionType::FloorClock, FText::GetEmpty(),
		TSoftClassPtr<UTunaSweeperInteractionMarkerWidget>(FSoftObjectPath(TEXT("/Game/UI/WBP_InteractionMarker.WBP_InteractionMarker_C"))),
		TEXT("ui.interaction.floor_clock"));
}

void AGrandfatherClock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	VisualMesh->SetStaticMesh(CabinetMesh);
	HourHand->SetStaticMesh(HourMesh);
	MinuteHand->SetStaticMesh(MinuteMesh);
	Pendulum->SetStaticMesh(PendulumMesh);
	ShowTime(610);
}

void AGrandfatherClock::ShowTime(double Minutes)
{
	HourHand->SetRelativeRotation(FRotator(0, 0, Minutes * .5));
	MinuteHand->SetRelativeRotation(FRotator(0, 0, Minutes * 6));
}

void AGrandfatherClock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
		ShowTime(Game->GetDayMinutes());
	Pendulum->SetRelativeRotation(FRotator(0, 0, 10 * FMath::Sin(GetWorld()->GetTimeSeconds() * UE_PI)));
}
