#if WITH_DEV_AUTOMATION_TESTS

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Player/TunaSweeperPlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerrainCameraTest, "TunaSweeper.Player.Camera.Terrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTerrainCameraTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World->RemoveFromRoot();
	};

	auto* Player = World->SpawnActor<ATunaSweeperTopDownCharacter>();
	auto* Controller = World->SpawnActor<ATunaSweeperPlayerController>();
	if (!TestNotNull(TEXT("Player"), Player) || !TestNotNull(TEXT("Controller"), Controller)) return false;
	Controller->SetAsLocalPlayerController();
	Controller->Possess(Player);
	auto* Boom = Player->FindComponentByClass<USpringArmComponent>();
	auto* Camera = Player->FindComponentByClass<UCameraComponent>();
	auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Spring arm"), Boom) || !TestNotNull(TEXT("Camera"), Camera)
		|| !TestNotNull(TEXT("Slope mesh"), Cube)) return false;

	auto Step = [&](int32 Frames)
	{
		for (int32 I = 0; I < Frames; ++I)
		{
			Player->Tick(1.f / 60.f);
			Boom->TickComponent(1.f / 60.f, LEVELTICK_All, &Boom->PrimaryComponentTick);
		}
	};
	auto Pitch = [&]() { return -Camera->GetComponentRotation().Pitch; };
	auto ClearView = [&]()
	{
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(TestTerrainCamera), true, Player);
		for (double Z : {-50., 0., 50.})
		{
			if (World->LineTraceTestByChannel(Player->GetActorLocation() + FVector(0, 0, Z),
				Camera->GetComponentLocation(), ECC_Camera, Query)) return false;
		}
		return true;
	};

	Player->CyclePlayerCameraMode();
	Player->CyclePlayerCameraMode();
	Step(120);
	const FRotator OpenRotation = Camera->GetComponentRotation();
	const float OpenDistance = Boom->TargetArmLength;
	const float OpenFOV = Camera->FieldOfView;
	TestEqual(TEXT("Low camera selected"), Player->GetPlayerCameraMode(), ETunaSweeperPlayerCameraMode::LowFront);

	auto AddBlock = [&](const FTransform& Transform)
	{
		auto* Owner = World->SpawnActor<AActor>();
		auto* Block = NewObject<UStaticMeshComponent>(Owner);
		Owner->SetRootComponent(Block);
		Block->SetStaticMesh(Cube);
		Block->SetMobility(EComponentMobility::Static);
		Block->SetCollisionProfileName(TEXT("BlockAll"));
		Block->SetWorldTransform(Transform);
		Block->RegisterComponent();
		return Block;
	};

	// Anonymous tilted mesh with a crest between the pawn and the low camera.
	auto* Bank = AddBlock(FTransform(FRotator(-60, 0, 0), FVector(-382, 0, 180), FVector(8, 16, 1.2)));
	if (!TestFalse(TEXT("The camera ray initially enters the bank"), ClearView())) return false;

	Step(1);
	const double FirstPitch = Pitch();
	Step(90);
	const double RaisedPitch = Pitch();
	TestTrue(TEXT("Bank clears feet, torso and head"), ClearView());
	TestTrue(TEXT("Pitch eases into a raised view"), FirstPitch < RaisedPitch && RaisedPitch > -OpenRotation.Pitch);
	TestTrue(TEXT("View stays oblique when the ridge only needs a partial lift"), RaisedPitch < 60.);
	TestTrue(TEXT("Zoom stays unchanged"), FMath::IsNearlyEqual(Boom->TargetArmLength, OpenDistance, .1f));
	TestTrue(TEXT("FOV stays unchanged"), FMath::IsNearlyEqual(Camera->FieldOfView, OpenFOV, .01f));
	TestTrue(TEXT("Heading stays unchanged"), FMath::IsNearlyEqual(Camera->GetComponentRotation().Yaw, OpenRotation.Yaw, .01));
	Step(90);
	TestTrue(TEXT("Holding still does not repeatedly lower the camera into the bank"), FMath::IsNearlyEqual(Pitch(), RaisedPitch, .1));

	Player->SetActorLocation(FVector(0, 1100, 0));
	Step(1);
	TestTrue(TEXT("Moving clear does not snap back"), Pitch() > -OpenRotation.Pitch + 1.);
	Step(120);
	TestTrue(TEXT("Recovered the selected view"), Camera->GetComponentRotation().Equals(OpenRotation, .1));
	TestTrue(TEXT("No obstruction after leaving the bank"), ClearView());

	Bank->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Player->SetActorLocation(FVector::ZeroVector);
	Step(60);
	TestTrue(TEXT("Camera-ignored geometry leaves the view alone"), Camera->GetComponentRotation().Equals(OpenRotation, .1));
	Bank->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Bank->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Step(60);
	TestTrue(TEXT("Walk-through scenery leaves the view alone"), Camera->GetComponentRotation().Equals(OpenRotation, .1));

	// A tree in front of the slope must not hide its collision from the camera probe.
	auto* Trunk = AddBlock(FTransform(FRotator::ZeroRotator, FVector(-120, 0, 150), FVector(.3, .6, 9)));
	Step(60);
	TestTrue(TEXT("An upright trunk alone does not lift the camera"), Camera->GetComponentRotation().Equals(OpenRotation, .1));
	Bank->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Step(60);
	TestTrue(TEXT("The camera still detects the slope behind a trunk"), FMath::IsNearlyEqual(Pitch(), RaisedPitch, .1));
	Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Step(1);
	TestTrue(TEXT("The bank is already clear as the trunk leaves frame"), ClearView());

	Player->CyclePlayerCameraMode();
	Step(120);
	TestTrue(TEXT("Switching modes clears residual lift in the unobstructed default view"), FMath::IsNearlyEqual(Pitch(), 60., .1));
	return true;
}

#endif
