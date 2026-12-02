#if WITH_DEV_AUTOMATION_TESTS
#include "Tutorial/VRTutorialDirector.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperLaserSightComponent.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Component/TunaSweeperWeaponCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HAL/FileManager.h"
#include "InputActionValue.h"
#include "Interaction/TunaSweeperSlidingDoorActor.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Subsystem/TunaSweeperAchievementSubsystem.h"
#include "Weapon/TunaSweeperProjectile.h"
#include "Weapon/TunaSweeperWeapon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRTutorialCourseTest, "TunaSweeper.Training.CombatAndScavenging",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVRTutorialCourseTest::RunTest(const FString& Parameters)
{
	const FString TestRoot = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense/VRTutorial") / FGuid::NewGuid().ToString();
	if (!TestTrue(TEXT("Use an isolated achievement save"), TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(TestRoot))) return false;
	ON_SCOPE_EXIT
	{
		TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(FString());
		IFileManager::Get().DeleteDirectory(*TestRoot, false, true);
	};
	struct FContextAccess : UGameInstance
	{
		static void Attach(UGameInstance* Instance, FWorldContext* Context)
		{
			auto Member = &FContextAccess::WorldContext;
			Instance->*Member = Context;
		}
	};
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	TStrongObjectPtr<UTunaSweeperGameInstance> Game(NewObject<UTunaSweeperGameInstance>(GEngine));
	FContextAccess::Attach(Game.Get(), &Context);
	Context.OwningGameInstance = Game.Get();
	World->SetGameInstance(Game.Get());
	Game->bInventoryStateInitialized = true;
	Game->bSuppressSaveWritesForTests = true;
	Game->ResetPlayerSlotArrays();
	Game->UGameInstance::Init();
	World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT
	{
		Game->EndCombatTestSession();
		Game->UGameInstance::Shutdown();
		World->SetGameInstance(nullptr);
		Context.OwningGameInstance = nullptr;
		FContextAccess::Attach(Game.Get(), nullptr);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};

	FTunaSweeperItemInstance Original;
	Original.ItemId = 1002;
	Original.LoadedAmmoCount = 7;
	Original.LoadedAmmoItemId = 2002;
	const FGuid Rifle = Game->CreateItemInstanceFromTemplate(Original);
	Game->EquipmentSlots[0].ItemUid = Rifle;
	Game->EquipmentSlots[0].bSortLocked = true;
	Original = {};
	Original.ItemId = 3002;
	const FGuid Drink = Game->CreateItemInstanceFromTemplate(Original);
	Game->UsableQuickSlots[0].ItemUid = Drink;

	auto* Achievements = Game->GetSubsystem<UTunaSweeperAchievementSubsystem>();
	const int64 KillCount = Achievements->GetTotalEnemyKills();
	auto* First = World->SpawnActor<ATargetPoint>(FVector(300, 0, 49), FRotator::ZeroRotator);
	auto* Second = World->SpawnActor<ATargetPoint>(FVector(2600, 550, 72), FRotator::ZeroRotator);
	auto* Gate = World->SpawnActor<ATunaSweeperSlidingDoorActor>(FVector(2600, 0, 0), FRotator::ZeroRotator);
	auto* Food = World->SpawnActor<ATargetPoint>(FVector(1300, 0, 0), FRotator::ZeroRotator);
	Gate->Tags.Add(TEXT("VRTraining.RemoteDoor"));
	Food->Tags.Add(TEXT("VRTraining.FoodCrate"));
	First->Tags.Add(TEXT("VRTraining.FirstEnemy"));
	Second->Tags.Add(TEXT("VRTraining.SecondEnemy"));
	auto* Director = World->SpawnActor<AVRTutorialDirector>();
	Director->DispatchBeginPlay();
	TestTrue(TEXT("Training owns the temporary session"), Game->IsCombatTestSession());
	TestFalse(TEXT("Starts unarmed"), Game->IsEquipmentWeaponSlotOccupied(1));
	TestFalse(TEXT("Training starts with empty quick slots"), Game->UsableQuickSlots[0].ItemUid.IsValid());
	const FVector Entry(-2400, 0, 90);
	auto Visit = [&](FVector Location) { Director->UpdateCourse(Location, 3.f); };
	auto Robot = [&](FName Tag) -> AVRTutorialRabbitEnemy*
	{
		for (TActorIterator<AVRTutorialRabbitEnemy> It(World); It; ++It)
			if (It->ActorHasTag(Tag)) return *It;
		return nullptr;
	};
	const FName FirstTag(TEXT("VRTraining.FirstEnemy.Live"));
	const FName SecondTag(TEXT("VRTraining.SecondEnemy.Live"));
	Visit(Entry);
	Visit(Entry);
	Visit(Entry);
	TestEqual(TEXT("The entry offers pistol looting"), Director->CurrentCue, 3);
	TestTrue(TEXT("Give training pistol and ammo"), Game->AddItemToFirstAvailableInventorySlot(1001) &&
		Game->AddItemToFirstAvailableInventorySlot(2001, 60));
	Visit(Entry);
	TestEqual(TEXT("Pistol still in backpack cannot complete equip instruction"), Director->CurrentCue, 3);
	FTunaSweeperItemSlotReference Bag{ETunaSweeperItemSlotSource::Inventory, 0};
	FTunaSweeperItemSlotReference GunSlot{ETunaSweeperItemSlotSource::Equipment, 0};
	TestTrue(TEXT("Equip pistol through slot transfer"), Game->MoveItemBetweenSlots(Bag, GunSlot));
	Visit(Entry);
	TestEqual(TEXT("Equipped pistol and reserve unlock reload instruction"), Director->CurrentCue, 4);
	int32 Loaded = 0;
	TestTrue(TEXT("Complete ordinary reload"), Game->TryReloadWeaponSlot(1, 2001, Loaded) && Loaded > 0);
	Visit(Entry);
	TestNull(TEXT("Reloading at the starting crate does not spawn a robot"), Robot(FirstTag));
	Visit(First->GetActorLocation());
	auto* FirstRobot = Robot(FirstTag);
	if (!TestNotNull(TEXT("Entering the first corridor spawns the compact robot"), FirstRobot)) return false;
	TestTrue(TEXT("First fight uses the compact model"), FirstRobot->IsA<ACompactVRTutorialRabbitEnemy>());
	TestEqual(TEXT("The compact encounter yields to a walking pawn"),
		FirstRobot->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
	auto* Walker = World->SpawnActor<ATunaSweeperTopDownCharacter>(
		FirstRobot->GetActorLocation() + FVector(0, 60, 25), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("A walker can enter the compact robot's melee range"), Walker)) return false;
	const auto& WalkerVitals = Walker->GetVitalsComponent()->GetVitalsState();
	const float HealthBeforeMelee = WalkerVitals.Health;
	Director->SetCombatPracticePaused(true);
	TestFalse(TEXT("A robot in reach cannot deal melee damage during an input hold"), FirstRobot->AttackTarget(Walker));
	TestEqual(TEXT("The walker's health is unchanged during the hold"), WalkerVitals.Health, HealthBeforeMelee);
	Director->SetCombatPracticePaused(false);
	TestTrue(TEXT("The yielding robot's melee attack still damages the walker"),
		FirstRobot->AttackTarget(Walker) && WalkerVitals.Health < HealthBeforeMelee);
	Walker->Destroy();
	auto* Player = World->SpawnActor<ATunaSweeperTopDownCharacter>(FVector(-180, 0, 88), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("Select the loaded training pistol"), Player->SelectWeaponSlot(1))) return false;
	auto* Pistol = Player->EquippedWeapon.Get();
	if (!TestNotNull(TEXT("Player holds authored pistol"), Pistol)) return false;
	const FVector Body = FirstRobot->GetActorLocation();
	const FVector Camera = Body + FVector(-360, 0, 620);
	const FVector CameraRay = (Body - Camera).GetSafeNormal();
	const FVector PlaneAim = Camera + CameraRay * ((Player->GetWeaponAimPlaneZ() - Camera.Z) / CameraRay.Z);
	FHitResult Cursor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TrainingPistolCursor), true, Player);
	const bool bHitRobot = World->LineTraceSingleByChannel(Cursor, Camera, Camera + CameraRay * 1500, ECC_Visibility, Query) &&
		Cursor.GetActor() == FirstRobot;
	TestTrue(TEXT("A cursor ray over the compact chassis selects its real collision"), bHitRobot);
	if (bHitRobot) Player->SetAimWorldHit(PlaneAim, Cursor);
	else Player->SetAimWorldPoint(PlaneAim);
	Player->BeginAim(FInputActionValue(true));

	// Advance only the projectile's real swept movement. The targeting fixture keeps both characters stationary.
	auto Shoot = [&](bool bObstructed)
	{
		World->Tick(LEVELTICK_TimeOnly, .5f);
		Pistol->GetCombatComponent()->TickComponent(.5f, LEVELTICK_All, nullptr);
		const int32 AmmoBefore = Game->GetWeaponLoadedAmmoCount(1);
		Player->FireWeapon();
		if (!TestEqual(TEXT("Firing consumes a loaded pistol round"), Game->GetWeaponLoadedAmmoCount(1), AmmoBefore - 1)) return false;
		for (TActorIterator<ATunaSweeperProjectile> It(World); It; ++It)
		{
			auto* Shot = *It;
			if (Shot->GetOwner() != Pistol || Shot->IsActorBeingDestroyed()) continue;
			auto* Movement = Shot->FindComponentByClass<UProjectileMovementComponent>();
			auto* Sphere = CastChecked<USphereComponent>(Shot->GetRootComponent());
			if (!Movement->HasBeenInitialized()) Movement->InitializeComponent();
			if (!Shot->HasActorBegunPlay()) Shot->DispatchBeginPlay();
			AddInfo(FString::Printf(TEXT("Pistol muzzle Z %.1f, bullet radius %.1f, compact capsule top %.1f, shot pitch %.1f"),
				Shot->GetActorLocation().Z, Sphere->GetScaledSphereRadius(), Body.Z + FirstRobot->GetSimpleCollisionHalfHeight(),
				Movement->Velocity.Rotation().Pitch));
			FEditorScriptExecutionGuard Guard;
			for (int32 Frame = 0; Frame < 48 && IsValid(Shot) && Movement->UpdatedComponent; ++Frame)
				Movement->TickComponent(1.f / 120.f, LEVELTICK_All, nullptr);
			if (bObstructed) TestTrue(TEXT("A solid barrier stops the moving projectile"), !IsValid(Shot) || !Movement->UpdatedComponent);
			if (IsValid(Shot)) Shot->Destroy();
			return true;
		}
		AddError(TEXT("The training pistol did not spawn its projectile"));
		return false;
	};
	auto* Cover = World->SpawnActor<AActor>();
	auto* Barrier = NewObject<UBoxComponent>(Cover);
	Cover->SetRootComponent(Barrier);
	Barrier->InitBoxExtent(FVector(12, 120, 110));
	Barrier->SetCollisionProfileName(TEXT("BlockAll"));
	Barrier->RegisterComponent();
	Cover->SetActorLocation(FVector(95, 0, 110));
	const auto* Laser = Pistol->FindComponentByClass<UTunaSweeperLaserSightComponent>();
	auto LaserEnd = [&]()
	{
		Pistol->UpdateLaserSightBeam(Player->GetAimDirection(), Player->AimWorldPoint, true, Player->AimIntentActor.Get());
		return Laser->GetBeamEnd();
	};
	TestTrue(TEXT("The laser terminates at cover in front of the robot"), Barrier->Bounds.GetBox().ExpandBy(.5).IsInside(LaserEnd()));
	const float HealthBehindCover = FirstRobot->GetHealth();
	if (!Shoot(true)) return false;
	TestEqual(TEXT("Solid cover between pistol and visible robot intercepts the shot"), FirstRobot->GetHealth(), HealthBehindCover);
	Cover->Destroy();
	TestTrue(TEXT("The unobstructed laser terminates on the compact robot"), FVector::Distance(LaserEnd(), Body) <= FirstRobot->GetSimpleCollisionHalfHeight() + 1);
	Director->SetCombatPracticePaused(true);
	if (!Shoot(false)) return false;
	TestTrue(TEXT("A frozen training robot still takes damage from the player's projectile"), FirstRobot->GetHealth() < HealthBehindCover);
	Director->SetCombatPracticePaused(false);
	for (int32 Shot = 0; Shot < 10 && !FirstRobot->IsDead(); ++Shot)
		if (!Shoot(false)) return false;
	if (!TestTrue(TEXT("Real pistol impacts kill the exposed compact training robot"), FirstRobot->IsDead())) return false;
	Visit(First->GetActorLocation());
	TestEqual(TEXT("First kill advances to armor"), Director->CurrentCue, 6);
	TestNull(TEXT("Revisiting a defeated encounter does not spawn it again"), Robot(FirstTag));
	Visit(Food->GetActorLocation());
	TestEqual(TEXT("Leaving the jacket behind still offers food"), Director->CurrentCue, 7);
	Game->AddItemToFirstAvailableInventorySlot(3001, 2);
	TestTrue(TEXT("Eat the can directly from the bag"), Game->TryUseItemInSlot(Bag, Player));
	Director->UpdateCourse(Food->GetActorLocation(), 5.f);
	TestEqual(TEXT("A spare can still offers drag practice"), Director->GetCurrentRadioKey(), FName(TEXT("ui.training.food.drag_radio")));
	TestTrue(TEXT("Direct use also works for the last can"), Game->TryUseItemInSlot(Bag, Player));
	Visit(Food->GetActorLocation());
	TestEqual(TEXT("Eating the last can never blocks the course"), Director->CurrentCue, 9);
	const FVector BeforeGate = Gate->GetActorLocation() - FVector(0, 50, 0);
	Visit(BeforeGate);
	TestEqual(TEXT("A closed powered door directs the player to the panel"), Director->CurrentCue, 11);
	Director->OpenRemoteDoor();
	Visit(BeforeGate);
	TestTrue(TEXT("Opening the door retires the panel instruction"), Director->GetCurrentRadioKey().IsNone());
	TestNull(TEXT("The second robot waits until the player crosses the gate"), Robot(SecondTag));
	Gate->SetDoorOpen(true, true);
	Visit(Gate->GetActorLocation() + FVector(300, 100, 0));
	TestNull(TEXT("The panel side room does not count as crossing the doorway"), Robot(SecondTag));
	Visit(Second->GetActorLocation());
	auto* SecondRobot = Robot(SecondTag);
	if (!TestNotNull(TEXT("Crossing the gate starts the second encounter"), SecondRobot)) return false;
	TestEqual(TEXT("Second encounter uses the tall original"), SecondRobot->GetClass(), AVRTutorialRabbitEnemy::StaticClass());
	TestEqual(TEXT("The tall encounter also yields to a walking pawn"),
		SecondRobot->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
	SecondRobot->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	Visit(Second->GetActorLocation());
	TestEqual(TEXT("The second drop is suggested after a kill"), Director->CurrentCue, 13);
	Director->CompleteHatchHold();
	TestEqual(TEXT("Extraction supersedes the optional armor hint"), Director->CurrentCue, 15);
	Visit(First->GetActorLocation());
	TestEqual(TEXT("Final radio survives late ticks"), Director->CurrentCue, 15);
	Director->RetryHatch();
	TestEqual(TEXT("A failed return restores extraction guidance"), Director->CurrentCue, 14);
	Achievements->ReportEnemyKilled(TEXT("enemy.vr_tutorial_rabbit"), AVRTutorialRabbitEnemy::StaticClass());
	TestEqual(TEXT("Practice kills never advance achievements"), Achievements->GetTotalEnemyKills(), KillCount);
	Director->Destroy();
	TestFalse(TEXT("Leaving the facility restores the real slot"), Game->IsCombatTestSession());
	TestEqual(TEXT("Original equipped UID restored"), Game->EquipmentSlots[0].ItemUid, Rifle);
	TestEqual(TEXT("Original magazine restored"), Game->GetWeaponLoadedAmmoCount(1), 7);
	TestTrue(TEXT("Original equipment sort lock restored"), Game->EquipmentSlots[0].bSortLocked);
	TestEqual(TEXT("Original quick-slot UID restored"), Game->UsableQuickSlots[0].ItemUid, Drink);
	TestEqual(TEXT("Training loot is discarded"), Game->CountCarriedItemById(5001), 0);

	auto MakeItem = [&](int32 Id, int32 Quantity = 1)
	{
		FTunaSweeperItemInstance Item;
		Item.ItemId = Id;
		Item.Quantity = Quantity;
		return Game->CreateItemInstanceFromTemplate(Item);
	};
	Game->EquipmentSlots[0].Clear();
	Game->UsableQuickSlots[0].Clear();
	Game->StorageSlots.SetNum(1);
	Game->StorageSlots[0].ItemUid = Rifle;
	Game->RaidStorageSlots.SetNum(1);
	Game->RaidStorageSlots[0].ItemUid = Drink;
	Game->bRaidStorageInitialized = true;
	for (auto* Slots : {&Game->PlayerInventorySlots, &Game->EquipmentSlots, &Game->AuxiliaryBagSlots, &Game->UsableQuickSlots})
	{
		if (Slots->IsEmpty()) Slots->SetNum(1);
		(*Slots)[0].ItemUid = MakeItem(3001);
		const FGuid ExistingUid = (*Slots)[0].ItemUid;
		Game->BeginCombatTestSession(true);
		Game->PlayerInventorySlots[0].ItemUid = MakeItem(2001);
		Game->EndCombatTestSession(true);
		TestFalse(TEXT("An occupied original slot vetoes the whole transfer"), Game->PendingVRTutorialLoadout.IsValid());
		TestEqual(TEXT("The occupied original slot survives extraction"), (*Slots)[0].ItemUid, ExistingUid);
		(*Slots)[0].Clear();
	}

	Game->BeginCombatTestSession(true);
	Game->PlayerInventorySlots[0].ItemUid = MakeItem(2001);
	Game->EndCombatTestSession();
	TestFalse(TEXT("Abandoning an empty-entry run never stages loot"), Game->PendingVRTutorialLoadout.IsValid());
	Game->BeginCombatTestSession(true);
	Game->PlayerInventorySlots[0].ItemUid = MakeItem(2001);
	Game->EndCombatTestSession(true);
	Game->ResolveVRTutorialArrival(TEXT("TitleMap"));
	Game->ResolveVRTutorialArrival(TEXT("BunkerMap"));
	TestTrue(TEXT("A different destination discards the transfer permanently"), Game->PlayerInventorySlots[0].IsEmpty());

	Game->BeginCombatTestSession(true);
	const FGuid PistolUid = MakeItem(1001);
	const FGuid AttachmentUid = MakeItem(3002);
	auto& TrainingGun = Game->ItemInstancesByUid.FindChecked(PistolUid);
	TrainingGun.AttachmentSlots.Add(TEXT("TestAttachment"), AttachmentUid);
	TrainingGun.LoadedAmmoItemId = 2001;
	TrainingGun.LoadedAmmoCount = 4;
	Game->EquipmentSlots[0].ItemUid = PistolUid;
	const FGuid ReserveUid = MakeItem(2001, 19);
	Game->PlayerInventorySlots[0].ItemUid = ReserveUid;
	const FGuid QuickUid = MakeItem(3001);
	Game->UsableQuickSlots[0].ItemUid = QuickUid;
	const FGuid AuxiliaryUid = MakeItem(3002);
	if (Game->AuxiliaryBagSlots.IsEmpty()) Game->AuxiliaryBagSlots.SetNum(1);
	Game->AuxiliaryBagSlots[0].ItemUid = AuxiliaryUid;
	const FGuid Uncollected = MakeItem(5001);
	Game->EndCombatTestSession(true);
	TestTrue(TEXT("Awaiting arrival leaves the real backpack empty"), Game->PlayerInventorySlots[0].IsEmpty());
	Game->ResolveVRTutorialArrival(TEXT("BunkerMap"));
	TestTrue(TEXT("A failed save leaves the imported inventory pending"), Game->bPendingBunkerItemStateSave);
	Game->bSuppressSaveWritesForTests = false;
	if (!TestTrue(TEXT("Retry saves the imported loadout to the isolated slot"), Game->FlushPendingBunkerItemStateSave())) return false;
	if (!TestTrue(TEXT("The extracted loadout reloads from disk"), Game->LoadGameState())) return false;
	TestEqual(TEXT("Equipped weapon identity survives reload"), Game->EquipmentSlots[0].ItemUid, PistolUid);
	TestEqual(TEXT("Remaining magazine survives reload"), Game->GetWeaponLoadedAmmoCount(1), 4);
	TestEqual(TEXT("Reserve stack identity survives reload"), Game->PlayerInventorySlots[0].ItemUid, ReserveUid);
	TestEqual(TEXT("Remaining reserve quantity survives reload"), Game->CountCarriedItemById(2001), 19);
	TestEqual(TEXT("Quick-slot item survives reload"), Game->UsableQuickSlots[0].ItemUid, QuickUid);
	TestTrue(TEXT("Auxiliary bag item survives reload"), Game->AuxiliaryBagSlots.IsValidIndex(0) &&
		Game->AuxiliaryBagSlots[0].ItemUid == AuxiliaryUid);
	const auto* ReloadedGun = Game->ItemInstancesByUid.Find(PistolUid);
	TestTrue(TEXT("The attachment reference and its item survive reload"), ReloadedGun &&
		ReloadedGun->AttachmentSlots.FindRef(TEXT("TestAttachment")) == AttachmentUid && Game->ItemInstancesByUid.Contains(AttachmentUid));
	TestFalse(TEXT("Uncollected item instances stay in the facility"), Game->ItemInstancesByUid.Contains(Uncollected));
	TestEqual(TEXT("Stored base item survives extraction and reload"), Game->StorageSlots[0].ItemUid, Rifle);
	TestEqual(TEXT("Stored raid item survives extraction and reload"), Game->RaidStorageSlots[0].ItemUid, Drink);
	Game->BeginCombatTestSession();
	Game->InvalidateVRTutorialLoadoutForSlotSelection();
	TestTrue(TEXT("VR slot invalidation preserves the combat lab save guard"), Game->IsCombatTestSession());
	Game->EndCombatTestSession();
	TestEqual(TEXT("The combat lab still restores the original weapon"), Game->EquipmentSlots[0].ItemUid, PistolUid);
	return true;
}
#endif
