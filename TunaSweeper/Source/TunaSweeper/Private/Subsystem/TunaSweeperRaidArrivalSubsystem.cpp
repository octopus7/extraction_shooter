#include "Subsystem/TunaSweeperRaidArrivalSubsystem.h"
#include "Settings/TunaSweeperRaidLevels.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "UObject/UObjectGlobals.h"

void FTunaSweeperPendingRaidArrival::Prepare(FName Destination, ETunaSweeperRaidArrivalGroup Group)
{
    Reset();
    if (!Destination.IsNone() && Group != ETunaSweeperRaidArrivalGroup::None)
    {
        DestinationName = Destination;
        ArrivalGroup = Group;
    }
}

ETunaSweeperRaidArrivalGroup FTunaSweeperPendingRaidArrival::Consume(FName LoadedLevel)
{
    const auto Result = TunaSweeperRaidLevels::SameLevel(DestinationName, LoadedLevel)
        ? ArrivalGroup : ETunaSweeperRaidArrivalGroup::None;
    Reset();
    return Result;
}

void FTunaSweeperPendingRaidArrival::Reset()
{
    DestinationName = NAME_None;
    ArrivalGroup = ETunaSweeperRaidArrivalGroup::None;
}

void UTunaSweeperRaidArrivalSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddWeakLambda(this, [this](UWorld* World)
    {
        // Initial player spawning precedes PostLoadMap. Expire unused requests too.
        if (World && World->GetGameInstance() == GetGameInstance())
        {
            Pending.Reset();
            if (auto* Game = Cast<UTunaSweeperGameInstance>(GetGameInstance()))
                Game->RemoveVolatileItemsOnBaseArrival(TunaSweeperRaidLevels::ShortName(FName(*World->GetMapName())));
        }
    });
    if (GEngine) TravelFailureHandle = GEngine->OnTravelFailure().AddWeakLambda(this,
        [this](UWorld* World, ETravelFailure::Type, const FString&)
        {
            if (World && World->GetGameInstance() == GetGameInstance()) Pending.Reset();
        });
}

void UTunaSweeperRaidArrivalSubsystem::Deinitialize()
{
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
    if (GEngine) GEngine->OnTravelFailure().Remove(TravelFailureHandle);
    Pending.Reset();
    Super::Deinitialize();
}

void UTunaSweeperRaidArrivalSubsystem::PrepareArrival(FName Destination, ETunaSweeperRaidArrivalGroup Group)
{
    Pending.Prepare(Destination, Group);
}

ETunaSweeperRaidArrivalGroup UTunaSweeperRaidArrivalSubsystem::ConsumeArrival(UWorld* World)
{
    if (!World || World->GetGameInstance() != GetGameInstance()) return ETunaSweeperRaidArrivalGroup::None;
    return Pending.Consume(FName(*World->GetMapName()));
}

APlayerStart* UTunaSweeperRaidArrivalSubsystem::SelectRandomStart(const TArray<APlayerStart*>& Starts,
    ETunaSweeperRaidArrivalGroup Group, FRandomStream& Random)
{
    if (Group == ETunaSweeperRaidArrivalGroup::None) return nullptr;
    TArray<APlayerStart*> Matches;
    for (APlayerStart* Start : Starts)
    {
        const auto* RaidStart = Cast<ATunaSweeperRaidPlayerStart>(Start);
        if (IsValid(RaidStart) && RaidStart->ArrivalGroup == Group) Matches.Add(Start);
    }
    return Matches.IsEmpty() ? nullptr : Matches[Random.RandRange(0, Matches.Num() - 1)];
}
