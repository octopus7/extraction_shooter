#include "Weapon/TunaSweeperProjectile.h"
#include "WaveDefense/WaveDefenseFacility.h"
#include "Component/TunaSweeperBurnComponent.h"

#include "AI/TunaSweeperEnemyCharacter.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Components/CapsuleComponent.h"
#include "AI/TunaSweeperRollingBomberSpawner.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Effect/TunaSweeperProjectileHitBurstActor.h"
#include "Scenario/TrailerGameMode.h"
#include "Effect/TunaSweeperProjectileHitEffectDataAsset.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Interaction/TunaSweeperBreakableAppleCrateActor.h"
#include "Interaction/TunaSweeperExplosiveBarrelActor.h"
#include "Interaction/TunaSweeperSandbagCoverActor.h"
#include "Interaction/TunaSweeperShootingPracticeDummyActor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Subsystem/TunaSweeperEffectCandidateSubsystem.h"
#include "Player/TunaSweeperPlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Subsystem/TunaSweeperImpactEffectSubsystem.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"
#include "TunaSweeperCollisionChannels.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FVector ResolveDamageNumberLocation(const FHitResult& Hit, const AActor* OtherActor)
	{
		if (!OtherActor)
		{
			return Hit.ImpactPoint + FVector(0.0f, 0.0f, 42.0f);
		}

		FVector BoundsOrigin = FVector::ZeroVector;
		FVector BoundsExtent = FVector::ZeroVector;
		OtherActor->GetActorBounds(false, BoundsOrigin, BoundsExtent);
		return FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, BoundsOrigin.Z + BoundsExtent.Z + 34.0f);
	}

	bool ShouldShowDamageNumberForActor(const AActor* OtherActor)
	{
		if (!OtherActor)
		{
			return false;
		}

		// TEMP_VIDEO_BULLET_STORM: BEGIN
		// Keep capture footage clean when the player hits an enemy using the disposable bullet-storm mode.
		if (const ATunaSweeperEnemyCharacter* EnemyCharacter = Cast<ATunaSweeperEnemyCharacter>(OtherActor))
		{
			return !EnemyCharacter->IsTemporaryVideoBulletStormEnabled();
		}
		// TEMP_VIDEO_BULLET_STORM: END

		return
			OtherActor->FindComponentByClass<UTunaSweeperVitalsComponent>() ||
			Cast<ATunaSweeperRollingBomberSpawner>(OtherActor) ||
			Cast<ATunaSweeperBreakableAppleCrateActor>(OtherActor) ||
			Cast<ATunaSweeperExplosiveBarrelActor>(OtherActor) ||
			Cast<ATunaSweeperSandbagCoverActor>(OtherActor) ||
			Cast<ATunaSweeperShootingPracticeDummyActor>(OtherActor);
	}
}

ATunaSweeperProjectile::ATunaSweeperProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	PrimaryActorTick.bCanEverTick = false;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(12.0f);
	ApplyProjectileCollisionDefaults();
	CollisionComponent->SetNotifyRigidBodyCollision(true);
	CollisionComponent->OnComponentHit.AddDynamic(this, &ATunaSweeperProjectile::HandleHit);
	RootComponent = CollisionComponent;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetRelativeScale3D(FVector(0.25f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
	}

	TrailMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TrailMesh"));
	TrailMesh->SetupAttachment(RootComponent);
	TrailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetGenerateOverlapEvents(false);
	TrailMesh->SetCastShadow(false);
	TrailMesh->SetHiddenInGame(true);
	TrailMesh->SetVisibility(false);

	VisionSubjectComponent = CreateDefaultSubobject<UTunaSweeperVisionSubjectComponent>(TEXT("VisionSubject"));

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 2200.0f;
	ProjectileMovement->MaxSpeed = 2200.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
}

void ATunaSweeperProjectile::BeginPlay()
{
	Super::BeginPlay();
	AddTickPrerequisiteComponent(ProjectileMovement);

	ApplyProjectileCollisionDefaults();
	IgnoreActor(GetOwner());
	IgnoreActor(GetInstigator());
	if (UWorld* World = GetWorld(); World && !bStopsOnProtectedActors)
	{
		if (UTunaSweeperFactionSubsystem* FactionSubsystem =
			World->GetSubsystem<UTunaSweeperFactionSubsystem>())
		{
			const AActor* FactionSource = GetInstigator() ? static_cast<AActor*>(GetInstigator()) : GetOwner();
			TArray<AActor*> FriendlyActors;
			FactionSubsystem->GetActorsWithAttitude(
				FactionSource,
				ETunaSweeperFactionAttitude::Friendly,
				FriendlyActors);
			for (AActor* FriendlyActor : FriendlyActors)
			{
				IgnoreActor(FriendlyActor);
			}
		}
	}
	PreviousNearMissCheckLocation = GetActorLocation();
	SetLifeSpan(LifeSeconds);
}

void ATunaSweeperProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	(void)DeltaSeconds;

	const FVector CurrentLocation = GetActorLocation();
	if (!bNearMissReported)
	{
		CheckPlayerNearMiss(PreviousNearMissCheckLocation, CurrentLocation);
	}
	PreviousNearMissCheckLocation = CurrentLocation;
}

void ATunaSweeperProjectile::CheckPlayerNearMiss(
	const FVector& PreviousLocation,
	const FVector& CurrentLocation)
{
	UWorld* World = GetWorld();
	ATunaSweeperTopDownCharacter* PlayerCharacter = World
		? Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerPawn(World, 0))
		: nullptr;
	UTunaSweeperScratchComponent* ScratchComponent = PlayerCharacter
		? PlayerCharacter->GetScratchComponent()
		: nullptr;
	UCapsuleComponent* PlayerCapsule = PlayerCharacter
		? PlayerCharacter->GetCapsuleComponent()
		: nullptr;
	if (!PlayerCharacter || !PlayerCharacter->IsRolling() || !ScratchComponent || !PlayerCapsule || !CollisionComponent)
	{
		return;
	}

	const float CapsuleRadius = PlayerCapsule->GetScaledCapsuleRadius();
	const float CapsuleHalfHeight = PlayerCapsule->GetScaledCapsuleHalfHeight();
	const FVector CapsuleAxisOffset = PlayerCharacter->GetActorUpVector() *
		FMath::Max(0.0f, CapsuleHalfHeight - CapsuleRadius);
	const FVector CapsuleCenter = PlayerCapsule->GetComponentLocation();
	const FVector CapsuleSegmentStart = CapsuleCenter - CapsuleAxisOffset;
	const FVector CapsuleSegmentEnd = CapsuleCenter + CapsuleAxisOffset;

	FVector ProjectileClosestPoint = FVector::ZeroVector;
	FVector CapsuleClosestPoint = FVector::ZeroVector;
	FMath::SegmentDistToSegmentSafe(
		PreviousLocation,
		CurrentLocation,
		CapsuleSegmentStart,
		CapsuleSegmentEnd,
		ProjectileClosestPoint,
		CapsuleClosestPoint);
	const float CenterDistance = FVector::Distance(ProjectileClosestPoint, CapsuleClosestPoint);
	const float ClearanceCm = CenterDistance - CapsuleRadius - CollisionComponent->GetScaledSphereRadius();
	if (ClearanceCm > ScratchComponent->GetProjectileNearMissMarginCm())
	{
		return;
	}

	bNearMissReported = ScratchComponent->TryRegisterNearMiss(
		this,
		1,
		ETunaSweeperNearMissAttackType::Projectile,
		ClearanceCm,
		ClearanceCm <= 0.0f);
}

void ATunaSweeperProjectile::IgnoreActor(AActor* ActorToIgnore)
{
	if (!ActorToIgnore)
	{
		return;
	}

	if (CollisionComponent)
	{
		CollisionComponent->IgnoreActorWhenMoving(ActorToIgnore, true);
	}
}

void ATunaSweeperProjectile::SetAimIntent(
	AActor* InAimIntentActor,
	UPrimitiveComponent* InAimIntentComponent,
	const FVector& InAimIntentWorldPoint,
	bool bInHasAimIntentWorldPoint)
{
	AimIntentActor = InAimIntentActor;
	AimIntentComponent = InAimIntentComponent;
	AimIntentWorldPoint = InAimIntentWorldPoint;
	bHasAimIntentWorldPoint = bInHasAimIntentWorldPoint;
}

void ATunaSweeperProjectile::ApplyVisualMaterial(
	UMaterialInterface* Material,
	const FLinearColor& BaseColor,
	float EmissiveStrength)
{
	if (!VisualMesh || !Material)
	{
		return;
	}

	UTunaSweeperEffectCandidateSubsystem::RecordObject(this, Material, TEXT("Projectile.Material"));
	DynamicVisualMaterial = VisualMesh->CreateDynamicMaterialInstance(0, Material);
	if (!DynamicVisualMaterial)
	{
		VisualMesh->SetMaterial(0, Material);
		return;
	}

	const float SafeEmissiveStrength = FMath::Max(0.0f, EmissiveStrength);
	const FLinearColor EmissiveColor = BaseColor * SafeEmissiveStrength;
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("Color"), BaseColor);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("BaseColor"), BaseColor);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("Base Color"), BaseColor);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("LedColor"), BaseColor);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("OffColor"), BaseColor * 0.08f);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
	DynamicVisualMaterial->SetVectorParameterValue(TEXT("Emissive Color"), EmissiveColor);
	DynamicVisualMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), SafeEmissiveStrength);
	DynamicVisualMaterial->SetScalarParameterValue(TEXT("Emissive Strength"), SafeEmissiveStrength);
	DynamicVisualMaterial->SetScalarParameterValue(TEXT("EmissiveIntensity"), SafeEmissiveStrength);
	DynamicVisualMaterial->SetScalarParameterValue(TEXT("Intensity"), SafeEmissiveStrength);
}

void ATunaSweeperProjectile::ApplyTrailVisual(
	UMaterialInterface* Material,
	const FLinearColor& TrailColor,
	float EmissiveStrength,
	float TrailLengthCm,
	float TrailRadiusCm,
	float Opacity,
	float EndFade)
{
	if (!TrailMesh || !Material)
	{
		return;
	}

	const float SafeTrailLength = FMath::Max(1.0f, TrailLengthCm);
	const float SafeTrailRadius = FMath::Max(0.1f, TrailRadiusCm);
	const float SafeOpacity = FMath::Clamp(Opacity, 0.0f, 1.0f);
	const float SafeEndFade = FMath::Clamp(EndFade, 0.0f, 1.0f);
	const float FrontX = -12.0f;
	const float TailX = FrontX - SafeTrailLength;
	const float TailRadius = SafeTrailRadius * 0.12f;
	const FLinearColor FrontColor(TrailColor.R, TrailColor.G, TrailColor.B, SafeOpacity);
	const FLinearColor TailColor(TrailColor.R, TrailColor.G, TrailColor.B, 0.0f);

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> VertexColors;
	TArray<FProcMeshTangent> Tangents;
	Vertices.Reserve(8);
	Triangles.Reserve(12);
	Normals.Reserve(8);
	UVs.Reserve(8);
	VertexColors.Reserve(8);
	Tangents.Reserve(8);

	auto AddTrailQuad = [&](
		const FVector& TailA,
		const FVector& TailB,
		const FVector& FrontB,
		const FVector& FrontA,
		const FVector& Normal,
		const FProcMeshTangent& Tangent)
	{
		const int32 BaseIndex = Vertices.Num();
		Vertices.Add(TailA);
		Vertices.Add(TailB);
		Vertices.Add(FrontB);
		Vertices.Add(FrontA);
		Triangles.Add(BaseIndex);
		Triangles.Add(BaseIndex + 1);
		Triangles.Add(BaseIndex + 2);
		Triangles.Add(BaseIndex);
		Triangles.Add(BaseIndex + 2);
		Triangles.Add(BaseIndex + 3);
		Normals.Add(Normal);
		Normals.Add(Normal);
		Normals.Add(Normal);
		Normals.Add(Normal);
		UVs.Add(FVector2D(0.0f, 0.0f));
		UVs.Add(FVector2D(0.0f, 1.0f));
		UVs.Add(FVector2D(1.0f, 1.0f));
		UVs.Add(FVector2D(1.0f, 0.0f));
		VertexColors.Add(TailColor);
		VertexColors.Add(TailColor);
		VertexColors.Add(FrontColor);
		VertexColors.Add(FrontColor);
		Tangents.Add(Tangent);
		Tangents.Add(Tangent);
		Tangents.Add(Tangent);
		Tangents.Add(Tangent);
	};

	AddTrailQuad(
		FVector(TailX, -TailRadius, 0.0f),
		FVector(TailX, TailRadius, 0.0f),
		FVector(FrontX, SafeTrailRadius, 0.0f),
		FVector(FrontX, -SafeTrailRadius, 0.0f),
		FVector::UpVector,
		FProcMeshTangent(FVector::ForwardVector, false));
	AddTrailQuad(
		FVector(TailX, 0.0f, -TailRadius),
		FVector(TailX, 0.0f, TailRadius),
		FVector(FrontX, 0.0f, SafeTrailRadius),
		FVector(FrontX, 0.0f, -SafeTrailRadius),
		FVector::RightVector,
		FProcMeshTangent(FVector::ForwardVector, false));

	TrailMesh->ClearAllMeshSections();
	TrailMesh->CreateMeshSection_LinearColor(
		0,
		Vertices,
		Triangles,
		Normals,
		UVs,
		VertexColors,
		Tangents,
		false);
	TrailMesh->SetHiddenInGame(false);
	TrailMesh->SetVisibility(true);

	UTunaSweeperEffectCandidateSubsystem::RecordObject(this, Material, TEXT("Projectile.TrailMaterial"));
	DynamicTrailMaterial = TrailMesh->CreateDynamicMaterialInstance(0, Material);
	if (!DynamicTrailMaterial)
	{
		TrailMesh->SetMaterial(0, Material);
		return;
	}

	const float SafeEmissiveStrength = FMath::Max(0.0f, EmissiveStrength);
	const FLinearColor VisibleTrailColor(TrailColor.R, TrailColor.G, TrailColor.B, SafeOpacity);
	const FLinearColor EmissiveColor = VisibleTrailColor * SafeEmissiveStrength;
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("Color"), VisibleTrailColor);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("BaseColor"), VisibleTrailColor);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("Base Color"), VisibleTrailColor);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("LedColor"), VisibleTrailColor);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("OffColor"), VisibleTrailColor * 0.05f);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
	DynamicTrailMaterial->SetVectorParameterValue(TEXT("Emissive Color"), EmissiveColor);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), SafeEmissiveStrength);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("Emissive Strength"), SafeEmissiveStrength);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("EmissiveIntensity"), SafeEmissiveStrength);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("Intensity"), SafeEmissiveStrength);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("Opacity"), SafeOpacity);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("Alpha"), SafeOpacity);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("TrailOpacity"), SafeOpacity);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("EndFade"), SafeEndFade);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("TailFade"), SafeEndFade);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("Dissolve"), SafeEndFade);
	DynamicTrailMaterial->SetScalarParameterValue(TEXT("UVOffset"), 0.0f);
}

void ATunaSweeperProjectile::SetCameraHitReactionScale(float InCameraHitReactionScale)
{
	CameraHitReactionScale = FMath::Max(0.0f, InCameraHitReactionScale);
}

void ATunaSweeperProjectile::SetSpeedMultiplier(float InSpeedMultiplier)
{
	if (!ProjectileMovement)
	{
		return;
	}

	const float SafeSpeedMultiplier = FMath::Max(0.0f, InSpeedMultiplier);
	const float NewInitialSpeed = ProjectileMovement->InitialSpeed * SafeSpeedMultiplier;
	const float NewMaxSpeed = ProjectileMovement->MaxSpeed * SafeSpeedMultiplier;
	ProjectileMovement->InitialSpeed = NewInitialSpeed;
	ProjectileMovement->MaxSpeed = NewMaxSpeed;

	FVector MoveDirection = ProjectileMovement->Velocity.GetSafeNormal();
	if (MoveDirection.IsNearlyZero())
	{
		MoveDirection = GetActorForwardVector().GetSafeNormal();
	}
	if (!MoveDirection.IsNearlyZero())
	{
		ProjectileMovement->Velocity = MoveDirection * NewInitialSpeed;
	}
}

void ATunaSweeperProjectile::ApplyProjectileCollisionDefaults()
{
	if (!CollisionComponent)
	{
		return;
	}

	// ProjectileMovement sweeps still dispatch HandleHit and point damage. A kinematic
	// bullet must not also act as a rigid-body obstacle against simulated vehicles.
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionComponent->bReturnMaterialOnMove = true;
	CollisionComponent->SetCollisionObjectType(TunaSweeperCollisionChannels::Projectile);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::VisionOccluder, ECR_Ignore);
}

void ATunaSweeperProjectile::SpawnHitEffect(
	const FHitResult& Hit,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp) const
{
	if (ImpactProfileId.IsNone() && HitEffectId.IsNone())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FHitResult EffectHit = Hit;
	EffectHit.ImpactPoint = ResolveHitEffectLocation(Hit, OtherActor);
	if (UTunaSweeperImpactEffectSubsystem* ImpactSubsystem =
		World->GetSubsystem<UTunaSweeperImpactEffectSubsystem>())
	{
		ImpactSubsystem->ResolveAndSpawnImpactEffect(
			ImpactProfileId,
			HitEffectId,
			EffectHit,
			GetOwner(),
			GetInstigator());
	}
}

FVector ATunaSweeperProjectile::ResolveHitEffectLocation(const FHitResult& Hit, AActor* OtherActor) const
{
	if (const ATunaSweeperEnemyCharacter* EnemyCharacter = Cast<ATunaSweeperEnemyCharacter>(OtherActor))
	{
		return EnemyCharacter->ResolveProjectileHitEffectLocation(Hit);
	}

	return Hit.ImpactPoint;
}

void ATunaSweeperProjectile::HandleHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		IgnoreActor(OtherActor);
		return;
	}

	if (const AWaveDefenseFacility* Facility = Cast<AWaveDefenseFacility>(GetOwner()); Facility && !Facility->CanDamageTarget(OtherActor))
	{
		Destroy();
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (const UTunaSweeperFactionSubsystem* FactionSubsystem =
			World->GetSubsystem<UTunaSweeperFactionSubsystem>();
			FactionSubsystem && !FactionSubsystem->CanApplyCombatEffect(this, OtherActor))
		{
			if (bStopsOnProtectedActors) Destroy();
			else IgnoreActor(OtherActor);
			return;
		}
	}

	if (const ATunaSweeperTopDownCharacter* TunaCharacter = Cast<ATunaSweeperTopDownCharacter>(OtherActor);
		TunaCharacter && TunaCharacter->IsDamageInvulnerable())
	{
		if (bStopsOnProtectedActors)
		{
			if (!bNearMissReported) CheckPlayerNearMiss(PreviousNearMissCheckLocation, Hit.Location);
			Destroy();
			return;
		}
		if (GetWorld()->GetAuthGameMode<ATrailerGameMode>())
		{
			SpawnHitEffect(Hit, OtherActor, OtherComp);
			Destroy();
			return;
		}
		if (HitComponent)
		{
			HitComponent->IgnoreActorWhenMoving(OtherActor, true);
		}
		return;
	}

	float AppliedDamage = 0.0f;
	ETunaSweeperDamageNumberType DamageNumberType = ETunaSweeperDamageNumberType::Normal;
	const bool bAttemptedDamage = DamageAmount > 0.0f;
	if (bAttemptedDamage)
	{
		FHitResult DamageHit = Hit;
		if (OtherComp)
		{
			DamageHit.Component = OtherComp;
		}
		if (const ATunaSweeperShootingPracticeDummyActor* Dummy = Cast<ATunaSweeperShootingPracticeDummyActor>(OtherActor);
			Dummy && Dummy->IsHeadshotHit(DamageHit.GetComponent(), this))
		{
			DamageNumberType = ETunaSweeperDamageNumberType::Headshot;
		}
		const FVector HitFromDirection = GetVelocity().GetSafeNormal();
		AppliedDamage = UGameplayStatics::ApplyPointDamage(
			OtherActor,
			DamageAmount,
			HitFromDirection.IsNearlyZero() ? GetActorForwardVector() : HitFromDirection,
			DamageHit,
			GetInstigatorController(),
			this,
			UDamageType::StaticClass());
	}

	if (bAttemptedDamage)
	{
		if (ATunaSweeperEnemyCharacter* EnemyOwner = Cast<ATunaSweeperEnemyCharacter>(GetOwner()))
		{
			EnemyOwner->TryApplyBleedTo(OtherActor);
		}
	}

	if (HasAuthority() && AppliedDamage > 0.0f && BurnSpec.bEnabled)
	{
		if (ATunaSweeperEnemyCharacter* Enemy = Cast<ATunaSweeperEnemyCharacter>(OtherActor))
		{
			if (UTunaSweeperBurnComponent* BurnComponent = Enemy->GetBurnComponent())
			{
				// Retain the firing pawn for damage and kill credit after this projectile is destroyed.
				BurnComponent->TryApplyBurn(BurnSpec, GetInstigatorController(), GetInstigator(), BurnApplicationId);
			}
		}
	}

	SpawnHitEffect(Hit, OtherActor, OtherComp);

	if (AppliedDamage > 0.0f)
	{
		if (ShouldShowDamageNumberForActor(OtherActor))
		{
			if (ATunaSweeperPlayerController* TunaPlayerController =
				Cast<ATunaSweeperPlayerController>(GetInstigatorController()))
			{
				if (TunaPlayerController->IsLocalController())
				{
					if (UTunaSweeperGameHudWidget* GameHudWidget = TunaPlayerController->GetGameHudWidget())
					{
						GameHudWidget->ShowDamageNumber(
							AppliedDamage,
							ResolveDamageNumberLocation(Hit, OtherActor),
							DamageNumberType);
					}
				}
			}
		}
	}

	Destroy();
}
