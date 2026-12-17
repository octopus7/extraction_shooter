#include "Retreat/RetreatSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Retreat/RetreatClearable.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatBuilder.h"
#include "Retreat/RetreatSave.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogRetreat, Log, All);

namespace
{
	constexpr double IdleDelay = 2.0;

	bool IsOperating(const APlayerController* PC)
	{
		if (!PC)
		{
			return false;
		}
		if (PC->IsInputKeyDown(EKeys::AnyKey))
		{
			return true;
		}
		for (const FKey& Key : {EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX,
			EKeys::Gamepad_RightY, EKeys::Gamepad_LeftTriggerAxis, EKeys::Gamepad_RightTriggerAxis})
		{
			if (FMath::Abs(PC->GetInputAnalogKeyState(Key)) > 0.2f)
			{
				return true;
			}
		}
		return false;
	}
}

bool URetreatSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && Super::ShouldCreateSubsystem(Outer) && World->IsGameWorld() &&
		UWorld::RemovePIEPrefix(World->GetPackage()->GetName()) == TEXT("/Game/Maps/WildwoodRetreat");
}

void URetreatSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (const auto* Game = Cast<UTunaSweeperGameInstance>(InWorld.GetGameInstance()))
	{
		LoadSlot(Game->GetActiveSaveSlotIndex());
	}
}

void URetreatSubsystem::LoadSlot(int32 Slot)
{
	GetWorld()->GetTimerManager().ClearTimer(IdleTimer);
	bDirty = false;
	State = URetreatSave::Load(Slot);
	if (!State)
	{
		UE_LOG(LogRetreat, Warning, TEXT("Slot %d retreat could not be recovered. Clearing is disabled."), Slot);
	}

	// Keep authored actors available to restore the original layout on a live slot switch.
	TActorIterator<ARetreatBoundary> Boundaries(GetWorld());
	ARetreatBoundary* Boundary = Boundaries ? *Boundaries : nullptr;
	if (Boundary)
	{
		++Boundaries;
	}
	if (!Boundary || Boundaries)
	{
		UE_LOG(LogRetreat, Warning, TEXT("Expected one retreat boundary. Clearing is disabled."));
		Boundary = nullptr;
	}
	TMap<FName, int32> IdCounts;
	for (TActorIterator<ARetreatClearable> It(GetWorld()); It; ++It)
	{
		++IdCounts.FindOrAdd(It->PersistentId);
	}
	for (TActorIterator<ARetreatClearable> It(GetWorld()); It; ++It)
	{
		const FName Id = It->PersistentId;
		const bool bUnique = !Id.IsNone() && IdCounts.FindChecked(Id) == 1;
		if (!bUnique)
		{
			UE_LOG(LogRetreat, Warning, TEXT("Missing or duplicate retreat ID on %s"), *It->GetName());
		}
		const bool bEditable = bUnique && State && Boundary && Boundary->ContainsPoint(It->GetActorLocation());
		It->ApplyState(bEditable && State->ClearedIds.Contains(Id), bEditable);
	}
	if (!IsValid(Builder)) Builder = GetWorld()->SpawnActor<ARetreatBuilder>();
	if (Builder) Builder->BindSlot(State, Boundary);
}

bool URetreatSubsystem::Clear(ARetreatClearable& Object)
{
	if (!State || !Object.CanClear() || Object.GetWorld() != GetWorld() || Object.PersistentId.IsNone() ||
		State->ClearedIds.Contains(Object.PersistentId))
	{
		return false;
	}
	State->ClearedIds.Add(Object.PersistentId);
	Object.ApplyState(true, true);
	MarkDirty();
	return true;
}

void URetreatSubsystem::MarkDirty()
{
	bDirty = true;
	NextSaveTime = FPlatformTime::Seconds() + IdleDelay;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!Timers.IsTimerActive(IdleTimer))
	{
		Timers.SetTimer(IdleTimer, this, &URetreatSubsystem::CheckIdle, 0.25f, true);
	}
}

void URetreatSubsystem::CheckIdle()
{
	const double Now = FPlatformTime::Seconds();
	if ((IsValid(Builder) && Builder->IsOperating()) || IsOperating(GetWorld()->GetFirstPlayerController()))
	{
		NextSaveTime = Now + IdleDelay;
		return;
	}
	if (Now < NextSaveTime)
	{
		return;
	}
	if (FSlateApplication::IsInitialized())
	{
		const auto& Slate = FSlateApplication::Get();
		if (Slate.GetCurrentTime() - Slate.GetLastUserInteractionTime() < IdleDelay)
		{
			return;
		}
	}
	if (!Flush())
	{
		NextSaveTime = Now + 5.0;
	}
}

bool URetreatSubsystem::Flush()
{
	if (bDirty && (!State || !State->Write()))
	{
		UE_LOG(LogRetreat, Warning, TEXT("Could not save the retreat. Changes are still pending."));
		return false;
	}

	bDirty = false;
	GetWorld()->GetTimerManager().ClearTimer(IdleTimer);
	return true;
}

void URetreatSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
	Flush();
	InWorld.GetTimerManager().ClearTimer(IdleTimer);
	Super::OnWorldEndPlay(InWorld);
}
