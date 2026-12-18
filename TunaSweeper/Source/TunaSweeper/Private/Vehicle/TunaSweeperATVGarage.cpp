#include "Vehicle/TunaSweeperATVGarage.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr int32 SlatCount = 15;
    constexpr float SlatHeight = 16.4f;
    constexpr float ShutterTravel = SlatHeight * SlatCount;
    constexpr float FloorHeight = 10.f;
}

ATunaSweeperATVGarage::ATunaSweeperATVGarage()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    auto* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Building"));
    SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Static);
    Body->SetCollisionProfileName(TEXT("NoCollision"));

    auto Visual = [this](FName Name)
    {
        auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetCollisionProfileName(TEXT("NoCollision"));
        Mesh->SetCanEverAffectNavigation(false);
        return Mesh;
    };
    // Collision stays independent of the camera cutaway and decorative mesh detail.
    auto Solid = [this](FName Name, FVector Center, FVector HalfSize)
    {
        auto* Box = CreateDefaultSubobject<UBoxComponent>(Name);
        Box->SetupAttachment(RootComponent);
        Box->SetMobility(EComponentMobility::Static);
        Box->SetRelativeLocation(Center);
        Box->InitBoxExtent(HalfSize);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        return Box;
    };
    Solid(TEXT("Slab"), {0,0,1}, {241,280,9});
    Solid(TEXT("Apron"), {-310,0,3}, {71,192.5,4})->SetRelativeRotation(FRotator(2,0,0));
    Solid(TEXT("RearWall"), {231,0,161}, {9,280,152});
    Solid(TEXT("WestWall"), {0,-270,161}, {240,10,152});
    Solid(TEXT("EastWall"), {0,270,161}, {240,10,152});
    Solid(TEXT("WestPost"), {-235,-221,161}, {20,59,152});
    Solid(TEXT("EastPost"), {-235,221,161}, {20,59,152});
    Solid(TEXT("Counter"), {111,-208,55}, {80,47,45});
    Solid(TEXT("Stock"), {113,198,56}, {68,60,46});
    Solid(TEXT("Tyres"), {-119,-213,36}, {45,43,26});
    Solid(TEXT("Drums"), {-74,211,48}, {44,41,38});
    FrontRoof = Visual(TEXT("FrontRoof"));
    BackRoof = Visual(TEXT("BackRoof"));
    LockedLamp = Visual(TEXT("LockedLamp"));
    ReadyLamp = Visual(TEXT("ReadyLamp"));
    for (auto* Lamp : {LockedLamp.Get(), ReadyLamp.Get()})
    {
        Lamp->SetRelativeLocation({-261,227,204});
        Lamp->SetRelativeScale3D({0.07,0.42,0.13});
    }
    ReadyLamp->SetVisibility(false);
    for (int32 Side : {-1,1})
    {
        auto* Light = CreateDefaultSubobject<UPointLightComponent>(Side < 0 ? TEXT("WestLight") : TEXT("EastLight"));
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation({-151,Side * 118.0,194});
        Light->SetIntensity(12.f);
        Light->SetAttenuationRadius(386.f);
        Light->SetLightColor(FLinearColor(1.f,.84f,.62f));
        Light->SetCastShadows(false);
        Light->SetVisibility(false);
        WorkLights.Add(Light);
    }
    for (int32 Index = 0; Index < SlatCount; ++Index)
    {
        auto* Slat = Visual(*FString::Printf(TEXT("ShutterSlat%02d"), Index));
        Slat->SetMobility(EComponentMobility::Movable);
        Slat->SetRelativeLocation({-230,0,FloorHeight + (Index + .5f) * SlatHeight});
        Slats.Add(Slat);
    }
    ShutterBlocker = Solid(TEXT("ShutterBlocker"), {-230,0,FloorHeight + ShutterTravel/2}, {8,170,ShutterTravel/2});
    ShutterBlocker->SetMobility(EComponentMobility::Movable);
}

void ATunaSweeperATVGarage::BeginPlay()
{
    Super::BeginPlay();
    auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
    if (!Game) return;
    Game->GetInventorySlots();
    FTunaSweeperWorldProgressSaveData Power;
    ApplyPower(Game->TryGetWorldProgressState(PowerProgressId, Power) &&
        Power.State == ETunaSweeperWorldProgressState::Completed, true);
    Game->OnWorldProgressChanged.AddUObject(this, &ThisClass::ReadPower);
}

void ATunaSweeperATVGarage::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
        Game->OnWorldProgressChanged.RemoveAll(this);
    Super::EndPlay(Reason);
}

void ATunaSweeperATVGarage::ReadPower()
{
    auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
    FTunaSweeperWorldProgressSaveData Power;
    const bool bNowPowered = Game && Game->TryGetWorldProgressState(PowerProgressId, Power) &&
        Power.State == ETunaSweeperWorldProgressState::Completed;
    if (bNowPowered != bPowered) ApplyPower(bNowPowered, false);
}

void ATunaSweeperATVGarage::ApplyPower(bool bNewPower, bool bInitial)
{
    bPowered = bNewPower;
    LockedLamp->SetVisibility(!bPowered);
    ReadyLamp->SetVisibility(bPowered);
    for (const auto& Light : WorkLights) Light->SetVisibility(bPowered);
    // Loaded, already-powered garages start open without replaying the reveal.
    OpenTime = bPowered && bInitial ? 1.f : 0.f;
    PositionShutter(OpenTime);
    UpdateRoof();
    SetActorTickEnabled(bPowered);
    SetActorTickInterval(OpenTime >= 1.f ? .1f : 0.f);
}

void ATunaSweeperATVGarage::PositionShutter(float Fraction)
{
    const float Lift = Fraction * ShutterTravel;
    for (int32 Index = 0; Index < Slats.Num(); ++Index)
    {
        // Each rigid blade disappears into the drum behind the lintel.
        const float Height = Lift + (Index + .5f) * SlatHeight;
        auto* Slat = Slats[Index].Get();
        Slat->SetVisibility(Height < ShutterTravel);
        if (Slat->IsVisible()) Slat->SetRelativeLocation({-230,0,FloorHeight + Height});
    }
    if (Fraction >= 1.f)
    {
        ShutterBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return;
    }
    ShutterBlocker->SetBoxExtent({8,170,(ShutterTravel - Lift) * .5f}, false);
    ShutterBlocker->SetRelativeLocation({-230,0,FloorHeight + (ShutterTravel + Lift) * .5f});
    ShutterBlocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void ATunaSweeperATVGarage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (OpenTime < 1.f)
    {
        OpenTime = FMath::Min(1.f, OpenTime + DeltaSeconds / FMath::Max(.1f, OpenDuration));
        PositionShutter(FMath::SmoothStep(0.f, 1.f, OpenTime));
        if (OpenTime >= 1.f) SetActorTickInterval(.1f);
    }
    UpdateRoof();
}

void ATunaSweeperATVGarage::UpdateRoof()
{
    const auto* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    bool bCutFront = false;
    bool bInside = false;
    if (bPowered && OpenTime >= .36f && Player)
    {
        const FVector Local = GetActorTransform().InverseTransformPosition(Player->GetActorLocation());
        bInside = FMath::Abs(Local.X) <= 260 && FMath::Abs(Local.Y) <= 286;
        bCutFront = bInside || (Player->GetPlayerCameraMode() != ETunaSweeperPlayerCameraMode::LowFront &&
            Local.SizeSquared2D() < FMath::Square(1100.f));
    }
    FrontRoof->SetHiddenInGame(bCutFront);
    BackRoof->SetHiddenInGame(bInside);
}

bool ATunaSweeperATVGarage::BlocksSupplyDrop(const FVector& Landing, float Radius) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(Landing);
    return Local.X > -1440.f - Radius && Local.X < 250.f + Radius &&
        FMath::Abs(Local.Y) < (Local.X < -300.f ? 170.f : 285.f) + Radius;
}
