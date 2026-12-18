#include "Vehicle/TunaSweeperRepairableATVActor.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Subsystem/TunaSweeperQuestSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/TunaSweeperATVActor.h"
#include "Vehicle/ATVPlacementDataAsset.h"

ATunaSweeperRepairableATVActor::ATunaSweeperRepairableATVActor()
{
    // Keep the shared repair transaction and interaction, but present an immovable vehicle shell.
    FacilityMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FacilityMesh->SetCanEverAffectNavigation(false);
    VehicleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VehicleMesh"));
    VehicleMesh->SetupAttachment(RootComponent);
    VehicleMesh->SetCollisionProfileName(TEXT("BlockAll"));
    VehicleMesh->SetSimulatePhysics(false);
    VehicleMesh->SetEnableGravity(false);
    VehicleMesh->SetCanEverAffectNavigation(true);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mesh(TEXT("/Game/Meshes/Props/ATV/LowBake/SKM_ATV_Low.SKM_ATV_Low"));
    if (Mesh.Succeeded()) VehicleMesh->SetSkeletalMesh(Mesh.Object);
    static ConstructorHelpers::FObjectFinder<UPhysicsAsset> Physics(TEXT("/Game/Meshes/Props/ATV/PA_ATV.PA_ATV"));
    if (Physics.Succeeded()) VehicleMesh->SetPhysicsAsset(Physics.Object);

    RequiredItemId = 6016;
    RequiredItemQuantity = 1;
    bRequiresItem = true;
    bConsumeRequiredItem = true;
    Interactable->SetRelativeLocation(FVector(0.0, 0.0, 140.0));
    FaultSparks->SetRelativeLocation(FVector(-25.0, 0.0, 45.0));
}

void ATunaSweeperRepairableATVActor::RefreshFacilityState()
{
    Super::RefreshFacilityState();
    if (!PlacementData || !GetWorld() || !GetWorld()->IsGameWorld() ||
        (DisplayedRepairState.IsSet() && DisplayedRepairState.GetValue() == IsRepaired()))
        return;
    DisplayedRepairState = IsRepaired();
    const FATVPlacement& Pose = IsRepaired() ? PlacementData->RepairedDisplay : PlacementData->Broken;
    SetActorTransform(Pose.Resolve(LevelTransform), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATunaSweeperRepairableATVActor::BeginPlay()
{
    LevelTransform = GetActorTransform();
    DisplayedRepairState.Reset();
    // The base loads persisted repair state. Its later inventory/quest callbacks only refresh scenery.
    Super::BeginPlay();
    UWorld* World = GetWorld();
    if (!World || !World->IsGameWorld() || !IsRepaired() || RequiredRewardQuestId <= 0 || !RepairedVehicleClass)
        return;
    auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
    auto* Quests = Game ? Game->GetSubsystem<UTunaSweeperQuestSubsystem>() : nullptr;
    if (!Quests || Quests->GetQuestState(RequiredRewardQuestId) != ETunaSweeperQuestState::RewardCompleted)
        return;

    // Only BeginPlay may replace the shell: claiming the reward while this map is open cannot spawn it.
    // Select a spawn pose exactly once. A positive legacy balance proves a prior fill;
    // an empty tank alone does not (an unfilled ATV can also be destroyed).
    FTunaSweeperWorldProgressSaveData Filled;
    bool bParkByRoad = !FirstRefuelProgressId.IsNone() &&
        Game->TryGetWorldProgressState(FirstRefuelProgressId, Filled) && Filled.State == ETunaSweeperWorldProgressState::Completed;
    if (!FirstRefuelProgressId.IsNone() && !bParkByRoad &&
        Game->GetVehicleFuel(ATunaSweeperATVActor::MakeFuelKey(GetLevel(), ProgressObjectId)) > 0.f)
    {
        bParkByRoad = Game->UpdateWorldProgressState(FirstRefuelProgressId, ProgressObjectId,
            ETunaSweeperWorldProgressState::Completed, 1, 1, false);
    }
    const FTransform SpawnTransform = PlacementData
        ? (bParkByRoad ? PlacementData->AfterFirstRefuel : PlacementData->FirstDeparture).Resolve(LevelTransform)
        : LevelTransform;
    FActorSpawnParameters Spawn;
    Spawn.OverrideLevel = GetLevel();
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Spawn.CustomPreSpawnInitialization = [this](AActor* Actor)
    {
        auto* ATV = CastChecked<ATunaSweeperATVActor>(Actor);
        ATV->FuelSessionId = ProgressObjectId;
        ATV->FirstRefuelProgressId = FirstRefuelProgressId;
    };
    if (World->SpawnActor<ATunaSweeperATVActor>(RepairedVehicleClass, SpawnTransform, Spawn))
        Destroy();
}
