#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStormExposureTest, "EnvironmentWeather.Exposure", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStormExposureTest::RunTest(const FString&)
{
    FWeatherCover Roof(FTransform(FRotator(0,45,0), FVector(0,0,290)), FVector(160,90,10));
    TestTrue(TEXT("Under deck"), Roof.TopAt({0,0,0}) > 299);
    TestFalse(TEXT("On upper surface"), Roof.Covers({0,0,301}));
    TestTrue(TEXT("Below eaves"), Roof.Covers({80,75,100}));
    TestFalse(TEXT("Outside rotated footprint"), Roof.Covers({80,-80,100}));
    TestTrue(TEXT("Fast drop crossing thin roof"), Roof.Intersects({0,0,410},{0,0,152}));
    TestFalse(TEXT("Above roof"), Roof.Intersects({0,0,410},{0,0,352}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStormStateTest, "EnvironmentWeather.State", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStormStateTest::RunTest(const FString&)
{
    FWeatherBlend Blend;
    FWeatherSample Rain;
    Rain.Rain = Rain.Cloud = 1;
    Blend.Set(Rain,4);
    Blend.Advance(2);
    TestEqual(TEXT("Halfway"),Blend.Current.Rain,0.5f);
    Blend.Set({},3);
    TestEqual(TEXT("No step on interruption"),Blend.Current.Rain,0.5f);
    Blend.Advance(0);
    TestEqual(TEXT("Paused"),Blend.Current.Rain,0.5f);
    Blend.Advance(4);
    TestEqual(TEXT("Clear"),Blend.Current.Cloud,0.f);
    Blend.Set(Rain,0);
    Blend.Advance(20);
    TestEqual(TEXT("Soaked"),Blend.Wetness,1.f);
    Blend.Set({},0);
    Blend.Advance(1);
    TestTrue(TEXT("Drying lags rain"),Blend.Wetness>0 && Blend.Wetness<1);
    Blend.Advance(200);
    TestEqual(TEXT("No remaining wetness"),Blend.Wetness,0.f);
    return true;
}
#endif
