#if WITH_DEV_AUTOMATION_TESTS

#include "AI/ForestDroneSmokePuff.h"
#include "AI/TunaSweeperEnemyCharacter.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "Components/BoxComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Effect/TunaSweeperLocalExplosionEffectActor.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystemComponent.h"
#include "ProceduralMeshComponent.h"
#include "Weapon/TunaSweeperProjectile.h"
#include "Weapon/TunaSweeperWeapon.h"

namespace ForestDroneTest
{
	void CheckDischargeBranches(FAutomationTestBase& Test, const FProcMeshSection& Section)
	{
		TMap<FVector, int32> ParentKnots;
		double PreviousAlong = -1.0;
		int32 Depth = 1, SecondaryCount = 0, TertiaryCount = 0;
		FVector Root = FVector::ZeroVector;
		double ShortestFork = DBL_MAX, LongestFork = 0.0;
		bool bPaleCore = false, bSoftCorona = false;
		for (const FProcMeshVertex& Vertex : Section.ProcVertexBuffer)
		{
			const FColor Color = Vertex.Color;
			bPaleCore |= Color.R > 90 && Color.G > 165 && Color.B == 255 && Color.A > 200;
			bSoftCorona |= Color.R < 15 && Color.B > 200 && Color.A > 0 && Color.A < 30;
			// The center of each glow strip follows the actual stroke; U is distance along it.
			if (Vertex.UV0.Y != .5) continue;
			const double Along = Vertex.UV0.X;
			if (PreviousAlong < 0 || Along < PreviousAlong)
			{
				Root = Vertex.Position;
				Depth = ParentKnots.FindRef(Root) + 1;
				SecondaryCount += Depth == 2;
				TertiaryCount += Depth == 3;
			}
			else if (Along > 0 && Along < 1)
			{
				ParentKnots.Add(Vertex.Position, Depth);
			}
			else if (Along == 1 && PreviousAlong < 1 && Depth == 2)
			{
				const double Length = FVector::Dist(Root, Vertex.Position);
				ShortestFork = FMath::Min(ShortestFork, Length);
				LongestFork = FMath::Max(LongestFork, Length);
			}
			PreviousAlong = Along;
		}
		Test.TestTrue(TEXT("Secondary arcs split directly from live channels and tertiary filaments split from those arcs"),
			SecondaryCount >= 12 && TertiaryCount >= 18);
		Test.TestTrue(TEXT("The forks have visibly varied lengths"), LongestFork > ShortestFork * 1.4);
		Test.TestTrue(TEXT("Each strike includes a pale plasma core and a low-opacity blue corona"), bPaleCore && bSoftCorona);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FForestDroneCombatTest, "TunaSweeper.Enemy.ForestDrone.FlightAndPulse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FForestDroneCombatTest::RunTest(const FString& Parameters)
{
	UClass* DroneClass = FindObject<UClass>(nullptr, TEXT("/Script/TunaSweeper.ForestDroneEnemy"));
	if (!TestNotNull(TEXT("Raid profile resolves its native drone class"), DroneClass)) return false;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->GetWorldSettings()->NotifyBeginPlay();
	World->BeginPlay();
	ON_SCOPE_EXIT
	{
		World->EndPlay(EEndPlayReason::Quit);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};
	auto SpawnEnemy = [World](UClass* Class, FVector Location, uint8 Faction)
	{
		const FTransform Transform(Location);
		auto* Enemy = World->SpawnActorDeferred<ATunaSweeperEnemyCharacter>(
			Class, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
		Enemy->GetFactionComponent()->SetFactionId(Faction);
		Enemy->FinishSpawning(Transform);
		return Enemy;
	};
	auto MakeObstacle = [World](FVector Center, FVector Extent)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Actor);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetWorldLocation(Center);
		Box->RegisterComponent();
		return Actor;
	};
	auto FindBolt = [World](AActor* Owner) -> ATunaSweeperProjectile*
	{
		for (TActorIterator<ATunaSweeperProjectile> It(World); It; ++It)
			if (It->GetOwner() == Owner) return *It;
		return nullptr;
	};
	auto FlyBolt = [this](ATunaSweeperProjectile* Bolt)
	{
		auto* Movement = Bolt->FindComponentByClass<UProjectileMovementComponent>();
		const FVector Start = Bolt->GetActorLocation();
		const FVector LaunchVelocity = Movement->Velocity;
		TestTrue(TEXT("Projectile movement activates through the normal actor lifecycle"), Movement->IsActive());
		for (int32 Frame = 0; Frame < 180 && IsValid(Bolt) && Movement->UpdatedComponent; ++Frame)
			Movement->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
		if (IsValid(Bolt))
			AddInfo(FString::Printf(TEXT("Remaining projectile %s launched at %s with velocity %s; finished at %s"),
				*GetNameSafe(Bolt), *Start.ToString(), *LaunchVelocity.ToString(), *Bolt->GetActorLocation().ToString()));
	};

	MakeObstacle(FVector(0, 0, -50), FVector(2000, 2000, 50));
	auto* Drone = SpawnEnemy(DroneClass, FVector(0, 0, 210), 10);
	auto* Friend = SpawnEnemy(ATunaSweeperEnemyCharacter::StaticClass(), FVector(600, -500, 88), 10);
	auto* Target = SpawnEnemy(ATunaSweeperEnemyCharacter::StaticClass(), FVector(800, 0, 88), 1);
	TestEqual(TEXT("Drone flies independently of a ground navigation path"),
		Drone->GetCharacterMovement()->MovementMode.GetValue(), MOVE_Flying);
	TestFalse(TEXT("Friendly cannot trigger a shot"), Drone->FireProjectileAt(Friend));
	Target->SetActorLocation(FVector(5000, 0, 88));
	TestFalse(TEXT("Out-of-range hostile cannot trigger a shot"), Drone->FireProjectileAt(Target));
	Target->SetActorLocation(FVector(800, 0, 88));
	AActor* Wall = MakeObstacle(FVector(400, 0, 170), FVector(15, 120, 170));
	TestFalse(TEXT("No shot through a blocking surface"), Drone->FireProjectileAt(Target));
	Wall->SetActorEnableCollision(false);
	const float InitialHealth = Target->GetHealth();
	TestTrue(TEXT("Clear hostile in front triggers a shot"), Drone->FireProjectileAt(Target));
	TestEqual(TEXT("Shot does not deal hitscan damage"), Target->GetHealth(), InitialHealth);
	TestFalse(TEXT("Weapon cannot fire twice in the same instant"), Drone->FireProjectileAt(Target));
	auto* FirstBolt = FindBolt(Drone);
	if (!TestNotNull(TEXT("The shot has a traveling projectile"), FirstBolt)) return false;
	Wall->SetActorEnableCollision(true);
	FlyBolt(FirstBolt);
	TestFalse(TEXT("A surface entering the shot's path consumes the bolt"), IsValid(FirstBolt));
	TestEqual(TEXT("The wall shields the target"), Target->GetHealth(), InitialHealth);

	auto* SecondDrone = SpawnEnemy(DroneClass, FVector(0, 500, 210), 10);
	Target->SetActorLocation(FVector(800, 500, 88));
	TestTrue(TEXT("Second drone fires toward the lower target"), SecondDrone->FireProjectileAt(Target));
	auto* SecondBolt = FindBolt(SecondDrone);
	if (!TestNotNull(TEXT("Unobstructed shot spawned"), SecondBolt)) return false;
	FlyBolt(SecondBolt);
	TestTrue(TEXT("The traveling bolt damages a hostile on impact"), Target->GetHealth() < InitialHealth);
	TestFalse(TEXT("The hostile consumes the bolt"), IsValid(SecondBolt));

	// The normal weapon aim plane is below the drone. A real cursor hit must elevate the shot.
	const FVector Chassis = SecondDrone->GetActorLocation();
	FHitResult Cursor;
	if (!TestTrue(TEXT("The flying chassis receives the cursor trace"),
		World->LineTraceSingleByChannel(Cursor, Chassis + FVector(0, 0, 300), Chassis - FVector(0, 0, 100),
			ECC_Visibility) && Cursor.GetActor() == SecondDrone)) return false;
	auto* Gun = World->SpawnActor<ATunaSweeperWeapon>(FVector(-500, 500, 80), FRotator::ZeroRotator);
	const FVector PlaneAim(Chassis.X, Chassis.Y, 80);
	TestTrue(TEXT("A firearm can target a hovering drone"), Gun->FireWithAimIntent(
		FVector::ForwardVector, Target, NAME_None, NAME_None, NAME_None, 1.f, 0, 0.f, PlaneAim, true,
		SecondDrone, Cursor.GetComponent(), Cursor.ImpactPoint, true));
	auto* ReturnShot = FindBolt(Gun);
	if (!TestNotNull(TEXT("The firearm spawned its projectile"), ReturnShot)) return false;
	const float DroneHealth = SecondDrone->GetHealth();
	FlyBolt(ReturnShot);
	TestTrue(TEXT("The return shot reaches and damages the airborne chassis"), SecondDrone->GetHealth() < DroneHealth);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FForestDroneCrashTest, "TunaSweeper.Enemy.ForestDrone.GroundImpact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FForestDroneCrashTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->GetWorldSettings()->NotifyBeginPlay();
	World->BeginPlay();
	ON_SCOPE_EXIT
	{
		World->EndPlay(EEndPlayReason::Quit);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};
	auto AddSurface = [World](FVector Center, FVector Extent)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Surface = NewObject<UBoxComponent>(Actor);
		Actor->SetRootComponent(Surface);
		Surface->InitBoxExtent(Extent);
		Surface->SetCollisionProfileName(TEXT("BlockAll"));
		Surface->RegisterComponent();
		Actor->SetActorLocation(Center);
	};
	AddSurface(FVector(0, 0, 380), FVector(1500, 1500, 40)); // floor at Z=420
	AddSurface(FVector(116, 0, 650), FVector(12, 500, 230));
	auto* Class = FindObject<UClass>(nullptr, TEXT("/Script/TunaSweeper.ForestDroneEnemy"));
	if (!TestNotNull(TEXT("Drone class"), Class)) return false;
	auto* Drone = World->SpawnActor<ATunaSweeperEnemyCharacter>(Class, FVector(0, 0, 630), FRotator::ZeroRotator);
	auto* Nearby = World->SpawnActor<ATunaSweeperEnemyCharacter>(FVector(0, 100, 508), FRotator::ZeroRotator);
	Nearby->GetFactionComponent()->SetFactionId(1);
	const float NearbyHealth = Nearby->GetHealth();
	auto CountExplosions = [World](FVector& LastLocation)
	{
		int32 Count = 0;
		for (TActorIterator<ATunaSweeperLocalExplosionEffectActor> It(World); It; ++It)
		{
			LastLocation = It->GetActorLocation();
			++Count;
		}
		return Count;
	};
	FVector ImpactLocation = FVector::ZeroVector;
	auto* Discharge = FindObjectFast<UProceduralMeshComponent>(Drone, TEXT("CrashDischarge"));
	if (!TestNotNull(TEXT("The airframe owns the discharge mesh"), Discharge)) return false;
	TestEqual(TEXT("A healthy drone has no electrical arcs"), Discharge->GetNumSections(), 0);
	TestNull(TEXT("Healthy drones have no local discharge light"), FindObjectFast<UPointLightComponent>(Drone, TEXT("CrashArcLight")));
	Drone->TakeDamage(1.f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("A nonlethal hit leaves the drone in flight"), Drone->IsDead());
	TestEqual(TEXT("A nonlethal hit does not start the discharge"), Discharge->GetNumSections(), 0);
	Drone->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	if (!TestTrue(TEXT("The wreck remains in flight after a lethal hit"), IsValid(Drone))) return false;
	TestTrue(TEXT("Death is already registered during the fall"),
		Drone->IsDead() && !Drone->GetFactionComponent()->CanBeCombatTarget());
	TestFalse(TEXT("The falling drone cannot fire"), Drone->FireProjectileAt(Nearby));
	TestEqual(TEXT("A second hit cannot process another kill"), Drone->TakeDamage(50.f, FDamageEvent(), nullptr, nullptr), 0.f);
	TestEqual(TEXT("No barrel explosion at the lethal shot"), CountExplosions(ImpactLocation), 0);
	const auto* Sparks = FindObjectFast<UParticleSystemComponent>(Drone, TEXT("CrashSparks"));
	TestTrue(TEXT("Electrical sparks are assigned to the falling airframe"), Sparks && Sparks->Template);
	TActorIterator<AForestDroneSmokePuff> FirstSmoke(World);
	if (!TestTrue(TEXT("The damaged motor immediately releases smoke"), bool(FirstSmoke))) return false;
	const FProcMeshSection* FirstStrike = Discharge->GetProcMeshSection(0);
	if (!TestNotNull(TEXT("Blue arcs appear with the first smoke before the next tick"), FirstStrike)) return false;
	ForestDroneTest::CheckDischargeBranches(*this, *FirstStrike);
	const int32 StrikeVertexCount = FirstStrike->ProcVertexBuffer.Num();
	const int32 StrikeIndexCount = FirstStrike->ProcIndexBuffer.Num();
	auto* ArcLight = FindObjectFast<UPointLightComponent>(Drone, TEXT("CrashArcLight"));
	if (!TestNotNull(TEXT("First discharge creates the local flash in the same frame"), ArcLight)) return false;
	TestTrue(TEXT("A shadowless blue pulse reaches only the area around the chassis"),
		ArcLight->IsRegistered() && ArcLight->Intensity > 0.f && !ArcLight->CastShadows &&
		ArcLight->GetAttachParent() == Discharge->GetAttachParent() && ArcLight->GetLightColor().B > 2.f * ArcLight->GetLightColor().G &&
		ArcLight->AttenuationRadius >= 60.f && ArcLight->AttenuationRadius <= 150.f);
	const float InitialLightIntensity = ArcLight->Intensity;
	auto* ArcGlow = Cast<UMaterialInstanceDynamic>(Discharge->GetMaterial(0));
	TestTrue(TEXT("The discharge uses a bright additive render material"),
		ArcGlow && ArcGlow->GetBlendMode() == BLEND_Additive && ArcGlow->K2_GetScalarParameterValue(TEXT("Intensity")) > 2.f);
	FBox BlueBounds(ForceInit);
	int32 FirstBrightVertices = 0;
	auto IsBrightBlue = [](const FColor& Color) { return Color.A >= 120 && Color.B > 2 * Color.G && Color.G > Color.R; };
	for (const FProcMeshVertex& Vertex : FirstStrike->ProcVertexBuffer)
		if (IsBrightBlue(Vertex.Color))
		{
			BlueBounds += Vertex.Position;
			++FirstBrightVertices;
		}
	TestTrue(TEXT("Bright blue arcs span both motors, the upper deck and the lower chassis"),
		BlueBounds.IsValid && BlueBounds.Min.X <= -48 && BlueBounds.Max.X >= 48 &&
		BlueBounds.Min.Y <= -52 && BlueBounds.Max.Y >= 52 && BlueBounds.Min.Z <= -12 && BlueBounds.Max.Z >= 24);
	TestTrue(TEXT("The discharge is collisionless and fixed directly to the body"),
		!FirstStrike->bEnableCollision && Discharge->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
		Discharge->GetAttachParent() && Discharge->GetAttachParent()->GetFName() == TEXT("DroneBody"));
	auto GeometryHash = [](const FProcMeshSection& Section)
	{
		uint32 Hash = 0;
		for (const FProcMeshVertex& Vertex : Section.ProcVertexBuffer)
			Hash = HashCombineFast(Hash, GetTypeHash(Vertex.Position));
		return Hash;
	};
	const uint32 FirstStrikeHash = GeometryHash(*FirstStrike);
	uint32 FollowUpHash = 0;
	AForestDroneSmokePuff* FirstPuff = *FirstSmoke;
	const FVector FirstOrigin = FirstPuff->GetActorLocation();
	const auto* Billboard = FindObjectFast<UMaterialBillboardComponent>(FirstPuff, TEXT("SmokeBillboard"));
	auto* LitEdge = FindObjectFast<UMaterialBillboardComponent>(FirstPuff, TEXT("ArcLitSmokeEdge"));
	if (!TestNotNull(TEXT("The first smoke wisp catches a small scattering of the arc light"), LitEdge)) return false;
	TestTrue(TEXT("The smoke scatter is offset toward the emitter of the flash"),
		FVector::DotProduct(LitEdge->GetComponentLocation() - FirstOrigin, ArcLight->GetComponentLocation() - FirstOrigin) > 0.f);
	UMaterialInstanceDynamic* RenderMaterial = Billboard ? Cast<UMaterialInstanceDynamic>(Billboard->GetMaterial(0)) : nullptr;
	if (!TestNotNull(TEXT("The world-space smoke billboard has its render material"), RenderMaterial)) return false;
	TestTrue(TEXT("The smoke renderer uses the translucent project soot material"),
		RenderMaterial->GetBlendMode() == BLEND_Translucent && RenderMaterial->GetMaterial()->GetFName() == TEXT("M_ForestDrone_CrashSmoke"));
	auto AdvanceSmoke = [World](float DeltaSeconds)
	{
		for (TActorIterator<AForestDroneSmokePuff> It(World); It; ++It)
			It->Tick(DeltaSeconds);
	};

	bool bBanked = false;
	bool bDived = false;
	for (int32 Frame = 0; Frame < 300 && IsValid(Drone); ++Frame)
	{
		AdvanceSmoke(1.f / 60.f);
		static_cast<AActor*>(Drone)->Tick(1.f / 60.f);
		if (!IsValid(Drone)) break;
		if (Frame == 8)
		{
			const FProcMeshSection* NextStrike = Discharge->GetProcMeshSection(0);
			TestTrue(TEXT("The electrical paths change while following the banking airframe"),
				NextStrike && GeometryHash(*NextStrike) != FirstStrikeHash &&
				Discharge->GetComponentQuat().Equals(Drone->GetActorQuat(), 0.001f));
			int32 NextBrightVertices = 0;
			if (NextStrike)
			{
				FollowUpHash = GeometryHash(*NextStrike);
				for (const FProcMeshVertex& Vertex : NextStrike->ProcVertexBuffer)
					NextBrightVertices += IsBrightBlue(Vertex.Color);
				TestTrue(TEXT("Restrikes preserve the triangle and vertex layout"),
					NextStrike->ProcVertexBuffer.Num() == StrikeVertexCount && NextStrike->ProcIndexBuffer.Num() == StrikeIndexCount);
			}
			TestTrue(TEXT("After the first discharge some routes go dark while others still spark"),
				NextBrightVertices > 0 && NextBrightVertices < FirstBrightVertices * .65f);
			TestTrue(TEXT("The secondary light pulse is weaker and the first soot rim has already faded"),
				IsValid(ArcLight) && ArcLight->Intensity > 0.f && ArcLight->Intensity < InitialLightIntensity && !IsValid(LitEdge));
		}
		if (Frame == 35)
		{
			int32 PuffCount = 0;
			float Farthest = 0.f;
			for (TActorIterator<AForestDroneSmokePuff> It(World); It; ++It)
			{
				++PuffCount;
				Farthest = FMath::Max(Farthest, float(FVector::Dist2D(FirstOrigin, It->GetActorLocation())));
			}
			TestTrue(TEXT("Puffs mark several positions along the uncontrolled flight"), PuffCount >= 5 && Farthest > 35.f);
			TestTrue(TEXT("The oldest smoke stays over its release point and rises independently"),
				FVector::Dist2D(FirstOrigin, FirstPuff->GetActorLocation()) < 8.f && FirstPuff->GetActorLocation().Z > FirstOrigin.Z);
			const float PuffAge = RenderMaterial->K2_GetScalarParameterValue(TEXT("PuffAge"));
			TestTrue(TEXT("The renderer receives the growing puff's normalized age"),
				PuffAge > 0.4f && PuffAge < 0.7f);
			TestFalse(TEXT("The short-lived point light is released while the drone is still airborne"), IsValid(ArcLight));
		}
		bBanked |= FMath::Abs(Drone->GetActorRotation().Roll) > 16.f;
		bDived |= Drone->GetActorRotation().Pitch < -45.f;
		if (Drone->GetActorLocation().X > 105 || Drone->GetActorLocation().Z < 418)
		{
			AddError(TEXT("The wreck passed through solid scenery"));
			return false;
		}
	}
	TestTrue(TEXT("The damaged airframe banks then dives nose-first"), bBanked && bDived);
	TestFalse(TEXT("Ground contact removes the drone"), IsValid(Drone));
	TestTrue(TEXT("Ground contact ends the electrical discharge"), !IsValid(Discharge) || Discharge->GetNumSections() == 0);
	TestEqual(TEXT("Exactly one barrel presentation appears"), CountExplosions(ImpactLocation), 1);
	TestTrue(TEXT("The explosion is on the actual raised floor"), FMath::IsNearlyEqual(ImpactLocation.Z, 420.0, 2.0));
	TestEqual(TEXT("The crash explosion is visual and does not damage bystanders"), Nearby->GetHealth(), NearbyHealth);
	TestTrue(TEXT("Fresh smoke survives the wreck's impact"), bool(TActorIterator<AForestDroneSmokePuff>(World)));
	AdvanceSmoke(1.2f);
	TestFalse(TEXT("The remaining wisps expire"), bool(TActorIterator<AForestDroneSmokePuff>(World)));
	auto* OverVoid = World->SpawnActor<ATunaSweeperEnemyCharacter>(Class, FVector(6000, 0, 650), FRotator::ZeroRotator);
	OverVoid->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	static_cast<AActor*>(OverVoid)->Tick(.15f);
	auto* LowRateMesh = FindObjectFast<UProceduralMeshComponent>(OverVoid, TEXT("CrashDischarge"));
	const FProcMeshSection* LowRateStrike = LowRateMesh ? LowRateMesh->GetProcMeshSection(0) : nullptr;
	TestTrue(TEXT("A long frame reaches the same electrical layout as nine 60 Hz steps"),
		LowRateStrike && GeometryHash(*LowRateStrike) == FollowUpHash);
	for (int32 Frame = 0; Frame < 100 && IsValid(OverVoid); ++Frame)
	{
		AdvanceSmoke(0.1f);
		static_cast<AActor*>(OverVoid)->Tick(0.1f);
	}
	TestFalse(TEXT("A wreck falling out of the level is cleaned up"), IsValid(OverVoid));
	TestEqual(TEXT("A fall with no surface cannot create another explosion"), CountExplosions(ImpactLocation), 1);
	return true;
}

#endif
