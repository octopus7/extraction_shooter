#if WITH_DEV_AUTOMATION_TESTS

#include "BossTest/TentacleArm.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTentacleArmVelocityTest, "TunaSweeper.Combat.TentacleArmVelocity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTentacleArmVelocityTest::RunTest(const FString& Parameters)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>();
	TentacleArm::FRig Rig;
	Rig.Build(Mesh, 0);
	if (!TestNotNull(TEXT("Arm material"), Mesh->GetMaterial(0))) return false;
	TestEqual(TEXT("Only the arm uses the deformation material"), Mesh->GetMaterial(0)->GetName(), FString(TEXT("M_AbyssArm")));
	const auto& Vertices = Mesh->GetProcMeshSection(0)->ProcVertexBuffer;
	if (!TestTrue(TEXT("Arm has geometry"), !Vertices.IsEmpty())) return false;

	auto Pose = [&](uint64 Frame, double Bend)
	{
		FTransform Joints[TentacleArm::FrameCount];
		for (int32 I = 0; I < TentacleArm::FrameCount; ++I)
			Joints[I] = FTransform(FVector(15. * I + Bend, I * Bend, -I * Bend * .5));
		Rig.Pose(Mesh, MakeArrayView(Joints), Frame);
	};
	TArray<FVector> Previous;
	auto Matches = [&](bool bAtRest)
	{
		for (int32 I = 0; I < Vertices.Num(); ++I)
		{
			const auto& V = Vertices[I];
			const FVector Offset(V.UV2.X, V.UV2.Y, V.UV3.X);
			if (bAtRest ? !Offset.IsZero() : !(V.Position + Offset).Equals(Previous[I], .001)) return false;
		}
		return true;
	};
	Pose(10, 0.);
	TestTrue(TEXT("Initial pose has no motion"), Matches(true));
	for (const auto& V : Vertices) Previous.Add(V.Position);
	Pose(11, 1.);
	TestTrue(TEXT("Offsets reconstruct the preceding pose"), Matches(false));
	Pose(11, 2.);
	TestTrue(TEXT("A second update retains the preceding frame"), Matches(false));
	Pose(13, 3.);
	TestTrue(TEXT("Skipped frames discard stale offsets"), Matches(true));
	Pose(14, 4.);
	TestFalse(TEXT("Motion resumes after the gap"), Matches(true));
	Rig.ResetMotionHistory();
	Pose(14, 5.);
	TestTrue(TEXT("The frozen final pose leaves no motion"), Matches(true));
	return true;
}

#endif
