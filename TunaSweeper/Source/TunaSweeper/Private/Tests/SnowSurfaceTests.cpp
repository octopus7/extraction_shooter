#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "Materials/MaterialInterface.h"
#include "Environment/SnowFootprints.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSnowTransitionTest,"TunaSweeper.Environment.SnowSurface.Weather", EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSnowTransitionTest::RunTest(const FString&)
{
    FWeatherSample Snow;
    Snow.Snow=1;
    Snow.AccumulationRate=.05f;
    FWeatherBlend State;
    State.Set(Snow,0);
    State.Advance(5);
    TestEqual(TEXT("Accumulate independently of flake count"),State.SnowDepth,.25f);
    State.Advance(0);
    TestEqual(TEXT("Paused"),State.SnowDepth,.25f);
    State.Advance(35);
    TestEqual(TEXT("Bounded snow"),State.SnowDepth,1.f);
    FWeatherSample Rain;
    Rain.Rain=1;
    State.Set(Rain,0);
    State.Advance(3);
    TestTrue(TEXT("Rain melts snow and wets ground"),State.SnowDepth<1 && State.SnowDepth>0 && State.Wetness>0);
    State.Advance(30);
    TestTrue(TEXT("Only rainwater remains"),State.SnowDepth==0 && State.Fill>.9);
    State.Set(Snow,0);
    State.Advance(3);
    TestTrue(TEXT("Rainwater survives change to snow"),State.SnowDepth>0 && State.Fill>0);
    State.Set({},0);
    State.Advance(5000);
    TestTrue(TEXT("Clock skip can finish drying"),State.SnowDepth==0 && State.Fill==0 && State.Wetness==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSnowContactTest,"TunaSweeper.Environment.SnowSurface.Contact", EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSnowContactTest::RunTest(const FString&)
{
    auto* Print=LoadObject<UMaterialInterface>(nullptr,TEXT("/EnvironmentWeather/FX/M_SnowFootprint.M_SnowFootprint"));
    if (TestNotNull(TEXT("Saved snow footprint"),Print))
    {
        float Value=0;
        TestTrue(TEXT("Partial prints follow current cover"),Print->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SnowDepth")),Value));
        TestTrue(TEXT("Bare patches cannot grow a print after the step"),Print->GetScalarParameterValue(FMaterialParameterInfo(TEXT("DepthAtContact")),Value));
    }
    const FWeatherCover Bridge(FTransform(FVector(0,0,250)),FVector(90,120,6));
    auto Can=[&](FVector P,bool Water=false,double Up=1.) { return USnowFootprints::Accept(1.,Up,!Bridge.Covers(P),Water); };
    TestFalse(TEXT("Covered floor"),Can(FVector(0,0,0)));
    TestFalse(TEXT("Water under deck"),Can(FVector(0,0,0),true));
    TestTrue(TEXT("Upper deck"),Can(FVector(0,0,256)));
    TestTrue(TEXT("Uncovered balcony"),Can(FVector(110,0,100)));
    TestFalse(TEXT("Exposed river"),Can(FVector(110,0,0),true));
    TestFalse(TEXT("Vertical wall"),Can(FVector(110,0,0),false,.1));
    TestTrue(TEXT("Walkable slope"),Can(FVector(110,0,0),false,.82));
    TestFalse(TEXT("Bare ground"),USnowFootprints::Accept(0,1,true,false));
    TestFalse(TEXT("Jumping"),USnowFootprints::Walking(false,false,200));
    TestFalse(TEXT("Rolling"),USnowFootprints::Walking(true,true,200));
    TestFalse(TEXT("Standing still"),USnowFootprints::Walking(true,false,0));
    TestTrue(TEXT("Stride"),USnowFootprints::Walking(true,false,130));
    TestTrue(TEXT("Left plant"),USnowFootprints::PlantedSide(0,4.0,9.0)==-1);
    TestTrue(TEXT("Alternating right plant"),USnowFootprints::PlantedSide(-1,7.0,4.0)==1);
    TestTrue(TEXT("Held foot does not repeat"),USnowFootprints::PlantedSide(-1,4.0,9.0)==0);
    TestTrue(TEXT("Fresh snow buries tracks"),USnowFootprints::Impression(1,1,0)==1 && USnowFootprints::Impression(1,1,.55f)==0);
    TestTrue(TEXT("Rain thaws tracks"),USnowFootprints::Impression(.01f,1,0)==0);
    return true;
}
#endif
