#include "WeatherRig.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisibleStormTest, "EnvironmentWeather.Storm", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVisibleStormTest::RunTest(const FString&)
{
    TestTrue(TEXT("Visible"),AWeatherRig::SafeTarget(380,true,true,true));
    TestFalse(TEXT("Pawn"),AWeatherRig::SafeTarget(110,true,true,true));
    TestFalse(TEXT("Roof"),AWeatherRig::SafeTarget(380,false,true,true));
    TestFalse(TEXT("Frame edge"),AWeatherRig::SafeTarget(380,true,false,true));
    TestFalse(TEXT("Behind wall"),AWeatherRig::SafeTarget(380,true,true,false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherThunderTest, "EnvironmentWeather.Thunder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWeatherThunderTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Rig=World->SpawnActor<AWeatherRig>();
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    World->GetWorldSettings()->NotifyMatchStarted();
    World->BeginPlay();
    auto* PC=World->SpawnActor<APlayerController>();
    PC->Possess(World->SpawnActor<APawn>());
    Rig->Strike(false,FVector::ZeroVector);
    const FTimerHandle Pending=Rig->ThunderTimer;
    TestTrue(TEXT("One delayed thunder"), World->GetTimerManager().IsTimerActive(Pending));
    Rig->Strike(true,FVector::ZeroVector);
    TestTrue(TEXT("Same storm cannot stack events"), Pending==Rig->ThunderTimer);
    Rig->Destroy();
    TestFalse(TEXT("Teardown cancels pending sound"), World->GetTimerManager().TimerExists(Pending));
    World->EndPlay(EEndPlayReason::Quit);
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    World->RemoveFromRoot();
    return true;
}
#endif
