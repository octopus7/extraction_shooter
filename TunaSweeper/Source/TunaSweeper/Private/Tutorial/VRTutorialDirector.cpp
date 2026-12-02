#include "Tutorial/VRTutorialDirector.h"

#include "AI/VRTutorialRabbitEnemy.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Interaction/TunaSweeperDoorActor.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Interaction/TunaSweeperSlidingDoorActor.h"
#include "Interaction/TutorialEntryKiosk.h"
#include "Tutorial/VRTutorialDoorPanel.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float RadioReadSeconds = 2.6f;
	constexpr float BagUseExplanationSeconds = 4.5f;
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
		if (It->ActorHasTag(TEXT("VRTraining.RemotePanel"))) RemotePanel = Cast<AVRTutorialDoorPanel>(*It);
		if (It->ActorHasTag(TEXT("VRTraining.FoodCrate"))) FoodCrate = *It;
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
	SetCombatPracticePaused(false);
	if (bOwnsSession && Game.IsValid())
	{
		Game->OnInventoryStateChanged.RemoveAll(this);
		Game->OnConsumableUsed.RemoveAll(this);
		Game->EndCombatTestSession(bHatchReturnRequested && Reason == EEndPlayReason::LevelTransition);
	}
	Super::EndPlay(Reason);
}

FName AVRTutorialDirector::GetCurrentRadioKey() const
{
	if (!CombatPracticeRadio.IsNone()) return CombatPracticeRadio;
	if (bPlayingDragRadio) return TEXT("ui.training.food.drag_radio");
	return CurrentCue > 0 ? FName(*FString::Printf(TEXT("ui.training.radio.%02d"), CurrentCue)) : NAME_None;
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
	bool bEquipped = false;
	for (const auto& Slot : Game->GetEquipmentSlots())
	{
		FTunaSweeperItemInstance Item;
		if (Game->TryGetItemInstance(Slot.ItemUid, Item) && Item.ItemId == Pistol)
		{
			bEquipped = true;
			Loaded += Item.LoadedAmmoCount;
		}
	}
	bPistolLoaded = Loaded > 0;
	bEquippedWithAmmo = bEquipped && (Reserve > 0 || bPistolLoaded);
	bHasReloaded |= bPistolLoaded;
	bNeedsAmmo = bHasReloaded && bEquipped && !bEquippedWithAmmo;
	bJacketEquipped = Contains(Game->GetEquipmentSlots(), Jacket);
	bFoodInBag = Contains(Game->GetInventorySlots(), CannedFood) || Contains(Game->GetAuxiliaryBagSlots(), CannedFood);
	bFoodInQuickSlot = Contains(Game->GetUsableQuickSlots(), CannedFood);
	bHasVest = Game->CountCarriedItemById(Vest) > 0;
}

void AVRTutorialDirector::OnConsumed(int32 ItemId, ETunaSweeperItemSlotSource Source)
{
	if (ItemId == CannedFood)
	{
		bAteFood = true;
		bUsedFoodQuickSlot |= Source == ETunaSweeperItemSlotSource::UsableQuickSlot;
	}
}

void AVRTutorialDirector::SpawnEncounter(int32 Index)
{
	AActor* Marker = EnemyMarkers[Index].Get();
	if (Encounters[Index] != EEncounter::Waiting || !Marker) return;
	const FTransform Pose = Marker->GetActorTransform();
	UClass* Class = Index == 0 ? ACompactVRTutorialRabbitEnemy::StaticClass() : AVRTutorialRabbitEnemy::StaticClass();
	auto* Enemy = GetWorld()->SpawnActorDeferred<AVRTutorialRabbitEnemy>(Class, Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Enemy) return;
	// A pursuing training target can occupy the only way back from the switchboard.
	Enemy->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Enemy->ConfigureTrainingEncounter(Index == 0 ? 8053 : 8056);
	Enemy->Tags.Add(EnemyActorTags[Index]);
	Encounters[Index] = EEncounter::Active;
	Enemy->OnDestroyed.AddDynamic(this, &ThisClass::OnEnemyDestroyed);
	Enemy->FinishSpawning(Pose);
	TrainingEnemies[Index] = Enemy;
	Enemy->SetTrainingPaused(bCombatPracticePaused);
}

void AVRTutorialDirector::SetCombatPracticePaused(bool bPaused)
{
	if (bPaused == bCombatPracticePaused) return;
	bCombatPracticePaused = bPaused;
	for (const auto& Target : TrainingEnemies)
		if (auto* Enemy = Target.Get()) Enemy->SetTrainingPaused(bPaused);
}

bool AVRTutorialDirector::IsEncounterActive(int32 CueNumber) const
{
	const int32 Index = CueNumber == 5 ? 0 : CueNumber == 12 ? 1 : INDEX_NONE;
	const auto* Target = Index != INDEX_NONE ? TrainingEnemies[Index].Get() : nullptr;
	return Target && !Target->IsDead();
}

void AVRTutorialDirector::SetCombatPracticeRadio(EVRTutorialInputKind Kind, bool bChosen)
{
	FName Next;
	if ((CurrentCue == 5 || CurrentCue == 12) && (bChosen || TimeOnCue >= RadioReadSeconds))
	{
		if (Kind == EVRTutorialInputKind::HipFire) Next = TEXT("ui.training.combat.hip_radio");
		else if (Kind == EVRTutorialInputKind::Aim || Kind == EVRTutorialInputKind::Fire) Next = TEXT("ui.training.combat.aim_radio");
	}
	if (Next == CombatPracticeRadio) return;
	CombatPracticeRadio = Next;
	OnRadioMessage.Broadcast(GetCurrentRadioKey());
}

void AVRTutorialDirector::OnEnemyDestroyed(AActor* Actor)
{
	const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(Actor);
	if (!Enemy || !Enemy->IsDead()) return;
	for (int32 Index = 0; Index < 2; ++Index)
		if (Actor->ActorHasTag(EnemyActorTags[Index])) Encounters[Index] = EEncounter::Defeated;
}

bool AVRTutorialDirector::OpenRemoteDoor()
{
	if (!RemoteDoor.IsValid()) return false;
	RemoteDoor->SetDoorOpen(true);
	return true;
}

UTunaSweeperInteractableComponent* AVRTutorialDirector::GetTrainingDoorInteraction() const
{
	if (CurrentCue == 10 && ManualDoor.IsValid() && !ManualDoor->HasOpenedDuringPlay())
		return ManualDoor->GetInteractableComponent();
	if (CurrentCue == 11 && RemotePanel.IsValid() && RemoteDoor.IsValid() &&
		RemoteDoor->GetDoorState() == ETunaSweeperSlidingDoorState::Closed)
		return RemotePanel->GetInteractableComponent();
	return nullptr;
}

void AVRTutorialDirector::CompleteHatchHold()
{
	Area = EArea::Exit;
	Cue(15);
}

void AVRTutorialDirector::RetryHatch()
{
	bHatchReturnRequested = false;
	if (CurrentCue == 15) Cue(14);
}

void AVRTutorialDirector::Cue(int32 Number)
{
	if (Number == CurrentCue) return;
	CombatPracticeRadio = NAME_None;
	bPlayingDragRadio = false;
	CurrentCue = Number;
	if (Number > 0) LastSpokenCue = Number;
	TimeOnCue = 0.f;
	OnRadioMessage.Broadcast(GetCurrentRadioKey());
}

int32 AVRTutorialDirector::SuggestedRadio() const
{
	switch (Area)
	{
	case EArea::Entry:
		if (bEquippedWithAmmo) return bPistolLoaded && LastSpokenCue != 4 ? 0 : 4;
		return FMath::Min(LastSpokenCue + 1, 3);
	case EArea::FirstEncounter:
		if (Encounters[0] == EEncounter::Active) return 5;
		if (Encounters[0] == EEncounter::Defeated && !bJacketEquipped) return 6;
		return 0;
	case EArea::FoodCrate:
		if (bUsedFoodQuickSlot || (bAteFood && !bFoodInBag && !bFoodInQuickSlot)) return 9;
		return bFoodInQuickSlot ? 8 : 7;
	case EArea::Hallway:
		return 9;
	case EArea::ManualDoor:
		return ManualDoor.IsValid() && !ManualDoor->HasOpenedDuringPlay() ? 10 : 0;
	case EArea::PoweredDoor:
		if (RemoteDoor.IsValid() && RemoteDoor->GetDoorState() == ETunaSweeperSlidingDoorState::Closed) return 11;
		return 0;
	case EArea::SecondEncounter:
		if (Encounters[1] == EEncounter::Active) return 12;
		if (Encounters[1] == EEncounter::Defeated) return bHasVest ? 14 : 13;
		return 0;
	case EArea::Exit:
		return 14;
	}
	return 0;
}

void AVRTutorialDirector::UpdateCourse(const FVector& PlayerLocation, float DeltaSeconds)
{
	if (CurrentCue == 15) return;
	auto Near = [&PlayerLocation](const AActor* Actor, float Radius)
	{
		return Actor && FVector::DistSquared2D(Actor->GetActorLocation(), PlayerLocation) <= FMath::Square(Radius);
	};

	EArea Nearby = EArea::Entry;
	if (Near(EnemyMarkers[0].Get(), 650.f))
	{
		SpawnEncounter(0);
		Nearby = EArea::FirstEncounter;
	}
	if (Near(FoodCrate.Get(), 225.f)) Nearby = EArea::FoodCrate;
	if (Near(ManualDoor.Get(), 675.f)) Nearby = EArea::Hallway;
	if (Near(ManualDoor.Get(), 325.f)) Nearby = EArea::ManualDoor;
	if (Near(RemoteDoor.Get(), 500.f) || Near(RemotePanel.Get(), 300.f)) Nearby = EArea::PoweredDoor;
	if (RemoteDoor.IsValid() && RemoteDoor->GetOpenAlpha() > 0.f && Near(EnemyMarkers[1].Get(), 650.f))
	{
		// The panel is in a side room. Crossing the door's plane there does not enter the four-metre corridor.
		const FTransform& Door = RemoteDoor->GetActorTransform();
		const FVector LocalPlayer = Door.InverseTransformPositionNoScale(PlayerLocation);
		const FVector LocalMarker = Door.InverseTransformPositionNoScale(EnemyMarkers[1]->GetActorLocation());
		if (FMath::Abs(LocalPlayer.X) <= 200.f && LocalPlayer.Y * LocalMarker.Y > 0.)
		{
			SpawnEncounter(1);
			Nearby = EArea::SecondEncounter;
		}
	}
	if (Hatch.IsValid() && Near(Hatch.Get(), Hatch->GetExtractionRadius() + 450.f)) Nearby = EArea::Exit;

	TimeOnCue += DeltaSeconds;
	const bool bEnteredNewArea = Nearby > Area;
	if (bEnteredNewArea) Area = Nearby;
	const int32 Suggested = Nearby < Area ? 0 : SuggestedRadio();
	if (!Suggested || Suggested < LastSpokenCue)
	{
		Cue(0);
	}
	else if (CurrentCue == 0 || (Suggested > LastSpokenCue && (bEnteredNewArea || TimeOnCue >= RadioReadSeconds)))
	{
		Cue(Suggested);
	}
	else if (CurrentCue == 7 && Suggested == 7 && bFoodInBag && !bPlayingDragRadio && TimeOnCue >= BagUseExplanationSeconds)
	{
		bPlayingDragRadio = true;
		TimeOnCue = 0.f;
		OnRadioMessage.Broadcast(GetCurrentRadioKey());
	}
}

void AVRTutorialDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!bOwnsSession || !Player || Player->IsDead()) return;
	if (!bInitializedVitals)
	{
		if (auto* Vitals = Player->FindComponentByClass<UTunaSweeperVitalsComponent>())
		{
			FTunaSweeperVitalsState State = Vitals->GetVitalsState();
			State.Food = 0.6f * State.MaxFood;
			Vitals->SetVitalsState(State);
			bInitializedVitals = true;
		}
	}
	UpdateCourse(Player->GetActorLocation(), DeltaSeconds);
	if (bNeedsAmmo && Area <= EArea::SecondEncounter)
		bNeedsAmmo = !Game->AddItemToFirstAvailableInventorySlot(PistolAmmo, 12);
}
