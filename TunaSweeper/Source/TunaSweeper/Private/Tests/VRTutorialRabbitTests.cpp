#if WITH_DEV_AUTOMATION_TESTS

#include "AI/VRTutorialRabbitEnemy.h"
#include "AI/VRTutorialRabbitWreck.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/BodySetup.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FVRTutorialRabbitTest, "TunaSweeper.Enemy.VRTutorialRabbit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FVRTutorialRabbitTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	Names.Add(TEXT("TorsoSplit"));
	Commands.Add(TEXT("Torso"));
	Names.Add(TEXT("FourSeveredLegs"));
	Commands.Add(TEXT("Legs"));
}

bool FVRTutorialRabbitTest::RunTest(const FString& Parameters)
{
	const bool bSplitTorso = Parameters == TEXT("Torso");
	UClass* Class = LoadClass<AVRTutorialRabbitEnemy>(nullptr, TEXT("/Script/TunaSweeper.VRTutorialRabbitEnemy"));
	if (!TestNotNull(TEXT("Enemy class resolves through an ordinary spawn profile class path"), Class)) return false;
	TestNotNull(TEXT("Sever spark system loads"), LoadObject<UNiagaraSystem>(nullptr,
		TEXT("/Game/Characters/VRTutorialRabbit/FX/NS_VRRabbit_SeverSparks.NS_VRRabbit_SeverSparks")));
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		World->RemoveFromRoot();
	};

	const FTransform SpawnPose(FRotator(0, 37, 0), FVector(230, -95, 72));
	auto* Rabbit = World->SpawnActorDeferred<AVRTutorialRabbitEnemy>(Class, SpawnPose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!TestNotNull(TEXT("Spawned a training enemy"), Rabbit)) return false;
	Rabbit->AutoPossessAI = EAutoPossessAI::Disabled;
	Rabbit->TorsoSplitChance = bSplitTorso ? 1.f : 0.f;
	Rabbit->FinishSpawning(SpawnPose);
	Rabbit->DispatchBeginPlay();
	TestTrue(TEXT("Placed training enemy has melee combat"), Rabbit->UsesMeleeAttack());

	const TCHAR* PartNames[] = { TEXT("BodyFront"), TEXT("BodyRear"), TEXT("Head"),
		TEXT("LegFrontL"), TEXT("LegFrontR"), TEXT("LegRearL"), TEXT("LegRearR") };
	TArray<UStaticMeshComponent*> Live;
	for (const TCHAR* Name : PartNames)
	{
		auto* Piece = FindObjectFast<UStaticMeshComponent>(Rabbit, FName(Name));
		if (!TestNotNull(Name, Piece) || !TestNotNull(Name, Piece->GetStaticMesh().Get())) return false;
		auto* Collision = Piece->GetStaticMesh()->GetBodySetup();
		TestTrue(TEXT("Each modular part has simple collision for the wreck"), Collision && Collision->AggGeom.GetElementCount() > 0);
		Live.Add(Piece);
	}
	Rabbit->GetCharacterMovement()->Velocity = FVector(230, 0, 0);
	static_cast<AActor*>(Rabbit)->Tick(.1f);
	const double Swing = Live[3]->GetRelativeRotation().Pitch;
	TestTrue(TEXT("Moving robot swings both diagonal pairs in opposite phases"),
		FMath::Abs(Swing) > 1. && FMath::IsNearlyEqual(Swing, Live[6]->GetRelativeRotation().Pitch) &&
		FMath::IsNearlyEqual(-Swing, Live[4]->GetRelativeRotation().Pitch) && FMath::IsNearlyEqual(-Swing, Live[5]->GetRelativeRotation().Pitch));

	TArray<FTransform> DeathPose;
	for (UStaticMeshComponent* Part : Live) DeathPose.Add(Part->GetComponentTransform());
	TestTrue(TEXT("Nonlethal hit leaves the assembly intact"), Rabbit->TakeDamage(1.f, FDamageEvent(), nullptr, nullptr) > 0.f && !Rabbit->IsDead());
	Rabbit->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestTrue(TEXT("Base enemy records lethal damage"), Rabbit->IsDead());
	TestEqual(TEXT("Duplicate hits cannot spawn another death"), Rabbit->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr), 0.f);

	TActorIterator<ATunaSweeperLootContainerActor> Loot(World);
	TestTrue(TEXT("Death produces the ordinary training armor container"), Loot && Loot->GetContainerDefinitionId() == 7002 && Loot->GetContentsId() == 8053);
	TActorIterator<AVRTutorialRabbitWreck> Wrecks(World);
	if (!TestTrue(TEXT("Physical wreck survives enemy deletion"), !!Wrecks)) return false;
	AVRTutorialRabbitWreck* Wreck = *Wrecks;
	++Wrecks;
	TestFalse(TEXT("Only one wreck per kill"), !!Wrecks);
	Wreck->DispatchBeginPlay();
	TestTrue(TEXT("Wreck has bounded lifetime"), Wreck->GetLifeSpan() > 0.f);

	const int32 Parents[] = { 0, 0, 0, 0, 0, 1, 1 };
	const TCHAR* Cuts[] = { TEXT(""), TEXT("CutSpine"), TEXT("CutNeck"), TEXT("CutHipFL"), TEXT("CutHipFR"), TEXT("CutHipRL"), TEXT("CutHipRR") };
	TArray<UStaticMeshComponent*> Debris;
	UMaterialInstanceDynamic* Heated = nullptr;
	for (int32 Index = 0; Index < Live.Num(); ++Index)
	{
		auto* Piece = FindObjectFast<UStaticMeshComponent>(Wreck, FName(PartNames[Index]));
		if (!TestNotNull(PartNames[Index], Piece)) return false;
		Debris.Add(Piece);
		TestTrue(TEXT("Wreck starts at the part's animated world pose"), Piece->GetComponentTransform().Equals(DeathPose[Index], .01));
		const bool bCut = bSplitTorso ? Index == 1 || Index == 2 : Index >= 3;
		if (Index == 0 || bCut)
		{
			TestTrue(TEXT("Every separated rigid body receives launch velocity"),
				!Piece->GetAttachParent() && Piece->IsSimulatingPhysics() && Piece->GetPhysicsLinearVelocity().Z > 0);
		}
		else
		{
			TestNotNull(TEXT("Unbroken part remains attached to the chassis section"), Piece->GetAttachParent());
		}
		if (Index == 0) continue;
		auto* Parent = Debris[Parents[Index]];
		const int32 ParentSlot = Parent->GetMaterialIndex(Cuts[Index]);
		const int32 ChildSlot = Piece->GetMaterialIndex(Cuts[Index]);
		if (!TestTrue(TEXT("Both sides of every joint expose a named cap"), ParentSlot != INDEX_NONE && ChildSlot != INDEX_NONE)) return false;
		auto* ParentCap = Cast<UMaterialInstanceDynamic>(Parent->GetMaterial(ParentSlot));
		auto* ChildCap = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(ChildSlot));
		if (bCut)
		{
			if (!TestNotNull(TEXT("Cut is heated"), ChildCap)) return false;
			TestTrue(TEXT("Matching cut faces share full heat"), ParentCap == ChildCap && FMath::IsNearlyEqual(ChildCap->K2_GetScalarParameterValue(TEXT("Heat")), 1.f));
			Heated = ChildCap;
		}
		else
		{
			TestTrue(TEXT("Intact joints retain both cold materials"), !ParentCap && !ChildCap);
		}
	}
	static_cast<AActor*>(Wreck)->Tick(3.f);
	TestTrue(TEXT("The exposed metal cools before the wreck expires"), Heated && FMath::IsNearlyZero(Heated->K2_GetScalarParameterValue(TEXT("Heat"))));
	return true;
}

#endif
