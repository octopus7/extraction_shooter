#if WITH_DEV_AUTOMATION_TESTS

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowHealthCameraTest, "TunaSweeper.Player.Camera.LowHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLowHealthCameraTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World->RemoveFromRoot();
	};
	auto* Player = World->SpawnActor<ATunaSweeperTopDownCharacter>();
	auto* Controller = World->SpawnActor<APlayerController>();
	if (!TestNotNull(TEXT("Player"), Player) || !TestNotNull(TEXT("Controller"), Controller)) return false;
	auto* Camera = Player->FindComponentByClass<UCameraComponent>();
	if (!TestNotNull(TEXT("Camera"), Camera)) return false;
	const int32 OriginalBlends = Camera->PostProcessSettings.WeightedBlendables.Array.Num();
	auto Sample = [Player](float Health, float DeltaTime)
	{
		FTunaSweeperVitalsState Vitals;
		Vitals.MaxHealth = 200.f;
		Vitals.Health = Health;
		Player->GetVitalsComponent()->SetVitalsState(Vitals);
		FMinimalViewInfo View;
		Player->CalcCamera(DeltaTime, View);
		for (const FWeightedBlendable& Blend : View.PostProcessSettings.WeightedBlendables.Array)
		{
			if (Blend.Object == Player) return Blend.Weight;
		}
		return 0.f;
	};

	TestEqual(TEXT("Unpossessed pawn has no effect"), Sample(10.f, 1.f), 0.f);
	// A transient world has no net driver. UE 5.8 checks for a ULocalPlayer on this path.
	Controller->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	Controller->Possess(Player);
	if (!TestTrue(TEXT("Camera belongs to a local player"), Player->IsLocallyControlled())) return false;
	TestEqual(TEXT("30 percent is clear"), Sample(60.f, 1.f), 0.f);
	const float Entering = Sample(35.f, .05f);
	TestTrue(TEXT("Warning fades in below 30 percent"), Entering > 0.f && Entering < .5f);
	TestTrue(TEXT("Strength uses max health"), FMath::IsNearlyEqual(Sample(35.f, 1.f), .5f));
	TestEqual(TEXT("Critical health reaches full weight"), Sample(10.f, 1.f), 1.f);
	const float Recovering = Sample(200.f, .05f);
	TestTrue(TEXT("Healing fades out"), Recovering > 0.f && Recovering < 1.f);
	TestEqual(TEXT("Full recovery clears blend"), Sample(200.f, 1.f), 0.f);
	Sample(10.f, 1.f);
	TestEqual(TEXT("Zero health clears blend immediately"), Sample(0.f, 0.f), 0.f);
	TestEqual(TEXT("No persistent camera changes"), Camera->PostProcessSettings.WeightedBlendables.Array.Num(), OriginalBlends);
	return true;
}

#endif
