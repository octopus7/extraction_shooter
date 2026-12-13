#if WITH_DEV_AUTOMATION_TESTS
#include "Environment/RainBasin.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Environment/TunaSweeperShallowPuddleActor.h"
#include "WeatherExposure.h"
#include "Materials/MaterialInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherBasinTest,"TunaSweeper.Environment.RainBasin", EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FWeatherBasinTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto* Water=World->GetSubsystem<UForestWaterContactSubsystem>();
    auto* Basin=World->SpawnActor<ARainBasin>();
    Basin->WaterMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Weather/M_RainBasin.M_RainBasin"));
    double Z=0;
    if (TestNotNull(TEXT("Water query"),Water) && TestNotNull(TEXT("Basin water"),Basin->WaterMaterial.Get()))
    {
        TestFalse(TEXT("Dry"),Basin->Sample(FVector::ZeroVector,Z));
        Basin->UpdateLevel(.4f,*Water);
        TestTrue(TEXT("Shallow entry below normal river threshold"),Basin->Sample(FVector::ZeroVector,Z) && Z<3.);
        TestFalse(TEXT("Raised crossing stays dry"),Basin->Sample(FVector(0,0,20),Z));
        TestFalse(TEXT("Lower floor stays dry"),Basin->Sample(FVector(0,0,-200),Z));
        TestFalse(TEXT("Partial coverage"),Basin->Sample(FVector(116,0,0),Z));
        Basin->UpdateLevel(1.f,*Water);
        TestTrue(TEXT("Expanded edge"),Basin->Sample(FVector(116,0,0),Z));
        TestTrue(TEXT("Wildwood bank slopes 2 cm below basin origin"),Basin->Sample(FVector(-50,-33,-2.05),Z));
        auto* Weather=World->GetSubsystem<UWeatherSubsystem>();
        auto* Shelter=World->SpawnActor<AWeatherShelter>();
        Shelter->SetActorLocation(FVector(0,0,220));
        Weather->RegisterRoof(Shelter->Roof, FBox(FVector(-200,-200,-5), FVector(200,200,5)));
        Basin->UpdateLevel(1.f,*Water);
        TestFalse(TEXT("Roof stops new rain"), Weather->GetExposureAt(FVector::ZeroVector)>0);
        TestTrue(TEXT("Closing a roof does not erase standing water"),Basin->Sample(FVector::ZeroVector,Z));
        Basin->UpdateLevel(0,*Water);
        TestFalse(TEXT("Drained"),Basin->Sample(FVector::ZeroVector,Z));
    }
    World->DestroyWorld(false);
    World->RemoveFromRoot();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlacedRainBasinTest,"TunaSweeper.Environment.RainBasinPlacement", EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPlacedRainBasinTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Basin=World->SpawnActor<ARainBasin>();
    Basin->WaterMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Weather/M_RainBasin.M_RainBasin"));
    for (double Height : {1., 5.})
    {
        auto* Pool=World->SpawnActor<ATunaSweeperShallowPuddleActor>();
        Pool->SetActorLocation(FVector(0,0,Height));
        // Keep the outer 1.33 cm sample outside both permanent puddles.
        Pool->HalfExtentCm=FVector2D(50,40);
        Pool->WaterMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/ShallowPuddle/Materials/M_ShallowPuddle_Water.M_ShallowPuddle_Water"));
        Pool->RefreshPuddle();
    }
    World->InitializeActorsForPlay(FURL());
    auto* Water=World->GetSubsystem<UForestWaterContactSubsystem>();
    // The world issues this callback before the placed actors get BeginPlay.
    Water->OnWorldBeginPlay(*World);
    TestNotNull(TEXT("First authored basin starts contact sampling without rivers"),
        FindObject<UInstancedStaticMeshComponent>(Water,TEXT("PlayerWaterRings")));
    double Z=0;
    TestTrue(TEXT("Highest existing puddle wins regardless of scan order"),
        Water->FindPuddle(FVector::ZeroVector,Z) && FMath::IsNearlyEqual(Z,5.));
    Water->RegisterBasin(Basin);
    Basin->UpdateLevel(1.f,*Water);
    USoundBase* Sound=nullptr;
    TestFalse(TEXT("Higher puddle keeps sole footstep"),Water->HandleWaterStep(FVector::ZeroVector,Sound));
    TestTrue(TEXT("Rain and feet use same surface"),Water->ResolveSurface(FVector::ZeroVector,Z) && FMath::IsNearlyEqual(Z,5.));
    const FVector Edge(121,0,0);
    TestTrue(TEXT("A narrow wet edge still belongs to the basin"),Water->HandleWaterStep(Edge,Sound));
    if (auto* Rings=FindObject<UInstancedStaticMeshComponent>(Water,TEXT("PlayerWaterRings")))
    {
        FTransform Pose;
        if (TestTrue(TEXT("A single footfall draws one ring"), Rings->GetInstanceCount()==1 && Rings->GetInstanceTransform(0,Pose,true)))
            TestTrue(TEXT("Ring stays inside the last 1.33 cm of water"),Pose.GetScale3D().X*50 <= 1.34);
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    World->RemoveFromRoot();
    return true;
}
#endif
