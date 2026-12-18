#if WITH_DEV_AUTOMATION_TESTS

#include "BossTest/TentacleMovement.h"
#include "BossTest/MireVolley.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTentacleWhipTest,"TunaSweeper.Combat.TentacleWhip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTentacleWhipTest::RunTest(const FString& Parameters)
{
	const FVector Aim(940,0,0);
	const FTentacleWhip Whip{{60,125,132},Aim,FVector::ForwardVector,FVector::RightVector,940.};
	TestTrue(TEXT("Shoulder leads while the tip stays tucked"),
		Whip.Knot(1,-.19).Z < Whip.Knot(1,-.5).Z - 110 &&
		Whip.Knot(6,-.19).Equals(Whip.Knot(6,-.5)));
	for (double Step : {1./30.,1./60.,1./120.})
	{
		auto Travel = [&](int32 Joint, int32 Before)
		{
			return FVector::Dist(Whip.Knot(Joint,-Step*Before),Whip.Knot(Joint,-Step*(Before+1)));
		};
		TestTrue(TEXT("The hook accelerates through the final frame"),
			Travel(6,0)>Travel(6,1) && Travel(6,1)>Travel(6,2) &&
			Travel(6,0)>Travel(5,0) && Travel(5,0)>Travel(2,0));
	}
	TestTrue(TEXT("Contact is at the locked target, then the tip stays submerged"),
		Whip.Knot(6,0).Equals(Aim) && Whip.Knot(6,.08).Z < -20 &&
		Whip.Knot(3,.08).Equals(Whip.Knot(3,0)) && Whip.Knot(3,.14).Z < Whip.Knot(3,0).Z);

	FMireVolley Burst;
	for (float Health : {1.f,.701f,.7f,.351f,.35f,.01f})
	{
		Burst.Begin(Health);
		TestEqual(TEXT("Burst size by remaining HP"),Burst.Num(),Health>.7f ? 3 : Health>.35f ? 5 : 7);
		TestTrue(TEXT("Reload ends before recovery"),TentacleModel::PodsAtRest(Burst.Num())<Burst.Duration);
	}
	for (int32 I=3; I<Burst.Num(); ++I)
		TestTrue(TEXT("Extra shots alternate the two outer sockets"),
			TentacleModel::SeedSocket(I).Equals(TentacleModel::SeedSocket(I%2 ? 0 : 2)));
	return true;
}

#endif
