#include "AI/VRTutorialRabbitEnemy.h"

#include "AI/TunaSweeperEnemyAIController.h"
#include "AI/VRTutorialRabbitWreck.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Subsystem/TunaSweeperEnemySpawnSubsystem.h"
#include "Tutorial/VRTutorialLootCarton.h"

namespace VRTutorialRabbit
{
	enum EPart : int32 { BodyFront, BodyRear, Head, LegFrontL, LegFrontR, LegRearL, LegRearR, PartCount };

	struct FPart
	{
		const TCHAR* Name;
		EPart Parent;
		const TCHAR* CutSlot;
		float GaitSign;
	};

	// Each mesh is local to its own joint. Parents precede their children for physics assembly.
	const FPart Parts[PartCount] = {
		{ TEXT("BodyFront"), BodyFront, nullptr,           0 },
		{ TEXT("BodyRear"),  BodyFront, TEXT("CutSpine"),  0 },
		{ TEXT("Head"),      BodyFront, TEXT("CutNeck"),   0 },
		{ TEXT("LegFrontL"), BodyFront, TEXT("CutHipFL"),  1 },
		{ TEXT("LegFrontR"), BodyFront, TEXT("CutHipFR"), -1 },
		{ TEXT("LegRearL"),  BodyRear,  TEXT("CutHipRL"), -1 },
		{ TEXT("LegRearR"),  BodyRear,  TEXT("CutHipRR"),  1 },
	};

	struct FChassis
	{
		const TCHAR* MeshPackagePrefix;
		float CapsuleRadius;
		float CapsuleHalfHeight;
		float StrideLength;
		FVector PivotFromFloor[PartCount];
	};

	const FChassis& GetChassis(bool bCompact)
	{
		static const FChassis Tall = {
			TEXT("/Game/Characters/VRTutorialRabbit/Meshes/SM_VRRabbit_"), 54.f, 72.f, 92.f,
			{ {0, 0, 65}, {0, 0, 65}, {36, 0, 76}, {28, -24, 65}, {28, 24, 65}, {-30, -24, 64}, {-30, 24, 64} }
		};
		static const FChassis Compact = {
			TEXT("/Game/Characters/VRTutorialRabbit/Compact/Meshes/SM_VRRabbitCompact_"), 47.f, 49.f, 52.f,
			{ {0, 0, 35}, {0, 0, 35}, {28, 0, 49}, {22, -32, 35}, {22, 32, 35}, {-23, -32, 34}, {-23, 32, 34} }
		};
		return bCompact ? Compact : Tall;
	}

	const FName HeatParameter(TEXT("Heat"));
	const FName DefaultCombatProfile(TEXT("enemy.melee_lumberjack"));
}

AVRTutorialRabbitEnemy::AVRTutorialRabbitEnemy()
	: AVRTutorialRabbitEnemy(false)
{
}

ACompactVRTutorialRabbitEnemy::ACompactVRTutorialRabbitEnemy()
	: Super(true)
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool ACompactVRTutorialRabbitEnemy::IsChassisCursorHit(const AActor* Target, const UPrimitiveComponent* Component)
{
	const auto* Rabbit = Cast<ACompactVRTutorialRabbitEnemy>(Target);
	return Rabbit && !Rabbit->IsDead() && Component == Rabbit->GetCapsuleComponent();
}

AVRTutorialRabbitEnemy::AVRTutorialRabbitEnemy(bool bUseCompactChassis)
	: bCompactChassis(bUseCompactChassis)
{
	using namespace VRTutorialRabbit;
	const FChassis& Chassis = GetChassis(bCompactChassis);
	GetCapsuleComponent()->InitCapsuleSize(Chassis.CapsuleRadius, Chassis.CapsuleHalfHeight);
	VisualMesh->SetVisibility(false);
	VisualMesh->SetHiddenInGame(true);
	ForwardMarkerMesh->SetVisibility(false);
	ForwardMarkerMesh->SetHiddenInGame(true);

	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Parts[Index].Name);
		Part->SetupAttachment(GetRootComponent());
		Part->SetRelativeLocation(Chassis.PivotFromFloor[Index] - FVector(0, 0, Chassis.CapsuleHalfHeight));
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		RobotParts.Add(Part);
	}

	FTunaSweeperEnemyCombatProfile Profile;
	Profile.AttackMode = ETunaSweeperEnemyAttackMode::Melee;
	Profile.Role = ETunaSweeperEnemyCombatRole::Melee;
	Profile.MovementSpeed = 260.f;
	ConfigureCombatProfile(Profile, TunaSweeperFactionIds::Enemy, NAME_None, INDEX_NONE);
	EnemyId = TEXT("enemy.vr_tutorial_rabbit");
	ExperienceValue = 0;
	DropContainerDefinitionId = 7002;
	DropContentsId = 8053;
	bSpawnDeathStrawberryBurst = false;
	SeverSparks = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(
		TEXT("/Game/Characters/VRTutorialRabbit/FX/NS_VRRabbit_SeverSparks.NS_VRRabbit_SeverSparks")));
}

void AVRTutorialRabbitEnemy::ConfigureTrainingEncounter(int32 ArmorContentsId)
{
	LootContainerClass = AVRTutorialLootCarton::StaticClass();
	LootDropGroundOffset = 0.f;
	ConfigureSpawnData({}, TEXT("enemy.vr_tutorial_rabbit"), AVRTutorialLootCarton::DefinitionId, ArmorContentsId, 30.f, 0);
}

void AVRTutorialRabbitEnemy::LoadRobotMeshes()
{
	using namespace VRTutorialRabbit;
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		if (RobotParts[Index]->GetStaticMesh()) continue;
		const TCHAR* Name = Parts[Index].Name;
		const FString Package = FString(GetChassis(bCompactChassis).MeshPackagePrefix) + Name;
		const FString ObjectPath = Package + TEXT(".") + FPackageName::GetShortName(Package);
		RobotParts[Index]->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *ObjectPath));
	}
}

void AVRTutorialRabbitEnemy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadRobotMeshes();
}

void AVRTutorialRabbitEnemy::BeginPlay()
{
	LoadRobotMeshes();
	// Directly placed enemies use the same data-driven defaults as the raid spawn profile.
	if (GetCombatProfileId().IsNone() && GetGameInstance())
	{
		auto* Spawns = GetGameInstance()->GetSubsystem<UTunaSweeperEnemySpawnSubsystem>();
		FTunaSweeperEnemyCombatProfile Profile;
		if (Spawns && Spawns->TryGetEnemyCombatProfile(VRTutorialRabbit::DefaultCombatProfile, Profile))
		{
			ConfigureCombatProfile(Profile, FactionComponent->GetFactionId(), FactionComponent->GetSquadId(), FactionComponent->GetSquadSlot());
		}
	}
	Super::BeginPlay();
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	AlertIndicatorMesh->SetRelativeLocation(FVector(0, 0, HalfHeight + 24.f));
	EnemyStatusBubbleWidgetComponent->SetRelativeLocation(FVector(0, 0, HalfHeight + 44.f));
}

bool AVRTutorialRabbitEnemy::IsStandardCombatSuppressed() const
{
	return bTrainingPaused || Super::IsStandardCombatSuppressed();
}

void AVRTutorialRabbitEnemy::SetTrainingPaused(bool bPaused)
{
	if (bTrainingPaused == bPaused || IsDead()) return;
	bTrainingPaused = bPaused;
	if (auto* AI = Cast<ATunaSweeperEnemyAIController>(GetController()))
		AI->SetMeleeSimulationPaused(bPaused);
	auto* Movement = GetCharacterMovement();
	if (bPaused)
	{
		bMovementTickedBeforePause = Movement->IsComponentTickEnabled();
		Movement->StopMovementImmediately();
		ConsumeMovementInputVector();
	}
	Movement->SetComponentTickEnabled(!bPaused && bMovementTickedBeforePause);
}

void AVRTutorialRabbitEnemy::Tick(float DeltaSeconds)
{
	using namespace VRTutorialRabbit;
	if (bTrainingPaused && !IsDead()) return;
	Super::Tick(DeltaSeconds);
	if (IsDead() || GetNetMode() == NM_DedicatedServer) return;
	const float Speed = GetVelocity().Size2D();
	if (Speed < 1.f && GaitWeight == 0.f) return;

	// Diagonal legs share their phase and settle back to rest at a stop.
	GaitPhase = FMath::Fmod(GaitPhase + Speed * DeltaSeconds * UE_TWO_PI / GetChassis(bCompactChassis).StrideLength, UE_TWO_PI);
	GaitWeight = FMath::FInterpConstantTo(GaitWeight, FMath::Clamp(Speed / 140.f, 0.f, 1.f), DeltaSeconds, 7.f);
	const float Swing = 20.f * GaitWeight * FMath::Sin(GaitPhase);
	for (int32 Index = LegFrontL; Index < PartCount; ++Index)
	{
		RobotParts[Index]->SetRelativeRotation(FRotator(Swing * Parts[Index].GaitSign, 0, 0));
	}
}

void AVRTutorialRabbitEnemy::OnDeathPresentationStarted()
{
	Super::OnDeathPresentationStarted();
	if (GetNetMode() == NM_DedicatedServer) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	if (auto* Wreck = GetWorld()->SpawnActor<AVRTutorialRabbitWreck>(AVRTutorialRabbitWreck::StaticClass(), GetActorTransform(), Params))
	{
		const bool bSplitTorso = TorsoSplitChance >= 1.f || FMath::FRand() < TorsoSplitChance;
		Wreck->BreakApart(RobotParts, bSplitTorso, SeverSparks.LoadSynchronous());
	}
}

AVRTutorialRabbitWreck::AVRTutorialRabbitWreck()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("WreckOrigin"));
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 5.f;
}

void AVRTutorialRabbitWreck::BreakApart(TConstArrayView<TObjectPtr<UStaticMeshComponent>> Sources, bool bSplitTorso, UNiagaraSystem* Sparks)
{
	using namespace VRTutorialRabbit;
	UStaticMeshComponent* Pieces[PartCount] = {};
	int32 GroupRoots[PartCount] = {};
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		const FPart& Spec = Parts[Index];
		const bool bSeverJoint = bSplitTorso ? Index == BodyRear || Index == Head : Index >= LegFrontL;
		GroupRoots[Index] = Index == BodyFront || bSeverJoint ? Index : GroupRoots[Spec.Parent];

		UStaticMeshComponent* Source = Sources[Index];
		auto* Piece = NewObject<UStaticMeshComponent>(this, Spec.Name, RF_Transient);
		Pieces[Index] = Piece;
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCollisionObjectType(ECC_PhysicsBody);
		Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
		Piece->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Piece->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		Piece->SetStaticMesh(Source->GetStaticMesh());
		for (int32 Slot = 0; Slot < Source->GetNumOverrideMaterials(); ++Slot)
		{
			Piece->SetMaterial(Slot, Source->GetMaterial(Slot));
		}
		Piece->SetWorldTransform(Source->GetComponentTransform());
		AddInstanceComponent(Piece);
		Piece->RegisterComponent();

		if (GroupRoots[Index] == Index)
		{
			Piece->SetSimulatePhysics(true);
		}
		else
		{
			const FAttachmentTransformRules WeldAtPose(EAttachmentRule::KeepWorld, true);
			Piece->AttachToComponent(Pieces[GroupRoots[Index]], WeldAtPose);
		}
		if (bSeverJoint)
		{
			HeatCut(*Pieces[Spec.Parent], Spec.CutSlot);
			HeatCut(*Piece, Spec.CutSlot);
			if (Sparks)
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(Sparks, Piece, NAME_None, FVector::ZeroVector,
					FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true, true, ENCPoolMethod::AutoRelease);
			}
		}
	}

	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		if (GroupRoots[Index] != Index) continue;
		FVector Outward = Sources[Index]->GetRelativeLocation().GetSafeNormal2D();
		if (Index == BodyFront) Outward = bSplitTorso ? FVector::ForwardVector : FVector::ZeroVector;
		if (Index == BodyRear) Outward = -FVector::ForwardVector;
		const bool bTorso = Index == BodyFront || Index == BodyRear;
		const float HorizontalSpeed = bTorso ? FMath::FRandRange(65.f, 150.f) : FMath::FRandRange(240.f, 425.f);
		FVector Velocity = GetActorQuat().RotateVector(Outward.RotateAngleAxis(FMath::FRandRange(-15.f, 15.f), FVector::UpVector)) * HorizontalSpeed;
		Velocity.Z += bTorso ? FMath::FRandRange(110.f, 185.f) : FMath::FRandRange(230.f, 345.f);
		Pieces[Index]->SetPhysicsLinearVelocity(Velocity);
		Pieces[Index]->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * (bTorso ? 115.f : FMath::FRandRange(240.f, 520.f)));
	}
}

void AVRTutorialRabbitWreck::HeatCut(UStaticMeshComponent& Part, FName Slot)
{
	const int32 Index = Part.GetMaterialIndex(Slot);
	if (Index == INDEX_NONE) return;
	if (!HotCut)
	{
		HotCut = UMaterialInstanceDynamic::Create(Part.GetMaterial(Index), this);
		if (!HotCut) return;
		HotCut->SetScalarParameterValue(VRTutorialRabbit::HeatParameter, 1.f);
	}
	Part.SetMaterial(Index, HotCut);
}

void AVRTutorialRabbitWreck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AgeSeconds += DeltaSeconds;
	const float Heat = 1.f - FMath::SmoothStep(0.3f, 2.8f, AgeSeconds);
	if (HotCut) HotCut->SetScalarParameterValue(VRTutorialRabbit::HeatParameter, Heat);
	if (Heat <= 0.f) SetActorTickEnabled(false);
}
