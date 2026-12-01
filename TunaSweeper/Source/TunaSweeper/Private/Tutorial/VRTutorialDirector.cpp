#include "Tutorial/VRTutorialDirector.h"

#include "AI/VRTutorialRabbitEnemy.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "EngineUtils.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Interaction/TunaSweeperDoorActor.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Interaction/TunaSweeperSlidingDoorActor.h"
#include "Interaction/TutorialEntryKiosk.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float RadioReadSeconds = 2.6f;
	constexpr int32 Pistol = 1001, PistolAmmo = 2001, CannedFood = 3001, Jacket = 5010, Vest = 5001;
	const FName EnemyMarkerTags[] = { TEXT("VRTraining.FirstEnemy"), TEXT("VRTraining.SecondEnemy") };
	const FName EnemyActorTags[] = { TEXT("VRTraining.FirstEnemy.Live"), TEXT("VRTraining.SecondEnemy.Live") };
}

AVRTutorialDirector::AVRTutorialDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
}

AVRTutorialDirector* AVRTutorialDirector::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	TActorIterator<AVRTutorialDirector> Directors(World);
	return Directors ? *Directors : nullptr;
}

void AVRTutorialDirector::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (!GetWorld()->IsGameWorld() || GetNetMode() == NM_DedicatedServer) return;
	Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!Game.IsValid() || Game->IsCombatTestSession()) return;
	// The existing visited checkpoint belongs to the real slot and precedes the temporary inventory.
	ATutorialEntryKiosk::RecordTutorialArrival(this);
	Game->BeginCombatTestSession(true);
	bOwnsSession = true;
}

void AVRTutorialDirector::BeginPlay()
{
	Super::BeginPlay();
	if (!bOwnsSession) return;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("VRTraining.Door"))) ManualDoor = Cast<ATunaSweeperDoorActor>(*It);
		if (It->ActorHasTag(TEXT("VRTraining.RemoteDoor"))) RemoteDoor = Cast<ATunaSweeperSlidingDoorActor>(*It);
		if (It->ActorHasTag(TEXT("VRTraining.Hatch"))) Hatch = Cast<ATunaSweeperExtractionPointActor>(*It);
		for (int32 Index = 0; Index < 2; ++Index)
			if (It->ActorHasTag(EnemyMarkerTags[Index])) EnemyMarkers[Index] = *It;
	}
	if (Hatch.IsValid()) Hatch->SetTrainingDirector(this);
	Game->OnInventoryStateChanged.AddUObject(this, &ThisClass::ObserveInventory);
	Game->OnConsumableUsed.AddUObject(this, &ThisClass::OnConsumed);
	ObserveInventory();
}

void AVRTutorialDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bOwnsSession && Game.IsValid())
	{
		Game->OnInventoryStateChanged.RemoveAll(this);
		Game->OnConsumableUsed.RemoveAll(this);
		Game->EndCombatTestSession();
	}
	Super::EndPlay(Reason);
}

FName AVRTutorialDirector::GetCurrentRadioKey() const
{
	return CurrentCue > 0 ? FName(*FString::Printf(TEXT("ui.training.radio.%02d"), CurrentCue)) : NAME_None;
}

void AVRTutorialDirector::MarkAction(int32 CueNumber)
{
	CompletedActions |= 1u << CueNumber;
}

void AVRTutorialDirector::ObserveInventory()
{
	if (!Game.IsValid()) return;
	auto Contains = [this](const TArray<FTunaSweeperInventorySlot>& Slots, int32 Id)
	{
		for (const auto& Slot : Slots)
		{
			FTunaSweeperItemInstance Item;
			if (Game->TryGetItemInstance(Slot.ItemUid, Item) && Item.ItemId == Id) return true;
		}
		return false;
	};
	const int32 Reserve = Game->CountCarriedItemById(PistolAmmo);
	int32 Loaded = 0;
	for (const auto& Slot : Game->GetEquipmentSlots())
	{
		FTunaSweeperItemInstance Item;
		if (Game->TryGetItemInstance(Slot.ItemUid, Item) && Item.ItemId == Pistol)
		{
			bHasWeapon = true;
			Loaded += Item.LoadedAmmoCount;
		}
	}
	bHasAmmo |= Reserve > 0 || Loaded > 0;
	if (bHasWeapon && bHasAmmo) MarkAction(3);
	if (Loaded > 0) MarkAction(4);
	if (Contains(Game->GetEquipmentSlots(), Jacket)) MarkAction(6);
	if (Contains(Game->GetUsableQuickSlots(), CannedFood)) MarkAction(7);
	if (Game->CountCarriedItemById(Vest) > 0) MarkAction(13);
	bNeedsAmmo = (CompletedActions & (1u << 4)) && Loaded == 0 && Reserve == 0;
}

void AVRTutorialDirector::OnConsumed(int32 ItemId, ETunaSweeperItemSlotSource Source)
{
	if (ItemId != CannedFood) return;
	if (Source == ETunaSweeperItemSlotSource::UsableQuickSlot)
	{
		MarkAction(7);
		MarkAction(8);
	}
	else if (!(CompletedActions & (1u << 8)) && Game.IsValid() && Game->CountCarriedItemById(CannedFood) == 0)
	{
		// A player who eats the last can from inventory can still practice the quick slot.
		bNeedsFood = true;
	}
}

bool AVRTutorialDirector::SpawnEncounter(int32 Index)
{
	AActor* Marker = EnemyMarkers[Index].Get();
	if (!Marker) return false;
	const FTransform Pose = Marker->GetActorTransform();
	UClass* Class = Index == 0 ? ACompactVRTutorialRabbitEnemy::StaticClass() : AVRTutorialRabbitEnemy::StaticClass();
	auto* Enemy = GetWorld()->SpawnActorDeferred<AVRTutorialRabbitEnemy>(Class, Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Enemy) return false;
	Enemy->ConfigureSpawnData({}, TEXT("enemy.vr_tutorial_rabbit"), 7002, Index == 0 ? 8053 : 8056, 30.f, 0);
	Enemy->Tags.Add(EnemyActorTags[Index]);
	Enemies[Index] = Enemy;
	Enemy->OnDestroyed.AddDynamic(this, &ThisClass::OnEnemyDestroyed);
	Enemy->FinishSpawning(Pose);
	return true;
}

void AVRTutorialDirector::OnEnemyDestroyed(AActor* Actor)
{
	const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(Actor);
	if (!Enemy || !Enemy->IsDead()) return;
	if (Actor->ActorHasTag(EnemyActorTags[0])) MarkAction(5);
	if (Actor->ActorHasTag(EnemyActorTags[1])) MarkAction(12);
}

bool AVRTutorialDirector::OpenRemoteDoor()
{
	if (!RemoteDoor.IsValid()) return false;
	RemoteDoor->SetDoorOpen(true);
	MarkAction(11);
	return true;
}

bool AVRTutorialDirector::CanUseHatch() const
{
	return CurrentCue == 14;
}

void AVRTutorialDirector::CompleteHatchHold()
{
	if (CurrentCue == 14) Cue(15);
}

void AVRTutorialDirector::RetryHatch()
{
	if (CurrentCue == 15) Cue(14);
}

void AVRTutorialDirector::Cue(int32 Number)
{
	if (Number == 5 && !SpawnEncounter(0)) return;
	if (Number == 12 && !SpawnEncounter(1)) return;
	CurrentCue = Number;
	TimeOnCue = 0.f;
	OnRadioMessage.Broadcast(GetCurrentRadioKey());
}

void AVRTutorialDirector::Advance(float DeltaSeconds)
{
	TimeOnCue += DeltaSeconds;
	if (CurrentCue == 0)
	{
		Cue(1);
	}
	else if (CurrentCue < 14 && TimeOnCue >= RadioReadSeconds &&
		(CurrentCue < 3 || (CompletedActions & (1u << CurrentCue))))
	{
		Cue(CurrentCue + 1);
	}
}

void AVRTutorialDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!bOwnsSession || !Player || Player->IsDead()) return;
	if (CurrentCue == 0)
	{
		if (auto* Vitals = Player->FindComponentByClass<UTunaSweeperVitalsComponent>())
		{
			FTunaSweeperVitalsState State = Vitals->GetVitalsState();
			State.Food = 0.6f * State.MaxFood;
			Vitals->SetVitalsState(State);
		}
	}
	if (Player->IsSprinting())
	{
		SprintDistance += Player->GetVelocity().Size2D() * DeltaSeconds;
	}
	if (SprintDistance >= 100.f && ManualDoor.IsValid() &&
		FVector::DistSquared2D(ManualDoor->GetActorLocation(), Player->GetActorLocation()) <= FMath::Square(300.f)) MarkAction(9);
	if (ManualDoor.IsValid() && ManualDoor->IsOpen()) MarkAction(10);
	// Apply refills outside inventory callbacks, after the successful last shot or use.
	if (bNeedsAmmo && CurrentCue <= 12) bNeedsAmmo = !Game->AddItemToFirstAvailableInventorySlot(PistolAmmo, 12);
	if (bNeedsFood) bNeedsFood = !Game->AddItemToFirstAvailableInventorySlot(CannedFood, 1);
	Advance(DeltaSeconds);
}
