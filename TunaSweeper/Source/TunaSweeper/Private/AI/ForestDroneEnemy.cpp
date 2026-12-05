#include "AI/ForestDroneEnemy.h"

#include "AI/ForestDroneSmokePuff.h"
#include "AIController.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Effect/TunaSweeperLocalExplosionEffectActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"
#include "TunaSweeperCollisionChannels.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapon/ForestDroneLaserPod.h"

namespace
{
	constexpr float ScanInterval = 0.25f;
	constexpr float CrashHullRadius = 36.f;
	constexpr float CrashExplosionRadius = 84.f;
	constexpr float CrashSmokeInterval = 0.085f;

	struct FRotorMount
	{
		const TCHAR* Name;
		FVector Offset;
		bool bReversed;
	};

	const FRotorMount RotorMounts[] = {
		{TEXT("FrontLeftRotor"),  FVector( 32, -38, 7), false},
		{TEXT("FrontRightRotor"), FVector( 32,  38, 7), true},
		{TEXT("RearLeftRotor"),   FVector(-32, -38, 7), true},
		{TEXT("RearRightRotor"),  FVector(-32,  38, 7), false}
	};

	void ConfigureVisual(UStaticMeshComponent& Mesh)
	{
		Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh.SetGenerateOverlapEvents(false);
		Mesh.SetCanEverAffectNavigation(false);
	}

	bool IsGroundImpact(const FHitResult& Hit, const FVector& Velocity)
	{
		return Hit.bBlockingHit && Velocity.Z <= 0.f && Hit.ImpactNormal.Z >= 0.45f;
	}
}

AForestDroneEnemy::AForestDroneEnemy()
{
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;
	bUsesItemWeapon = false;
	bSpawnDeathStrawberryBurst = false;
	MaxHealth = 36.f;
	FootstepNoiseLoudness = 0.f;

	// The swept sphere protects the rotor tips in flight. Shots and the aiming cursor
	// use the shallow chassis box, so empty space below the aircraft stays shootable.
	GetCapsuleComponent()->InitCapsuleSize(70.f, 70.f);
	GetCapsuleComponent()->SetCanEverAffectNavigation(false);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile, ECR_Ignore);
	ChassisHitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("ChassisHitBox"));
	ChassisHitBox->SetupAttachment(RootComponent);
	ChassisHitBox->InitBoxExtent(FVector(51.f, 56.f, 12.f));
	ChassisHitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ChassisHitBox->SetCollisionObjectType(ECC_Pawn);
	ChassisHitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	ChassisHitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ChassisHitBox->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile, ECR_Block);
	ChassisHitBox->SetGenerateOverlapEvents(false);
	ChassisHitBox->SetCanEverAffectNavigation(false);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->DefaultLandMovementMode = MOVE_Flying;
	Movement->DefaultWaterMovementMode = MOVE_Flying;
	Movement->bRunPhysicsWithNoController = true;
	Movement->bRequestedMoveUseAcceleration = false;
	Movement->BrakingDecelerationFlying = 650.f;
	Movement->MaxStepHeight = 0.f;
	Movement->GravityScale = 0.f;
	VisualMesh->SetVisibility(false);
	ForwardMarkerMesh->SetVisibility(false);
	DroneBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DroneBody"));
	DroneBody->SetupAttachment(RootComponent);
	ConfigureVisual(*DroneBody);
	for (const FRotorMount& Mount : RotorMounts)
	{
		UStaticMeshComponent* Rotor = CreateDefaultSubobject<UStaticMeshComponent>(Mount.Name);
		Rotor->SetupAttachment(DroneBody);
		Rotor->SetRelativeLocation(Mount.Offset);
		ConfigureVisual(*Rotor);
		Rotors.Add(Rotor);
	}

	WeaponPodMount = CreateDefaultSubobject<UChildActorComponent>(TEXT("WeaponPodMount"));
	WeaponPodMount->SetupAttachment(DroneBody);
	WeaponPodMount->SetRelativeLocation(FVector(4.f, 0.f, -5.5f));
	WeaponPodClass = AForestDroneLaserPod::StaticClass();
	WeaponPodMount->SetChildActorClass(WeaponPodClass);

	CrashSparks = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("CrashSparks"));
	CrashSparks->SetupAttachment(DroneBody);
	CrashSparks->SetRelativeLocation(FVector(18, 24, 11));
	CrashSparks->SetRelativeScale3D(FVector(1.f));
	CrashSparks->SetAutoActivate(false);
	CrashSparks->SetCanEverAffectNavigation(false);

	CrashDischarge = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CrashDischarge"));
	CrashDischarge->SetupAttachment(DroneBody);
	CrashDischarge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrashDischarge->SetGenerateOverlapEvents(false);
	CrashDischarge->SetCanEverAffectNavigation(false);
	CrashDischarge->SetCastShadow(false);
	CrashDischarge->SetReceivesDecals(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ArcGlow(
		TEXT("/Game/Characters/CombatPatterns/Materials/M_CP_Glow.M_CP_Glow"));
	CrashDischarge->SetMaterial(0, ArcGlow.Object);
}

void AForestDroneEnemy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	DroneBody->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Characters/ForestDrone/SM_ForestDrone_Body.SM_ForestDrone_Body")));
	UStaticMesh* StandardRotor = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Characters/ForestDrone/SM_ForestDrone_Rotor.SM_ForestDrone_Rotor"));
	UStaticMesh* ReverseRotor = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Characters/ForestDrone/SM_ForestDrone_Rotor_Reverse.SM_ForestDrone_Rotor_Reverse"));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(RotorMounts); ++Index)
		Rotors[Index]->SetStaticMesh(RotorMounts[Index].bReversed ? ReverseRotor : StandardRotor);
	if (WeaponPodMount->GetChildActorClass() != WeaponPodClass)
		WeaponPodMount->SetChildActorClass(WeaponPodClass);
}

void AForestDroneEnemy::BeginPlay()
{
	Super::BeginPlay();
	PatrolOrigin = GetActorTransform();
	GetCharacterMovement()->MaxFlySpeed = GetCombatProfile().MovementSpeed;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	WeaponPodMount->OnChildActorCreated().AddUObject(
		VisionSubjectComponent.Get(), &UTunaSweeperVisionSubjectComponent::AddLinkedActor);
	VisionSubjectComponent->AddLinkedActor(WeaponPodMount->GetChildActor());
	CrashSparks->SetTemplate(LoadObject<UParticleSystem>(nullptr,
		TEXT("/Game/Interaction/PowerFacility/P_PowerFacility_Sparks.P_PowerFacility_Sparks")));
}

void AForestDroneEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		if (bCrashing) UpdateCrash(DeltaSeconds);
		return;
	}
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(RotorMounts); ++Index)
	{
		const float Angle = DeltaSeconds * (RotorMounts[Index].bReversed ? -1530.f : 1530.f);
		Rotors[Index]->AddLocalRotation(FRotator(0.f, Angle, 0.f));
	}
	if (!HasAuthority()) return;
	UpdateFlight(DeltaSeconds);
	AForestDroneLaserPod* Pod = Cast<AForestDroneLaserPod>(WeaponPodMount->GetChildActor());
	if (!Pod) return;

	ScanDelay -= DeltaSeconds;
	if (ScanDelay <= 0.f)
	{
		ScanDelay = ScanInterval;
		AActor* VisibleTarget = FindVisibleTarget(*Pod);
		if (VisibleTarget && VisibleTarget != TrackedTarget.Get())
			AlertUntil = GetWorld()->GetTimeSeconds() + GetCombatProfile().AlertSeconds;
		TrackedTarget = VisibleTarget;
	}
	AActor* Target = TrackedTarget.Get();
	const FVector LookDirection = Target ? Target->GetActorLocation() - GetActorLocation() : GetVelocity();
	if (!LookDirection.GetSafeNormal2D().IsNearlyZero())
	{
		const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, LookDirection.Rotation().Yaw,
			GetCombatProfile().TurnSpeedDegreesPerSecond * DeltaSeconds);
		SetActorRotation(FRotator(0.f, Yaw, 0.f));
	}
	const double DesiredPitch = Target
		? (Target->GetActorLocation() - WeaponPodMount->GetComponentLocation()).Rotation().Pitch : 0.0;
	const float Pitch = FMath::FInterpConstantTo(WeaponPodMount->GetRelativeRotation().Pitch,
		FMath::Clamp(DesiredPitch, -85.0, 75.0), DeltaSeconds, 150.f);
	WeaponPodMount->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
	if (Target && GetWorld()->GetTimeSeconds() >= AlertUntil && Pod->IsReadyToFire())
		TryFireProjectileAt(Target);
}

void AForestDroneEnemy::UpdateFlight(float DeltaSeconds)
{
	FlightSeconds += DeltaSeconds;
	const float Phase = FlightSeconds * 0.4f;
	const FVector Offset(FMath::Sin(Phase), 0.42f * FMath::Sin(2.f * Phase), 0.f);
	FVector Goal = PatrolOrigin.GetLocation() + PatrolOrigin.TransformVectorNoScale(Offset * PatrolRadius);
	const FVector Here = GetActorLocation();
	const FVector Probe(Goal.X, Goal.Y, Here.Z + 25.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ForestDronePatrol), false, this);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, Probe, Probe - FVector(0, 0, HoverHeight + 800.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) && Floor.ImpactNormal.Z >= 0.55f)
		Goal.Z = Floor.ImpactPoint.Z + HoverHeight;
	Goal.Z += 7.f * FMath::Sin(FlightSeconds * 2.f);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	FVector Velocity = ((Goal - Here) * 1.8f).GetClampedToMaxSize(Movement->MaxFlySpeed);
	const FCollisionShape Hull = FCollisionShape::MakeSphere(GetCapsuleComponent()->GetScaledCapsuleRadius());
	FHitResult Obstacle;
	if (!Velocity.IsNearlyZero() && GetWorld()->SweepSingleByChannel(Obstacle, Here, Here + Velocity * 0.45f,
		FQuat::Identity, ECC_Pawn, Hull, Query))
	{
		const FVector Slide = FVector::VectorPlaneProject(Velocity, Obstacle.Normal);
		if (Slide.SizeSquared() < Velocity.SizeSquared() * 0.1f && FMath::Abs(Obstacle.Normal.Z) < 0.5f)
			Velocity = FVector::CrossProduct(FVector::UpVector, Obstacle.Normal).GetSafeNormal() * Velocity.Size() * 0.6f;
		else
			Velocity = Slide;
	}
	Movement->RequestDirectMove(Velocity, false);
}

bool AForestDroneEnemy::CanEngage(const AActor* Target, const AForestDroneLaserPod& Pod) const
{
	const UWorld* World = GetWorld();
	const UTunaSweeperFactionSubsystem* Factions = World->GetSubsystem<UTunaSweeperFactionSubsystem>();
	if (!Factions || !Factions->CanTargetActor(this, Target)) return false;
	if (const auto* Player = Cast<ATunaSweeperTopDownCharacter>(Target); Player && Player->IsDead()) return false;
	if (const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(Target); Enemy && Enemy->IsDead()) return false;
	const FVector End = Target->GetActorLocation();
	if (FVector::DistSquared(GetActorLocation(), End) > FMath::Square(GetCombatProfile().TrackingRange)) return false;
	const FVector Start = Pod.GetMuzzleLocation();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ForestDroneSight), false, this);
	Query.AddIgnoredActor(&Pod);
	for (const ECollisionChannel Channel : {ECC_Visibility, TunaSweeperCollisionChannels::Projectile})
	{
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Start, End, Channel, Query) && Hit.GetActor() != Target)
			return false;
	}
	return true;
}

AActor* AForestDroneEnemy::FindVisibleTarget(const AForestDroneLaserPod& Pod) const
{
	const UTunaSweeperFactionSubsystem* Factions = GetWorld()->GetSubsystem<UTunaSweeperFactionSubsystem>();
	if (!Factions) return nullptr;
	TArray<AActor*> Hostiles;
	Factions->GetActorsWithAttitude(this, ETunaSweeperFactionAttitude::Hostile, Hostiles);
	AActor* Closest = nullptr;
	double BestDistance = FMath::Square(GetCombatProfile().TrackingRange);
	for (AActor* Candidate : Hostiles)
	{
		const double Distance = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
		if (Distance <= BestDistance && CanEngage(Candidate, Pod))
		{
			Closest = Candidate;
			BestDistance = Distance;
		}
	}
	return Closest;
}

ETunaSweeperEnemyFireResult AForestDroneEnemy::TryFireProjectileAt(AActor* Target)
{
	AForestDroneLaserPod* Pod = Cast<AForestDroneLaserPod>(WeaponPodMount->GetChildActor());
	if (!HasAuthority() || IsStandardCombatSuppressed() || !Pod || !CanEngage(Target, *Pod))
		return ETunaSweeperEnemyFireResult::Blocked;
	if (!Pod->IsReadyToFire()) return ETunaSweeperEnemyFireResult::Cooldown;
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	if (!ToTarget.GetSafeNormal2D().IsNearlyZero() &&
		FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, ToTarget.Rotation().Yaw)) >
			GetCombatProfile().AttackFacingToleranceDegrees)
		return ETunaSweeperEnemyFireResult::Blocked;
	return Pod->TryFire(*this, Target->GetActorLocation())
		? ETunaSweeperEnemyFireResult::Fired : ETunaSweeperEnemyFireResult::Blocked;
}

void AForestDroneEnemy::StartDeathSequence()
{
	TrackedTarget.Reset();
	ChassisHitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The gameplay hitbox is gone. A smaller swept hull represents the tilted airframe
	// contacting scenery, allowing bullets and pawns to pass the defeated drone.
	UCapsuleComponent* Hull = GetCapsuleComponent();
	Hull->SetCapsuleSize(CrashHullRadius, CrashHullRadius);
	Hull->SetGenerateOverlapEvents(false);
	Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hull->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Hull->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Hull->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	bCrashing = true;
	CrashHeading = GetActorRotation().Yaw;
	CrashVelocity = GetCharacterMovement()->GetLastUpdateVelocity() * 0.5f + GetActorForwardVector() * 80.f;
	CrashVelocity.Z = 18.f;
	UpdateCrashDischarge();
	EmitCrashSmoke(true);
	NextSmokeTime = CrashSmokeInterval;
	CrashSparks->ActivateSystem(true);
}

void AForestDroneEnemy::EmitCrashSmoke(bool bIgnition)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const FVector Motor = DroneBody->GetComponentTransform().TransformPosition(FVector(-34.f, -19.f, 8.f));
	auto* Puff = GetWorld()->SpawnActor<AForestDroneSmokePuff>(Motor, FRotator::ZeroRotator);
	if (bIgnition && Puff && CrashArcLight)
		Puff->IlluminateEdge(CrashArcLight->GetComponentLocation());
}

void AForestDroneEnemy::UpdateCrash(float DeltaSeconds)
{
	// Short steps preserve the turn into the dive and sweep against thin geometry on long frames.
	const FVector Forward = FRotator(0.f, CrashHeading, 0.f).Vector();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	for (float Remaining = DeltaSeconds; Remaining > UE_KINDA_SMALL_NUMBER && bCrashing;)
	{
		const float Step = FMath::Min(Remaining, 1.f / 30.f);
		Remaining -= Step;
		CrashSeconds += Step;
		const float Dive = FMath::SmoothStep(0.55f, 1.25f, CrashSeconds);
		const float Wobble = FMath::Sin(CrashSeconds * 8.f);
		const float Yaw = CrashHeading + 16.f * FMath::Sin(CrashSeconds * 4.5f);
		const float Pitch = FMath::Lerp(-3.f + Wobble * 15.f, -73.f, Dive);
		const float Roll = FMath::Lerp(38.f, 12.f, Dive) * Wobble;
		SetActorRotation(FRotator(Pitch, Yaw, Roll));
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(RotorMounts); ++Index)
		{
			// One damaged rotor stalls first as the remaining props coast down.
			const float Spin = FMath::Max(0.f, 1.f - CrashSeconds * (Index == 0 ? 2.8f : 0.7f));
			Rotors[Index]->AddLocalRotation(FRotator(0.f, Step * Spin * (RotorMounts[Index].bReversed ? -1530.f : 1530.f), 0.f));
		}
		const FVector DesiredHorizontal = Forward * FMath::Lerp(95.f, 150.f, Dive) +
			Right * Wobble * FMath::Lerp(115.f, 22.f, Dive);
		CrashVelocity.X = FMath::FInterpTo(CrashVelocity.X, DesiredHorizontal.X, Step, 5.f);
		CrashVelocity.Y = FMath::FInterpTo(CrashVelocity.Y, DesiredHorizontal.Y, Step, 5.f);
		CrashVelocity.Z = FMath::Max(-850.0, CrashVelocity.Z - Step * FMath::Lerp(80.f, 650.f, Dive));

		const FVector Delta = CrashVelocity * Step;
		FHitResult Hit;
		AddActorWorldOffset(Delta, true, &Hit);
		if (Hit.bBlockingHit && !IsGroundImpact(Hit, CrashVelocity))
		{
			// Shed velocity into a wall or tree and continue falling alongside it.
			CrashVelocity = FVector::VectorPlaneProject(CrashVelocity, Hit.Normal);
			const FVector Slide = FVector::VectorPlaneProject(Delta * (1.f - Hit.Time), Hit.Normal);
			AddActorWorldOffset(Slide, true, &Hit);
		}
		if (CrashSeconds >= NextSmokeTime)
		{
			EmitCrashSmoke();
			NextSmokeTime += CrashSmokeInterval;
		}
		if (IsGroundImpact(Hit, CrashVelocity))
			FinishCrash(&Hit);
		else if (CrashSeconds >= 8.f)
			FinishCrash(nullptr); // Falling out of the level has no impact effect.
	}
	if (bCrashing) UpdateCrashDischarge();
}

void AForestDroneEnemy::FinishCrash(const FHitResult* GroundHit)
{
	bCrashing = false;
	CrashDischarge->ClearAllMeshSections();
	if (CrashArcLight)
	{
		CrashArcLight->DestroyComponent();
		CrashArcLight = nullptr;
	}
	CrashSparks->DeactivateSystem();
	if (GroundHit)
	{
		const FTransform Impact(FRotator::ZeroRotator, GroundHit->ImpactPoint);
		auto* Explosion = GetWorld()->SpawnActorDeferred<ATunaSweeperLocalExplosionEffectActor>(
			ATunaSweeperLocalExplosionEffectActor::StaticClass(), Impact, this, this,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Explosion)
		{
			// The barrel actor starts its one-shot Niagara in BeginPlay. Size it before that burst.
			Explosion->ConfigureExplosion(CrashExplosionRadius, 0.65f);
			Explosion->FinishSpawning(Impact);
		}
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr,
			TEXT("/Game/Audio/Imported/SW_barrel_explosion.SW_barrel_explosion")))
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GroundHit->ImpactPoint, 0.5f);
	}
	FinalizeDeath();
}
