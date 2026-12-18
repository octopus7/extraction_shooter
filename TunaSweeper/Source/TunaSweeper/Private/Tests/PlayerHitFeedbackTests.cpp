#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerHitFeedback.h"
#include "Engine/DamageEvents.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerHitFeedbackTest,"TunaSweeper.Combat.PlayerHitFeedback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerHitFeedbackTest::RunTest(const FString& Parameters)
{
	FPointDamageEvent Shot;
	Shot.ShotDirection = FVector(0,-.8,-.6);
	TestTrue(TEXT("A reflected shot reports its final incoming side"),
		FPlayerHitFeedback::Toward(Shot,FVector::ZeroVector,nullptr).Equals(FVector::RightVector));
	FRadialDamageEvent Blast;
	Blast.Origin = FVector(100,400,-310);
	TestTrue(TEXT("The blast origin sets the bearing in the ground plane"),
		FPlayerHitFeedback::Toward(Blast,FVector(350,400,80),nullptr).Equals(-FVector::ForwardVector));
	TestTrue(TEXT("Unknown source cannot point in a made-up direction"),
		FPlayerHitFeedback::Toward(FDamageEvent(),FVector::ZeroVector,nullptr).IsZero());

	FPlayerHitFeedback Cues;
	TestTrue(TEXT("First hit is audible"), Cues.Register(FVector::RightVector,false,0.));
	TestFalse(TEXT("One burst produces one sound"),Cues.Register(FVector::RightVector,false,.05));
	TestEqual(TEXT("Pellets do not restart the bright flash"),Cues.Flashes[0].Start,0.);
	TestTrue(TEXT("A heavy blow can break through the quieter sound"),Cues.Register(FVector::ForwardVector,true,.06));
	TestFalse(TEXT("The strong hit does not get replaced by a pellet"),Cues.Register(FVector::ForwardVector,false,.09));
	TestTrue(TEXT("Two directions remain readable"),Cues.Flashes[0].Source==FVector::RightVector &&
		Cues.Flashes[1].Source==FVector::ForwardVector && Cues.Flashes[1].bHeavy);
	TestTrue(TEXT("The next distinct shot is audible"),Cues.Register(FVector::RightVector,false,.24));
	TestFalse(TEXT("A rapid volley renews the bearing without another flash"),Cues.Flashes[0].bFlash);
	TestTrue(TEXT("The next independent hit plays"),Cues.Register(-FVector::RightVector,false,.75));
	return true;
}
#endif
