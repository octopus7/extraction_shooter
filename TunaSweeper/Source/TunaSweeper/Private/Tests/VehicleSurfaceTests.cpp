#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Vehicle/TunaSweeperATVActor.h"
#include "Vehicle/VehicleSurfaceComponent.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FVehicleSurfaceTest, "TunaSweeper.Vehicle.Surface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FVehicleSurfaceTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	Names.Add(TEXT("ATV"));
	Commands.Add(TEXT("/Game/Blueprints/Vehicles/ATV/BP_ATV_TypeA.BP_ATV_TypeA_C"));
	Names.Add(TEXT("LightTruck"));
	Commands.Add(TEXT("/Game/Blueprints/Vehicles/LightTruck/BP_LightTruck.BP_LightTruck_C"));
}

bool FVehicleSurfaceTest::RunTest(const FString& Parameters)
{
	using FSurface = UVehicleSurfaceComponent;
	using EKind = FSurface::EParticle;
	auto* Dirt = LoadObject<UPhysicalMaterial>(nullptr, TEXT("/Game/Physics/PhysicalMaterials/PM_Dirt.PM_Dirt"));
	auto* Wet = LoadObject<UPhysicalMaterial>(nullptr, TEXT("/Game/Physics/PhysicalMaterials/PM_Water.PM_Water"));
	UClass* VehicleClass = LoadClass<ATunaSweeperATVActor>(nullptr, *Parameters);
	UClass* Ford = LoadClass<AActor>(nullptr, TEXT("/Game/Environment/ForestWater/Blueprints/BP_ForestWater_WestFord.BP_ForestWater_WestFord_C"));
	UClass* Mouth = LoadClass<AActor>(nullptr, TEXT("/Game/Environment/ForestWater/Blueprints/BP_ForestWater_RiverMouth.BP_ForestWater_RiverMouth_C"));
	auto* Outlet = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/ForestWater/Meshes/SM_ForestOpenRiver.SM_ForestOpenRiver"));
	if (!TestNotNull(TEXT("Dirt material"), Dirt) || !TestNotNull(TEXT("Water material"), Wet) ||
		!TestNotNull(TEXT("Vehicle"), VehicleClass) || !TestNotNull(TEXT("Forest water"), Ford) ||
		!TestNotNull(TEXT("River mouth"), Mouth) || !TestNotNull(TEXT("River outlet"), Outlet)) return false;
	TestEqual(TEXT("Soil retains normal friction"), Dirt->Friction, GEngine->DefaultPhysMaterial->Friction);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Ground = World->SpawnActor<AActor>();
	auto* Floor = NewObject<UBoxComponent>(Ground);
	Ground->SetRootComponent(Floor);
	Floor->SetBoxExtent(FVector(30000, 8000, 10));
	Floor->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->RegisterComponent();
	Ground->SetActorLocation(FVector(0, 0, -10));

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector FordLocation(9000, 0, 15);
	AActor* Water = World->SpawnActor<AActor>(Ford, FordLocation, FRotator::ZeroRotator, Spawn);
	World->SpawnActor<AActor>(Mouth, FVector(8350,10550,-32), FRotator::ZeroRotator, Spawn);
	auto* OpenRiver = World->SpawnActor<AStaticMeshActor>();
	OpenRiver->GetStaticMeshComponent()->SetStaticMesh(Outlet);
	auto* Car = World->SpawnActor<ATunaSweeperATVActor>(VehicleClass, FVector(0,0,30), FRotator::ZeroRotator, Spawn);
	World->InitializeActorsForPlay(FURL());
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	World->BeginPlay();
	auto* FX = Car->FindComponentByClass<FSurface>();
	auto* WaterMap = World->GetSubsystem<UForestWaterContactSubsystem>();
	auto Step = [&](int32 Count, float Velocity)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			const double Z = Car->VehicleMesh->GetPhysicsLinearVelocity().Z;
			Car->VehicleMesh->SetPhysicsLinearVelocity(FVector(Velocity, 0, Z));
			World->Tick(LEVELTICK_All, 1.f/60.f);
			FPlatformProcess::Sleep(.001f);
			++GFrameCounter;
		}
	};
	if (TestNotNull(TEXT("Surface component on saved Blueprint"), FX) && TestNotNull(TEXT("Water subsystem"), WaterMap))
	{
		double Height = 0.;
		TestTrue(TEXT("BP exposes the shared surface settings"), FX == Car->WheelSurfaceEffects);
		TestTrue(TEXT("Gorge water continues past the mouth"), WaterMap->FindSurface(FVector(9200,12800,-80), 1., Height));
		TestTrue(TEXT("Standalone river reaches the outer landscape"), WaterMap->FindSurface(FVector(19500,20200,-80), 1., Height));
		TestFalse(TEXT("Outer bank inside mesh bounds stays dry"), WaterMap->FindSurface(FVector(23200,10500,-80), 1., Height));
		TestTrue(TEXT("Center of real ford is water"), WaterMap->FindSurface(FVector(9000,0,0), 1., Height));
		TestTrue(TEXT("Water height above river bed"), FMath::IsNearlyEqual(Height,15.,.1));
		TestFalse(TEXT("Bridge surface stays dry"), WaterMap->FindSurface(FVector(9000,0,42), 1., Height));
		bool bFoundBank = false;
		for (int32 X : {-605, 605})
			for (int32 Y : {-910, 910})
				bFoundBank |= !WaterMap->FindSurface(FVector(9000+X,Y,0), 1., Height);
		TestTrue(TEXT("Reject dry corners of ford bounding box"), bFoundBank);
		Water->SetActorHiddenInGame(true);
		TestFalse(TEXT("Hidden water is ignored"), WaterMap->FindSurface(FVector(9000,0,0), 1., Height));

		Step(90, 0);
		Step(42, 700);
		TestTrue(TEXT("Ordinary ground produces no effects"), FX->MudAmount == 0 && FX->Prints.IsEmpty() && FX->Particles.IsEmpty());
		Floor->SetPhysMaterialOverride(Dirt);
		Step(140, 940);
		AddInfo(FString::Printf(TEXT("Soil: mud %.3f, prints %d, particles %d"), FX->MudAmount, FX->Prints.Num(), FX->Particles.Num()));
		TestTrue(TEXT("Accumulated lower body mud"), FX->MudAmount > .65f && FX->Mud &&
			Car->VehicleMesh->GetOverlayMaterial() == FX->Mud.Get());
		TestTrue(TEXT("Moving on soil leaves tracks"), FX->Prints.Num() > 10 && FX->Prints.Num() <= 160);
		TestTrue(TEXT("Flying earth and dust"), FX->Particles.ContainsByPredicate([](const auto& P) { return P.Kind == EKind::Clod; }) &&
			FX->Particles.ContainsByPredicate([](const auto& P) { return P.Kind == EKind::Dust; }));
		TestTrue(TEXT("Single bounded draw batch"), FX->Spray && FX->Spray->GetInstanceCount() > 0 && FX->Spray->GetInstanceCount() <= 320);
		Step(52, 0);
		const float Soiled = FX->MudAmount;
		Step(48, 0);
		TestTrue(TEXT("Stopped vehicle holds mud but ceases emission"), FMath::IsNearlyEqual(FX->MudAmount,Soiled) && FX->Particles.IsEmpty());
		FX->UpdateMud(FX->MudHoldLeft + FX->MudFadeSeconds * .5f, 0.f, false);
		TestTrue(TEXT("Halfway through timed wash"), FMath::IsNearlyEqual(FX->MudAmount, Soiled * .5f, .001f));
		FX->UpdateMud(FX->MudFadeSeconds, 0.f, false);
		TestTrue(TEXT("Clean overlay is released"), FX->MudAmount == 0.f && !FX->Mud && !Car->VehicleMesh->GetOverlayMaterial());

		Step(35, -550);
		TestTrue(TEXT("Reversing throws soil"), FX->MudAmount > 0.f);
		Floor->SetPhysMaterialOverride(Wet);
		Step(20, -550);
		TestTrue(TEXT("Water immediately strips all clay"), FX->MudAmount == 0.f && !FX->Mud);
		Step(74, 1100);
		TestTrue(TEXT("Only water particles while in water"), !FX->Particles.IsEmpty() &&
			!FX->Particles.ContainsByPredicate([](const auto& P) { return P.Kind == EKind::Clod || P.Kind == EKind::Dust; }));
		TestTrue(TEXT("Spray on both sides"), FX->Particles.ContainsByPredicate([](const auto& P) { return P.Velocity.Y > 150; }) &&
			FX->Particles.ContainsByPredicate([](const auto& P) { return P.Velocity.Y < -150; }));
		auto FirstSpray = [&](float Speed)
		{
			FX->Particles.Reset();
			FX->Random.Initialize(1234);
			FX->Emit(FVector::ZeroVector, FVector::ForwardVector, FVector::RightVector, Speed, 0, true);
			return FX->Particles.Num() ? FX->Particles[0].Velocity : FVector::ZeroVector;
		};
		const FVector Slow = FirstSpray(250), Fast = FirstSpray(1400);
		AddInfo(FString::Printf(TEXT("Water lateral and vertical velocity: slow %.1f/%.1f, fast %.1f/%.1f cm/s"), Slow.Y, Slow.Z, Fast.Y, Fast.Z));
		TestTrue(TEXT("Speed increases both lateral reach and vertical spray"), Fast.Y > Slow.Y * 2 && Fast.Z > Slow.Z * 2);
		FX->Particles.Reset();
		FX->Emit(FVector::ZeroVector, FVector::ForwardVector, FVector::RightVector, 1200.f, 0.f, true, .7f);
		FX->Animate();
		TestTrue(TEXT("A long first frame still shows the bow spray"), FX->Particles.ContainsByPredicate([](const auto& P)
		{
			return P.Kind == EKind::Spray && P.Age > 0.f && P.Age < P.Lifetime;
		}));
		Step(210, 0);
		TestTrue(TEXT("Stopped effects drain, old prints expire"), FX->Particles.IsEmpty() && FX->Prints.IsEmpty());
		FX->UpdateMud(.02f, 80, true);
		TestTrue(TEXT("Water outranks simultaneous mud on other wheels"), FX->MudAmount == 0.f);
	}
	World->EndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	World->RemoveFromRoot();
	return true;
}
#endif
