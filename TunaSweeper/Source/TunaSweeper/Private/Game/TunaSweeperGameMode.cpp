#include "Game/TunaSweeperGameMode.h"
#include "Game/VillageTunnelPlayerStart.h"
#include "Environment/DaylightCycle.h"
#include "Scenario/TrailerGameMode.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Subsystem/TunaSweeperRaidArrivalSubsystem.h"
#if WITH_EDITOR
#include "Subsystem/TunaSweeperRaidPlacementSubsystem.h"
#endif
#include "Subsystem/TunaSweeperAchievementSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Engine/PlayerStartPIE.h"

ATunaSweeperGameMode::ATunaSweeperGameMode()
{
	DefaultPawnClass = ATunaSweeperTopDownCharacter::StaticClass();
	PlayerControllerClass = ATunaSweeperPlayerController::StaticClass();
}

void ATunaSweeperGameMode::StartPlay()
{
	if (!IsA<ATrailerGameMode>()) ADaylightCycle::StartForWorld(GetWorld());
	Super::StartPlay();
#if WITH_EDITOR
	// Direct PIE duplicates the open map without broadcasting PostLoadMapWithWorld.
	UWorld* World = GetWorld();
	if (World->WorldType == EWorldType::PIE)
	{
		if (auto* Placement = UGameInstance::GetSubsystem<UTunaSweeperRaidPlacementSubsystem>(GetGameInstance()))
		{
			Placement->EnsureRaidPlacementActorsSpawnedForWorld(World);
		}
	}
#endif
}

AActor* ATunaSweeperGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	PendingTunnelStart.Reset();
	PendingLiftAchievementPlayer.Reset();
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (auto* Arrival = Instance->GetSubsystem<UTunaSweeperRaidArrivalSubsystem>())
		{
			const auto Group = Arrival->ConsumeArrival(GetWorld());
			if (Group != ETunaSweeperRaidArrivalGroup::None)
			{
				TArray<APlayerStart*> Starts;
				for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) Starts.Add(*It);
				FRandomStream Random(FMath::Rand());
				APlayerStart* Start = Arrival->SelectRandomStart(Starts, Group, Random);
				bLiftArrivalMissingStart = Start == nullptr;
				if (Group == ETunaSweeperRaidArrivalGroup::VillageTunnel) PendingTunnelStart = Cast<AVillageTunnelPlayerStart>(Start);
				else if (Start && Group != ETunaSweeperRaidArrivalGroup::VillageLighthouse) PendingLiftAchievementPlayer = Player;
				if (!Start) UE_LOG(LogTemp, Warning, TEXT("Lift arrival has no PlayerStart for group %d in %s"), static_cast<int32>(Group), *GetWorld()->GetMapName());
				return Start;
			}
		}
	}
	// Dedicated lift arrivals must not change ordinary travel/PIE starts. Preserve
	// the engine's clear-then-teleportable preference within the ordinary pool.
	UClass* PawnClass = GetDefaultPawnClassForController(Player);
	APawn* PawnToFit = PawnClass ? PawnClass->GetDefaultObject<APawn>() : nullptr;
	TArray<APlayerStart*> ClearStarts;
	TArray<APlayerStart*> AdjustableStarts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		APlayerStart* Start = *It;
		if (Start->IsA<ATunaSweeperRaidPlayerStart>()) continue;
		if (Start->IsA<APlayerStartPIE>()) return Start;
		FVector Location = Start->GetActorLocation();
		const FRotator Rotation = Start->GetActorRotation();
		if (!GetWorld()->EncroachingBlockingGeometry(PawnToFit, Location, Rotation)) ClearStarts.Add(Start);
		else if (GetWorld()->FindTeleportSpot(PawnToFit, Location, Rotation)) AdjustableStarts.Add(Start);
	}
	const TArray<APlayerStart*>& Starts = ClearStarts.IsEmpty() ? AdjustableStarts : ClearStarts;
	return Starts.IsEmpty() ? nullptr : Starts[FMath::RandRange(0, Starts.Num() - 1)];
}

AActor* ATunaSweeperGameMode::FindPlayerStart_Implementation(AController* Player, const FString& IncomingName)
{
	if (bLiftArrivalMissingStart) return nullptr;
	AActor* Start = Super::FindPlayerStart_Implementation(Player, IncomingName);
	// GameModeBase substitutes world origin for nullptr; a missing lift group must
	// remain an authoring failure instead of silently spawning outside its region.
	return bLiftArrivalMissingStart ? nullptr : Start;
}

void ATunaSweeperGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	const bool bLiftArrival = NewPlayer && PendingLiftAchievementPlayer.Get() == NewPlayer;
	PendingLiftAchievementPlayer.Reset();
	Super::FinishRestartPlayer(NewPlayer, StartRotation);
	if (PendingTunnelStart.IsValid() && NewPlayer && NewPlayer->IsLocalPlayerController())
		PendingTunnelStart->BeginArrival(Cast<ATunaSweeperPlayerController>(NewPlayer));
	PendingTunnelStart.Reset();
	// Destination selection and map loading alone do not prove a usable arrival.
	if (bLiftArrival && NewPlayer->IsLocalPlayerController() && NewPlayer->GetPawn())
		if (auto* Instance = GetGameInstance())
			if (auto* Achievements = Instance->GetSubsystem<UTunaSweeperAchievementSubsystem>())
				Achievements->ReportGameplayEvent(ETunaSweeperAchievementEvent::FacilityUsed, TEXT("facility.raid_lift"));
}
