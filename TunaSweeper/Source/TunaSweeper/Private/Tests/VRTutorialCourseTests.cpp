#if WITH_DEV_AUTOMATION_TESTS
#include "Tutorial/VRTutorialDirector.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperLaserSightComponent.h"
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
	auto* Second = World->SpawnActor<ATargetPoint>(FVector(600, 0, 72), FRotator::ZeroRotator);
	First->Tags.Add(TEXT("VRTraining.FirstEnemy"));
	Second->Tags.Add(TEXT("VRTraining.SecondEnemy"));
	auto* Director = World->SpawnActor<AVRTutorialDirector>();
	Director->DispatchBeginPlay();
	TestTrue(TEXT("Training owns the temporary session"), Game->IsCombatTestSession());
	TestFalse(TEXT("Starts unarmed"), Game->IsEquipmentWeaponSlotOccupied(1));
	TestFalse(TEXT("Training starts with empty quick slots"), Game->UsableQuickSlots[0].ItemUid.IsValid());
	Director->Advance(.1f);
	Director->Advance(3.f);
	Director->Advance(3.f);
	Director->Advance(20.f);
	TestEqual(TEXT("Time cannot skip looting"), Director->CurrentCue, 3);
	TestFalse(TEXT("Hatch is gated before training actions"), Director->CanUseHatch());
	Director->MarkAction(9); // An earlier sprint remains credited when its cue arrives.
	Director->MarkAction(10);
	Director->MarkAction(11);
	TestTrue(TEXT("Give training pistol and ammo"), Game->AddItemToFirstAvailableInventorySlot(1001) &&
		Game->AddItemToFirstAvailableInventorySlot(2001, 60));
	Director->Advance(3.f);
	TestEqual(TEXT("Pistol still in backpack cannot complete equip instruction"), Director->CurrentCue, 3);
	FTunaSweeperItemSlotReference Bag{ETunaSweeperItemSlotSource::Inventory, 0};
	FTunaSweeperItemSlotReference GunSlot{ETunaSweeperItemSlotSource::Equipment, 0};
	TestTrue(TEXT("Equip pistol through slot transfer"), Game->MoveItemBetweenSlots(Bag, GunSlot));
	Director->Advance(3.f);
	TestEqual(TEXT("Equipped pistol and reserve unlock reload instruction"), Director->CurrentCue, 4);
	int32 Loaded = 0;
	TestTrue(TEXT("Complete ordinary reload"), Game->TryReloadWeaponSlot(1, 2001, Loaded) && Loaded > 0);
	Director->Advance(3.f);
	auto* FirstRobot = Director->Enemies[0].Get();
	if (!TestNotNull(TEXT("First fight spawns only after reload"), FirstRobot)) return false;
	TestTrue(TEXT("First fight uses the compact model"), FirstRobot->IsA<ACompactVRTutorialRabbitEnemy>());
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
	for (int32 Shot = 0; Shot < 10 && !FirstRobot->IsDead(); ++Shot)
		if (!Shoot(false)) return false;
	if (!TestTrue(TEXT("Real pistol impacts kill the exposed compact training robot"), FirstRobot->IsDead())) return false;
	Director->Advance(3.f);
	TestEqual(TEXT("First kill advances to armor"), Director->CurrentCue, 6);
	Game->AddItemToFirstAvailableInventorySlot(5010);
	Director->Advance(3.f);
	TestEqual(TEXT("Owning first armor is insufficient until equipped"), Director->CurrentCue, 6);
	FTunaSweeperItemSlotReference Target{ETunaSweeperItemSlotSource::Equipment, 4};
	TestTrue(TEXT("Equip first armor"), Game->MoveItemBetweenSlots(Bag, Target));
	Director->Advance(3.f);
	TestEqual(TEXT("Equipped first armor unlocks food instructions"), Director->CurrentCue, 7);
	Director->OnConsumed(3001, ETunaSweeperItemSlotSource::Inventory);
	Director->Advance(3.f);
	TestEqual(TEXT("Eating directly from inventory cannot falsely complete the quick slot"), Director->CurrentCue, 7);
	Game->AddItemToFirstAvailableInventorySlot(3001);
	FTunaSweeperItemSlotReference Quick{ETunaSweeperItemSlotSource::UsableQuickSlot, 0};
	TestTrue(TEXT("Move canned food into a usable quick slot"), Game->MoveItemBetweenSlots(Bag, Quick));
	Director->Advance(3.f);
	TestEqual(TEXT("Ready to consume from quick slot"), Director->CurrentCue, 8);
	TestTrue(TEXT("Ordinary quick slot use completes the food lesson"), Game->TryUseItemInSlot(Quick, Player));
	for (int32 Step = 9; Step <= 12; ++Step)
	{
		Director->Advance(3.f);
		TestEqual(TEXT("Early actions retain one readable radio line each"), Director->CurrentCue, Step);
	}
	auto* SecondRobot = Director->Enemies[1].Get();
	if (!TestNotNull(TEXT("Remote gate unlocks second combat"), SecondRobot)) return false;
	TestEqual(TEXT("Second encounter uses the tall original"), SecondRobot->GetClass(), AVRTutorialRabbitEnemy::StaticClass());
	SecondRobot->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	Director->Advance(3.f);
	Game->AddItemToFirstAvailableInventorySlot(5001);
	Director->Advance(3.f);
	TestEqual(TEXT("Looting improved armor enables the green hatch"), Director->CurrentCue, 14);
	Director->CompleteHatchHold();
	TestEqual(TEXT("A completed hold reaches the final radio"), Director->CurrentCue, 15);
	TestFalse(TEXT("A committed hold cannot retrigger"), Director->CanUseHatch());
	Director->RetryHatch();
	TestTrue(TEXT("A failed return re-arms the hatch"), Director->CanUseHatch());
	Achievements->ReportEnemyKilled(TEXT("enemy.vr_tutorial_rabbit"), AVRTutorialRabbitEnemy::StaticClass());
	TestEqual(TEXT("Practice kills never advance achievements"), Achievements->GetTotalEnemyKills(), KillCount);
	Director->Destroy();
	TestFalse(TEXT("Leaving the facility restores the real slot"), Game->IsCombatTestSession());
	TestEqual(TEXT("Original equipped UID restored"), Game->EquipmentSlots[0].ItemUid, Rifle);
	TestEqual(TEXT("Original magazine restored"), Game->GetWeaponLoadedAmmoCount(1), 7);
	TestTrue(TEXT("Original equipment sort lock restored"), Game->EquipmentSlots[0].bSortLocked);
	TestEqual(TEXT("Original quick-slot UID restored"), Game->UsableQuickSlots[0].ItemUid, Drink);
	TestEqual(TEXT("Training loot is discarded"), Game->CountCarriedItemById(5001), 0);
	return true;
}
#endif
