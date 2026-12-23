#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "WeatherExposure.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaterContactTest, "TunaSweeper.Environment.WaterContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWaterContactTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto AddMesh = [&](const TCHAR* Path, const FVector& Location, bool bTag = false)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!TestNotNull(Path, Mesh)) return static_cast<UStaticMeshComponent*>(nullptr);
		AActor* Owner = World->SpawnActor<AActor>();
		auto* Surface = NewObject<UStaticMeshComponent>(Owner);
		Owner->SetRootComponent(Surface);
		Surface->SetStaticMesh(Mesh);
		Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Surface->SetReceivesDecals(false);
		if (bTag) Surface->ComponentTags.Add(TEXT("WaterSurface"));
		Surface->SetWorldLocation(Location);
		Surface->RegisterComponent();
		return Surface;
	};
	// Arbitrary owners in a world with no map name, forest Blueprint or named water component.
	UStaticMeshComponent* West = AddMesh(TEXT("/Game/Environment/VillageCoast/SM_StrandWest.SM_StrandWest"), FVector(-10600,-10000,450));
	AddMesh(TEXT("/Game/Environment/VillageCoast/SM_StrandHeadland.SM_StrandHeadland"), FVector(-12290,0,290));
	AddMesh(TEXT("/Game/Environment/VillageCoast/SM_StrandEast.SM_StrandEast"), FVector(-9940,10000,450));
	const TCHAR* Plane = TEXT("/Engine/BasicShapes/Plane.Plane");
	UStaticMeshComponent* Tagged = AddMesh(Plane, FVector(0,0,30), true);
	if (Tagged)
	{
		Tagged->SetWorldScale3D(FVector(4,1,1));
		Tagged->SetWorldRotation(FRotator(0,45,0));
	}
	AddMesh(Plane, FVector(500,0,30));
	// An exposed top stair and the water beneath must be sampled independently.
	for (int32 I=0; I<3; ++I)
	{
		if (auto* Tread=AddMesh(Plane,FVector(1300+100*I,0,200+20*I)))
			Tread->ComponentTags.Add(TEXT("WeatherRoof"));
	}
	AddMesh(Plane,FVector(1300,0,0),true);
	AddMesh(Plane,FVector(1300,0,8),true);
	// A combined deck and rail should shelter only the lower floor. Use an engine
	// cube so this test runs without loading a level or any work-in-progress meshes.
	const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FVector DeckAt(2050,0,200);
	if (auto* Deck = AddMesh(Cube,DeckAt))
	{
		Deck->SetWorldScale3D(FVector(1,1,2));
		auto& Cover=World->GetSubsystem<UWeatherSubsystem>()->Decks.AddDefaulted_GetRef();
		Cover.Mesh=FSoftObjectPath(Deck->GetStaticMesh());
		Cover.TopZ=7.f;
	}
	UStaticMeshComponent* Lane = AddMesh(TEXT("/Game/Environment/VillageLanes/SM_VillageLanes_GroundSurface.SM_VillageLanes_GroundSurface"),FVector::ZeroVector);
	World->InitializeActorsForPlay(FURL());
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	World->BeginPlay();
	auto* Contact = World->GetSubsystem<UForestWaterContactSubsystem>();
	if (TestNotNull(TEXT("Water queries available"), Contact) && Tagged && West)
	{
		double Z = 0;
		TestTrue(TEXT("Tagged rotated plane"), Contact->FindSurface(FVector(100,100,0), 1., Z));
		TestEqual(TEXT("Plane contact height"), Z, 30.);
		auto* Weather=World->GetSubsystem<UWeatherSubsystem>();
		if (TestTrue(TEXT("Weather water query installed"), Weather && Weather->WaterLine.IsBound()))
		{
			TestEqual(TEXT("Bridge below rail is still exposed"),Weather->GetExposureAt(DeckAt+FVector(0,0,14)),1.f);
			TestEqual(TEXT("Local deck height scales with mesh"),Weather->GetExposureAt(DeckAt+FVector(0,0,9)),0.f);
			TestEqual(TEXT("Open water beside bridge"),Weather->GetExposureAt(DeckAt+FVector(0,60,-90)),1.f);
			if (Lane)
			{
				const FVector LanePoint(3150,-435,150.2);
				TestFalse(TEXT("Lane starts dry"), !!Lane->bReceivesDecals);
				TestFalse(TEXT("Dry lane needs no projection bias"), Weather->HasGroundOverlayAt(LanePoint));
				Weather->SetGroundActive(true);
				TestTrue(TEXT("Wet or snowy lane receives weather"), !!Lane->bReceivesDecals);
				TestTrue(TEXT("Lane includes its supporting floor"), Weather->HasGroundOverlayAt(LanePoint));
				TestFalse(TEXT("Outside the lane mesh bounds"), Weather->HasGroundOverlayAt(FVector(30000,0,150)));
				Weather->SetGroundActive(false);
				TestFalse(TEXT("Dry lane restores its original flag"), !!Lane->bReceivesDecals);
			}
			TestTrue(TEXT("Camera above a tall bridge still sees the water line"),
				Weather->WaterLine.Execute(FVector(100,100,645),Z) && FMath::IsNearlyEqual(Z,30.));
			TestTrue(TEXT("Highest overlapping water line wins"),
				Weather->WaterLine.Execute(FVector(1300,0,5),Z) && FMath::IsNearlyEqual(Z,8.));
			TestFalse(TEXT("Snow atlas excludes water on a distant level"),Weather->WaterLine.Execute(FVector(1300,0,1200),Z));
			for (int32 I=0; I<3; ++I)
			{
				const FVector Top(1300+100*I,0,200+20*I);
				TestEqual(TEXT("Exposed stair tread"),Weather->GetExposureAt(Top),1.f);
				TestEqual(TEXT("Below this tread"),Weather->GetExposureAt(Top-FVector(0,0,60)),0.f);
			}
		}
		TestFalse(TEXT("Dry corner of world-space bounds"), Contact->FindSurface(FVector(100,-100,0), 1., Z));
		TestFalse(TEXT("Untagged plane"), Contact->FindSurface(FVector(500,0,0), 1., Z));
		TestTrue(TEXT("Shore accepts wet prints"), !!West->bReceivesDecals);
		for (FVector Point : {FVector(-10890,-6485,60), FVector(-13270,890,60), FVector(-10950,10775,60),
			FVector(-13570,-9580,40), FVector(-11190,9465,40), FVector(-10890,12680,40), FVector(-12400,-1750,5)})
		{
			TestTrue(FString::Printf(TEXT("Wet at %s"), *Point.ToString()), Contact->FindSurface(Point, 3., Z));
			TestTrue(TEXT("Rendered tidal height"), FMath::IsNearlyEqual(Z, 89.6, .15));
		}
		for (FVector Point : {FVector(-10120,-6485,120), FVector(-12440,890,120), FVector(-10120,10775,120)})
			TestFalse(TEXT("Dry sand inside mixed mesh"), Contact->FindSurface(Point, 1., Z));
		TestFalse(TEXT("Walkway above the sea"), Contact->FindSurface(FVector(-13270,890,100), 1., Z));
		TestEqual(TEXT("A non-tidal plane does not lift the camera"), Contact->TidalCameraLift(FVector(0,0,-500)), 0.);
		if (TestNotNull(TEXT("Player ripple emitter"), Contact->Rings.Get()))
		{
			for (double Y : {9465., 10775.})
			{
				FHitResult Floor;
				Floor.ImpactPoint = FVector(-11190, Y, 40);
				Contact->SampleFloor(Floor, 216., false, false, 0.);
				TestEqual(TEXT("Wading creates a ring on either side of the pier"), Contact->Rings->GetInstanceCount(), 1);
				TestEqual(TEXT("No camera lift while wading"), Contact->TidalCameraLift(FVector(-11190,Y,216)), 0.);
				Floor.ImpactPoint = FVector(-11900,Y,-112);
				Contact->SampleFloor(Floor, 64., false, false, .25);
				TestEqual(TEXT("Submerging clears the surface wake"), Contact->Rings->GetInstanceCount(), 0);
				Contact->SampleFloor(Floor, 64., false, false, 2.);
				TestEqual(TEXT("No idle ring underwater"), Contact->Rings->GetInstanceCount(), 0);
				TestEqual(TEXT("No wet footprints underwater"), Contact->WetUntil, 0.);
			}
		}
		const FVector DeepCorner(-14900, 14000, -977);
		TestTrue(TEXT("Deep seabed keeps the camera pivot one half-height below sea level"),
			FMath::IsNearlyEqual(DeepCorner.Z + Contact->TidalCameraLift(DeepCorner), 89.6, .15));
		TestFalse(TEXT("Vehicle depth remains bounded"), Contact->FindSurface(DeepCorner, .1, Z));
		West->SetVisibility(false);
		TestFalse(TEXT("Hidden beach"), Contact->FindSurface(FVector(-10890,-6485,60), 1., Z));

		// Hold the same point on the sloping beach through a complete wave.
		const FVector Swash(-12975,900,89.5);
		bool bSawWash = false;
		bool bSawSand = false;
		for (int32 Step = 0; Step < 80; ++Step)
		{
			World->Tick(LEVELTICK_All, .1f);
			++GFrameCounter;
			if (Contact->FindSurface(Swash, .5, Z))
			{
				bSawWash = true;
				TestTrue(TEXT("Wave follows sloping sand"), Z > 91. && Z < 93.);
			}
			else bSawSand = true;
		}
		TestTrue(TEXT("Swash reaches and leaves the same point"), bSawWash && bSawSand);
	}
	World->EndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	World->RemoveFromRoot();
	return true;
}
#endif
