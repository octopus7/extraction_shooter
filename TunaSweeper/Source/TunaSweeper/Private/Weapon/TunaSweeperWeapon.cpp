#include "Weapon/TunaSweeperWeapon.h"
#include "WaveDefense/WaveDefenseParticipantComponent.h"
#include "WaveDefense/WaveDefenseDirector.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "AI/Hopper/HopperEnemyCharacter.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Combat/TunaSweeperProjectileDamage.h"
#include "Combat/TunaSweeperCombatValue.h"
#include "Weapon/TunaSweeperWeaponConfiguration.h"
#include "Engine/StaticMesh.h"

#include "CollisionQueryParams.h"
#include "Component/TunaSweeperLaserSightComponent.h"
#include "Component/TunaSweeperWeaponCombatComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/TunaSweeperSandbagCoverActor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Subsystem/TunaSweeperEffectCandidateSubsystem.h"
#include "Sound/SoundBase.h"
#include "Subsystem/TunaSweeperNoiseSubsystem.h"
#include "TunaSweeperCollisionChannels.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapon/TunaSweeperProjectile.h"
#include "Weapon/TunaSweeperShellCasing.h"
#include "Weapon/TunaSweeperWeaponPresentationDataAsset.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTunaSweeperLaserSight, Log, All);

namespace TunaSweeperWeaponTags
{
	const FName ShotgunWeaponTypeTag(TEXT("weapon.type.shotgun"));
	const FName GunshotNoiseTag(TEXT("noise.gunshot"));
	const FName MuzzleSocketName(TEXT("MuzzleSocket"));
	const FName LaserSightSocketName(TEXT("LaserSightSocket"));
	const FName ShellEjectionSocketName(TEXT("ShellEjectionSocket"));
	constexpr float GunshotNoiseLoudness = 1.0f;
	constexpr float ShotgunNoiseLoudness = 1.15f;
	constexpr float GunshotNoiseMaxRange = 2200.0f;
	constexpr float ShotgunNoiseMaxRange = 2400.0f;
}

namespace
{
	TAutoConsoleVariable<int32> CVarTunaSweeperLaserSightDebug(
		TEXT("ts.LaserSight.Debug"),
		1,
		TEXT("Draw and log TunaSweeper laser sight diagnostics. 0 disables, 1 enables."),
		ECVF_Default);

	TAutoConsoleVariable<float> CVarTunaSweeperLaserSightLogInterval(
		TEXT("ts.LaserSight.LogInterval"),
		0.5f,
		TEXT("Seconds between TunaSweeper laser sight diagnostic log lines."),
		ECVF_Default);

	constexpr uint8 LaserSightDebugDepthPriority = 0;
	constexpr float LaserSightDebugLifeTime = 0.0f;

	bool IsLaserSightDebugEnabled(const UTunaSweeperLaserSightComponent& LaserSightComponent)
	{
		return LaserSightComponent.IsLaserSightDebugEnabled() &&
			CVarTunaSweeperLaserSightDebug.GetValueOnGameThread() != 0;
	}

	void DrawLaserSightDebug(
		UWorld& World,
		const FVector& MuzzleWorldLocation,
		const FVector& MuzzleSightDirection,
		const FVector& MuzzleForwardDirection,
		const FVector& AimWorldPoint,
		bool bHasAimWorldPoint,
		const FVector& TraceEndWorld,
		const FVector& BeamEndWorld,
		const FHitResult& LaserHit,
		bool bLaserTraceHit,
		float DebugRange)
	{
		const float SafeDebugRange = FMath::Max(1.0f, DebugRange);

		// Cyan is the requested diagnostic line from the muzzle along the current sight direction.
		DrawDebugLine(
			&World,
			MuzzleWorldLocation,
			MuzzleWorldLocation + MuzzleSightDirection * SafeDebugRange,
			FColor::Cyan,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority,
			4.0f);

		DrawDebugLine(
			&World,
			MuzzleWorldLocation,
			TraceEndWorld,
			FColor::Yellow,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority,
			2.0f);

		DrawDebugLine(
			&World,
			MuzzleWorldLocation,
			BeamEndWorld,
			bLaserTraceHit ? FColor::Green : FColor::Orange,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority,
			3.0f);

		DrawDebugLine(
			&World,
			MuzzleWorldLocation,
			MuzzleWorldLocation + MuzzleForwardDirection * FMath::Min(SafeDebugRange, 300.0f),
			FColor::Magenta,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority,
			2.0f);

		DrawDebugPoint(
			&World,
			MuzzleWorldLocation,
			12.0f,
			FColor::White,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority);
		DrawDebugPoint(
			&World,
			BeamEndWorld,
			14.0f,
			bLaserTraceHit ? FColor::Red : FColor::Orange,
			false,
			LaserSightDebugLifeTime,
			LaserSightDebugDepthPriority);

		if (bHasAimWorldPoint)
		{
			DrawDebugPoint(
				&World,
				AimWorldPoint,
				12.0f,
				FColor::Blue,
				false,
				LaserSightDebugLifeTime,
				LaserSightDebugDepthPriority);
		}

		if (bLaserTraceHit)
		{
			DrawDebugSphere(
				&World,
				LaserHit.ImpactPoint,
				12.0f,
				12,
				FColor::Red,
				false,
				LaserSightDebugLifeTime,
				LaserSightDebugDepthPriority,
				1.5f);
		}
	}

	FVector ApplyRandomConeSpread(const FVector& Direction, float SpreadHalfAngleDegrees)
	{
		const FVector SafeDirection = Direction.GetSafeNormal();
		if (SafeDirection.IsNearlyZero())
		{
			return FVector::ForwardVector;
		}

		const float SafeSpreadDegrees = FMath::Max(0.0f, SpreadHalfAngleDegrees);
		if (SafeSpreadDegrees <= KINDA_SMALL_NUMBER)
		{
			return SafeDirection;
		}

		return FMath::VRandCone(SafeDirection, FMath::DegreesToRadians(SafeSpreadDegrees)).GetSafeNormal();
	}

	FVector ResolveWeaponAimDirection(
		const FVector& MuzzleWorldLocation,
		const FVector& AimWorldPoint,
		bool bHasAimWorldPoint,
		const FVector& AimDirection,
		const FVector& FallbackForward,
		const AActor* AimTarget = nullptr,
		const FTransform* PlayerMuzzle = nullptr)
	{
		if (PlayerMuzzle && bHasAimWorldPoint)
		{
			// The laser socket can sit behind the muzzle. Use the same forward limit for both.
			const FVector Forward = PlayerMuzzle->GetUnitAxis(EAxis::X).GetSafeNormal2D();
			// An opposite cursor direction is a turn in progress, not a near-muzzle target.
			if (!Forward.IsNearlyZero() && FVector::DotProduct(Forward, AimDirection) >= 0.0 &&
				(FVector::DotProduct(AimWorldPoint - PlayerMuzzle->GetLocation(), Forward) <= UE_KINDA_SMALL_NUMBER ||
				 FVector::DotProduct(AimWorldPoint - MuzzleWorldLocation, Forward) <= UE_KINDA_SMALL_NUMBER))
			{
				return Forward;
			}
		}

		const auto* Hopper = Cast<ATunaSweeperHopperEnemyCharacter>(AimTarget);
		const auto* Compact = Cast<ACompactVRTutorialRabbitEnemy>(AimTarget);
		const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(AimTarget);
		if (bHasAimWorldPoint && ((Hopper && !Hopper->IsDead() && Hopper->GetMechHealth() > 0) ||
			(Compact && !Compact->IsDead()) || (Enemy && !Enemy->IsDead() && Enemy->UsesElevatedCursorAim())))
		{
			const FVector ToImpact = (AimWorldPoint - MuzzleWorldLocation).GetSafeNormal();
			if (!ToImpact.IsNearlyZero()) return ToImpact;
		}
		FVector ResolvedDirection = FVector::ZeroVector;
		if (bHasAimWorldPoint)
		{
			const FVector MuzzleLevelAimPoint(AimWorldPoint.X, AimWorldPoint.Y, MuzzleWorldLocation.Z);
			ResolvedDirection = (MuzzleLevelAimPoint - MuzzleWorldLocation).GetSafeNormal2D();
		}

		if (ResolvedDirection.IsNearlyZero())
		{
			ResolvedDirection = AimDirection.GetSafeNormal2D();
		}
		if (ResolvedDirection.IsNearlyZero())
		{
			ResolvedDirection = FallbackForward.GetSafeNormal2D();
		}
		if (ResolvedDirection.IsNearlyZero())
		{
			ResolvedDirection = FVector::ForwardVector;
		}

		return ResolvedDirection;
	}

	void IgnoreNearbyPlayerPassthroughCovers(ATunaSweeperProjectile* Projectile, APawn* InstigatorPawn)
	{
		if (!Projectile || !InstigatorPawn || !InstigatorPawn->IsPlayerControlled())
		{
			return;
		}

		UWorld* World = Projectile->GetWorld();
		if (!World)
		{
			return;
		}

		for (TActorIterator<ATunaSweeperSandbagCoverActor> It(World); It; ++It)
		{
			ATunaSweeperSandbagCoverActor* SandbagCover = *It;
			if (SandbagCover && SandbagCover->ShouldAllowPlayerProjectilePassthrough(InstigatorPawn))
			{
				Projectile->IgnoreActor(SandbagCover);
			}
		}
	}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaMuzzleAimTest, "TunaSweeper.Combat.MuzzleAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaMuzzleAimTest::RunTest(const FString& Parameters)
{
	const FTransform Muzzle(FRotator(0, 90, 0), FVector(0, 100, 50));
	const FVector Laser(0, 40, 60);
	const FVector CloseCursor(5, 70, 50);
	auto Resolve = [&](const FVector& Origin, const FVector& Cursor)
	{
		return ResolveWeaponAimDirection(Origin, Cursor, true, Cursor.GetSafeNormal2D(),
			FVector::ForwardVector, nullptr, &Muzzle);
	};
	TestTrue(TEXT("The shot cannot reverse into the shooter"), Resolve(Muzzle.GetLocation(), CloseCursor).Equals(FVector::RightVector));
	TestTrue(TEXT("The rear sight follows the barrel even when the cursor is ahead of the sight"), Resolve(Laser, CloseCursor).Equals(FVector::RightVector));
	TestTrue(TEXT("A cursor on the muzzle plane cannot aim sideways"), Resolve(Laser, FVector(5, 100, 50)).Equals(FVector::RightVector));
	TestTrue(TEXT("Forward shots converge on the cursor"), Resolve(Muzzle.GetLocation(), FVector(100, 200, 50)).Equals(FVector(1, 1, 0).GetSafeNormal()));
	TestTrue(TEXT("Turning toward a distant target still works"), Resolve(Laser, FVector(0, -500, 50)).Equals(-FVector::RightVector));
	return true;
}
#endif

ATunaSweeperWeapon::ATunaSweeperWeapon()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(RootComponent);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		WeaponMesh->SetStaticMesh(CubeMesh.Object);
	}
	ConfigureGunVisual();

	MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
	MuzzlePoint->SetupAttachment(RootComponent);
	MuzzlePoint->SetRelativeLocation(FVector(80.0f, 0.0f, 0.0f));

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlashLight"));
	MuzzleFlashLight->SetupAttachment(RootComponent);
	MuzzleFlashLight->SetLightColor(MuzzleFlashLightColor);
	MuzzleFlashLight->SetIntensity(0.0f);
	MuzzleFlashLight->SetAttenuationRadius(MuzzleFlashLightAttenuationRadius);
	MuzzleFlashLight->SetCastShadows(false);
	MuzzleFlashLight->SetVisibility(false);

	LaserSightComponent = CreateDefaultSubobject<UTunaSweeperLaserSightComponent>(TEXT("LaserSightComponent"));
	LaserSightComponent->SetupAttachment(MuzzlePoint);

	CombatComponent = CreateDefaultSubobject<UTunaSweeperWeaponCombatComponent>(TEXT("CombatComponent"));

	ProjectileClass = TSoftClassPtr<ATunaSweeperProjectile>(FSoftObjectPath(TEXT("/Game/Weapons/BP_TunaSweeperProjectile.BP_TunaSweeperProjectile_C")));
	ShellCasingClass = ATunaSweeperShellCasing::StaticClass();
}

void ATunaSweeperWeapon::ConfigureGunVisual()
{
	if (!WeaponMesh)
	{
		return;
	}

	WeaponMesh->SetRelativeLocation(FVector::ZeroVector);
	WeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
	WeaponMesh->SetRelativeScale3D(FVector::OneVector);
}

void ATunaSweeperWeapon::ConfigureMeleeVisual()
{
	if (!WeaponMesh)
	{
		return;
	}

	WeaponMesh->SetRelativeLocation(FVector(26.0f, 0.0f, 0.0f));
	WeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
	WeaponMesh->SetRelativeScale3D(FVector(0.52f, 0.075f, 0.075f));
}

void ATunaSweeperWeapon::ConfigureRuntimeSpreadRecoil(
	FName WeaponTypeTag,
	const FTunaSweeperWeaponSpreadRecoilDefinition& RecoilDefinition)
{
	if (CombatComponent)
	{
		CombatComponent->ConfigureSpreadRecoilDefinition(WeaponTypeTag, RecoilDefinition);
	}
}

void ATunaSweeperWeapon::ClearRuntimeSpreadRecoil()
{
	if (CombatComponent)
	{
		CombatComponent->ClearSpreadRecoilDefinition();
	}
}

void ATunaSweeperWeapon::ResetRuntimeSpreadRecoil()
{
	if (CombatComponent)
	{
		CombatComponent->ResetSpreadRecoil();
	}
}

float ATunaSweeperWeapon::GetRuntimeSpreadHalfAngleDegrees() const
{
	return CombatComponent ? CombatComponent->GetSpreadHalfAngleDegrees() : 0.0f;
}

float ATunaSweeperWeapon::GetRuntimeAimedSpreadHalfAngleDegrees() const
{
	return CombatComponent ? CombatComponent->GetAimedSpreadHalfAngleDegrees() : 0.0f;
}

void ATunaSweeperWeapon::AddRuntimeSpreadRecoilShot()
{
	if (CombatComponent)
	{
		CombatComponent->AddSpreadRecoilShot();
	}
}

bool ATunaSweeperWeapon::StartReloadRuntime(float ReloadSeconds)
{
	const bool bStartedReload = CombatComponent && CombatComponent->StartReload(ReloadSeconds);
	if (bStartedReload)
	{
		if (UTunaSweeperWeaponPresentationDataAsset* PresentationData = WeaponPresentationDataAsset.LoadSynchronous())
		{
			PlayReloadPresentation(PresentationData->ReloadStartSound);
		}
	}

	return bStartedReload;
}

void ATunaSweeperWeapon::FinishReloadRuntime()
{
	if (CombatComponent && CombatComponent->IsReloading())
	{
		CombatComponent->FinishReload();
		if (UTunaSweeperWeaponPresentationDataAsset* PresentationData = WeaponPresentationDataAsset.LoadSynchronous())
		{
			PlayReloadPresentation(PresentationData->ReloadCompleteSound);
		}
	}
}

void ATunaSweeperWeapon::CancelReloadRuntime()
{
	if (CombatComponent)
	{
		CombatComponent->CancelReload();
	}
}

bool ATunaSweeperWeapon::IsReloadRuntimeActive() const
{
	return CombatComponent && CombatComponent->IsReloading();
}

bool ATunaSweeperWeapon::HasReloadRuntimeFinished() const
{
	return CombatComponent && CombatComponent->HasReloadFinished();
}

float ATunaSweeperWeapon::GetReloadRuntimeProgress() const
{
	return CombatComponent ? CombatComponent->GetReloadProgress() : 0.0f;
}

void ATunaSweeperWeapon::SetLaserSightEnabled(bool bEnabled)
{
	if (LaserSightComponent)
	{
		LaserSightComponent->SetLaserSightEnabled(bEnabled);
	}
}

bool ATunaSweeperWeapon::IsLaserSightEnabled() const
{
	return LaserSightComponent && LaserSightComponent->IsLaserSightEnabled();
}

FVector ATunaSweeperWeapon::GetMuzzleWorldLocation() const
{
	return GetMuzzleWorldTransform().GetLocation();
}

bool ATunaSweeperWeapon::TryGetWeaponSocketWorldTransform(FName SocketName, FTransform& OutTransform) const
{
	if (WeaponMesh && !SocketName.IsNone() && WeaponMesh->DoesSocketExist(SocketName))
	{
		OutTransform = WeaponMesh->GetSocketTransform(SocketName, RTS_World);
		return true;
	}

	return false;
}

FTransform ATunaSweeperWeapon::GetMuzzleWorldTransform() const
{
	FTransform MuzzleTransform;
	if (TryGetWeaponSocketWorldTransform(TunaSweeperWeaponTags::MuzzleSocketName, MuzzleTransform))
	{
		return MuzzleTransform;
	}

	return MuzzlePoint ? MuzzlePoint->GetComponentTransform() : GetActorTransform();
}

FTransform ATunaSweeperWeapon::GetLaserSightWorldTransform() const
{
	FTransform LaserSightTransform;
	if (TryGetWeaponSocketWorldTransform(TunaSweeperWeaponTags::LaserSightSocketName, LaserSightTransform))
	{
		return LaserSightTransform;
	}

	return GetMuzzleWorldTransform();
}

void ATunaSweeperWeapon::UpdateLaserSightBeam(
	const FVector& AimDirection,
	const FVector& AimWorldPoint,
	bool bHasAimWorldPoint, AActor* AimTarget)
{
	if (!LaserSightComponent)
	{
		return;
	}

	const FTransform LaserSightWorldTransform = GetLaserSightWorldTransform();
	const FVector BeamStartWorld = LaserSightWorldTransform.GetLocation();
	LaserSightComponent->SetWorldTransform(LaserSightWorldTransform);
	const FTransform Muzzle = GetMuzzleWorldTransform();
	const FVector LaserDirection = ResolveWeaponAimDirection(
		BeamStartWorld,
		AimWorldPoint,
		bHasAimWorldPoint,
		AimDirection,
		GetActorForwardVector(), AimTarget, &Muzzle);
	const FVector TraceEndWorld =
		BeamStartWorld + LaserDirection * FMath::Max(1.0f, LaserSightFallbackRange);
	FVector BeamEndWorld = TraceEndWorld;
	FHitResult LaserHit;
	bool bLaserTraceHit = false;

	UWorld* World = GetWorld();
	if (World)
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TunaSweeperLaserSight), false);
		QueryParams.AddIgnoredActor(this);
		if (AActor* OwnerActor = GetOwner())
		{
			QueryParams.AddIgnoredActor(OwnerActor);
		}
		if (APawn* InstigatorPawn = GetInstigator())
		{
			QueryParams.AddIgnoredActor(InstigatorPawn);
		}

		if (World->LineTraceSingleByChannel(
			LaserHit,
			BeamStartWorld,
			TraceEndWorld,
			TunaSweeperCollisionChannels::Projectile,
			QueryParams) &&
			LaserHit.bBlockingHit)
		{
			bLaserTraceHit = true;
			BeamEndWorld = LaserHit.ImpactPoint;
		}
	}

	const FVector BeamEndLocal = LaserSightComponent->GetComponentTransform().InverseTransformPosition(BeamEndWorld);
	LaserSightComponent->SetBeamEnd(BeamEndWorld);

	if (World && IsLaserSightDebugEnabled(*LaserSightComponent))
	{
		const float DebugRange = FMath::Max(1.0f, LaserSightFallbackRange);
		const FVector LaserSightDirection = ResolveWeaponAimDirection(
			BeamStartWorld,
			FVector::ZeroVector,
			false,
			AimDirection,
			GetActorForwardVector());
		FVector LaserSightForwardDirection = GetLaserSightWorldTransform().GetUnitAxis(EAxis::X).GetSafeNormal2D();
		if (LaserSightForwardDirection.IsNearlyZero())
		{
			LaserSightForwardDirection = GetActorForwardVector().GetSafeNormal2D();
		}
		if (LaserSightForwardDirection.IsNearlyZero())
		{
			LaserSightForwardDirection = FVector::ForwardVector;
		}

		DrawLaserSightDebug(
			*World,
			BeamStartWorld,
			LaserSightDirection,
			LaserSightForwardDirection,
			AimWorldPoint,
			bHasAimWorldPoint,
			TraceEndWorld,
			BeamEndWorld,
			LaserHit,
			bLaserTraceHit,
			DebugRange);

		const float LogIntervalSeconds = FMath::Max(0.0f, CVarTunaSweeperLaserSightLogInterval.GetValueOnGameThread());
		const float CurrentTimeSeconds = World->GetTimeSeconds();
		if (CurrentTimeSeconds - LastLaserSightDebugLogTimeSeconds >= LogIntervalSeconds)
		{
			LastLaserSightDebugLogTimeSeconds = CurrentTimeSeconds;

			const FString HitActorName = LaserHit.GetActor() ? LaserHit.GetActor()->GetName() : TEXT("None");
			const FString HitComponentName = LaserHit.GetComponent() ? LaserHit.GetComponent()->GetName() : TEXT("None");
			const FVector HitPointWorld = bLaserTraceHit ? LaserHit.ImpactPoint : FVector::ZeroVector;

			UE_LOG(
				LogTunaSweeperLaserSight,
				Display,
				TEXT("LaserSightDebug Weapon=%s HasAimWorld=%d AimWorld=%s AimDir=%s LaserSight=%s LaserSightRot=%s LaserSightDir=%s LaserSightForwardDir=%s ResolvedLaserDir=%s TraceEnd=%s Hit=%d HitActor=%s HitComponent=%s HitPoint=%s BeamEndWorld=%s BeamEndLocal=%s LaserComponentLocation=%s LaserComponentRotation=%s"),
				*GetNameSafe(this),
				bHasAimWorldPoint ? 1 : 0,
				*AimWorldPoint.ToString(),
				*AimDirection.ToString(),
				*BeamStartWorld.ToString(),
				*LaserSightWorldTransform.Rotator().ToString(),
				*LaserSightDirection.ToString(),
				*LaserSightForwardDirection.ToString(),
				*LaserDirection.ToString(),
				*TraceEndWorld.ToString(),
				bLaserTraceHit ? 1 : 0,
				*HitActorName,
				*HitComponentName,
				*HitPointWorld.ToString(),
				*BeamEndWorld.ToString(),
				*BeamEndLocal.ToString(),
				*LaserSightComponent->GetComponentLocation().ToString(),
				*LaserSightComponent->GetComponentRotation().ToString());
		}
	}
}

void ATunaSweeperWeapon::SetWeaponMeshOverride(
	UStaticMesh* Mesh,
	UMaterialInterface* Material,
	FVector RelativeLocation,
	FRotator RelativeRotation,
	FVector RelativeScale)
{
	if (!WeaponMesh)
	{
		return;
	}

	if (Mesh)
	{
		WeaponMesh->SetStaticMesh(Mesh);
	}
	if (Material)
	{
		WeaponMesh->SetMaterial(0, Material);
	}
	WeaponMesh->SetRelativeLocation(RelativeLocation);
	WeaponMesh->SetRelativeRotation(RelativeRotation);
	WeaponMesh->SetRelativeScale3D(RelativeScale);
}

void ATunaSweeperWeapon::SetWeaponPresentationDataAsset(
	TSoftObjectPtr<UTunaSweeperWeaponPresentationDataAsset> InWeaponPresentationDataAsset)
{
	WeaponPresentationDataAsset = MoveTemp(InWeaponPresentationDataAsset);
}

bool ATunaSweeperWeapon::TryPlayEmptyFirePresentation()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float CurrentTimeSeconds = World->GetTimeSeconds();
	if (CurrentTimeSeconds - LastEmptyFirePresentationTimeSeconds < FireCooldown)
	{
		return false;
	}

	UTunaSweeperWeaponPresentationDataAsset* PresentationData = WeaponPresentationDataAsset.LoadSynchronous();
	if (!PresentationData)
	{
		return false;
	}

	USoundBase* EmptyFireSound = PresentationData->EmptyFireSound.LoadSynchronous();
	if (!EmptyFireSound)
	{
		return false;
	}

	LastEmptyFirePresentationTimeSeconds = CurrentTimeSeconds;
	UGameplayStatics::PlaySoundAtLocation(this, EmptyFireSound, GetMuzzleWorldLocation());
	return true;
}

bool ATunaSweeperWeapon::Fire(
	const FVector& AimDirection,
	APawn* InstigatorPawn,
	FName ProjectileHitEffectId,
	FName WeaponTypeTag)
{
	return FireWithAimIntent(
		AimDirection,
		InstigatorPawn,
		NAME_None,
		ProjectileHitEffectId,
		WeaponTypeTag,
		1.0f,
		0,
		0.0f,
		FVector::ZeroVector,
		false,
		nullptr,
		nullptr,
		FVector::ZeroVector,
		false);
}

bool ATunaSweeperWeapon::FireWithAimIntent(
	const FVector& AimDirection,
	APawn* InstigatorPawn,
	FName ImpactProfileId,
	FName ProjectileHitEffectId,
	FName WeaponTypeTag,
	float ProjectileDamageMultiplier,
	int32 ProjectileDamageBonus,
	float SpreadHalfAngleDegrees,
	const FVector& AimWorldPoint,
	bool bHasAimWorldPoint,
	AActor* AimIntentActor,
	UPrimitiveComponent* AimIntentComponent,
	FVector AimIntentWorldPoint,
	bool bHasAimIntentWorldPoint,
	float FireCooldownOverrideSeconds,
	bool bSuppressFireSound,
	const FTunaSweeperBurnSpec& BurnSpec,
	int32 PenetrationTier)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float CurrentTime = World->GetTimeSeconds();
	// TEMP_VIDEO_BULLET_STORM: The optional override is only supplied by the temporary enemy capture mode.
	const float ResolvedFireCooldown = FireCooldownOverrideSeconds >= 0.0f
		? FMath::Max(0.0f, FireCooldownOverrideSeconds)
		: FireCooldown;
	if (CurrentTime - LastFireTimeSeconds < ResolvedFireCooldown)
	{
		return false;
	}

	const FTransform Muzzle = GetMuzzleWorldTransform();
	const FVector SpawnLocation = Muzzle.GetLocation();
    const auto* Mech=Cast<ATunaSweeperHopperEnemyCharacter>(AimIntentActor);
    const bool bMechAim=Mech && !Mech->IsDead() && Mech->GetMechHealth()>0 && bHasAimIntentWorldPoint &&
        AimIntentComponent && AimIntentComponent->GetOwner()==Mech && AimIntentComponent->ComponentHasTag(TEXT("HopperMechHitBox"));
	const bool bCompactAim = bHasAimIntentWorldPoint && ACompactVRTutorialRabbitEnemy::IsChassisCursorHit(AimIntentActor, AimIntentComponent);
	const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(AimIntentActor);
	const bool bElevatedAim = bHasAimIntentWorldPoint && Enemy && !Enemy->IsDead() && Enemy->UsesElevatedCursorAim() &&
		AimIntentComponent && AimIntentComponent->GetOwner() == Enemy;
	const bool bAimAtImpact = bMechAim || bCompactAim || bElevatedAim;
	const FVector ShotDirection = ResolveWeaponAimDirection(
		bCompactAim || bElevatedAim ? GetProjectileSpawnLocation() : SpawnLocation,
		bAimAtImpact ? AimIntentWorldPoint : AimWorldPoint,
		bAimAtImpact || bHasAimWorldPoint,
		AimDirection,
		GetActorForwardVector(), bAimAtImpact ? AimIntentActor : nullptr,
		InstigatorPawn && InstigatorPawn->IsPlayerControlled() ? &Muzzle : nullptr);

	const TSubclassOf<ATunaSweeperProjectile> LoadedProjectileClass = ResolveProjectileClass();

	// All pellets from this trigger pull can grant at most one burn stack per target.
	const FGuid BurnApplicationId = FGuid::NewGuid();
	if (WeaponTypeTag == TunaSweeperWeaponTags::ShotgunWeaponTypeTag)
	{
		const FVector CenterDirection = ApplyRandomConeSpread(ShotDirection, SpreadHalfAngleDegrees);
		const int32 ProjectileCount = FMath::Max(1, ShotgunProjectileCount);
		const float SpreadHalfAngle = FMath::Max(0.0f, ShotgunSpreadAngleDegrees) * 0.5f;
		bool bSpawnedAnyProjectile = false;
		for (int32 ProjectileIndex = 0; ProjectileIndex < ProjectileCount; ++ProjectileIndex)
		{
			const FVector PelletDirection = ApplyRandomConeSpread(CenterDirection, SpreadHalfAngle);
			bSpawnedAnyProjectile |= SpawnProjectile(
				*World,
				LoadedProjectileClass,
				PelletDirection,
				InstigatorPawn,
				ImpactProfileId,
				ProjectileHitEffectId,
				ProjectileDamageMultiplier,
				ProjectileDamageBonus,
				AimIntentActor,
				AimIntentComponent,
				AimIntentWorldPoint,
				bHasAimIntentWorldPoint,
				BurnSpec,
				BurnApplicationId,
				PenetrationTier) != nullptr;
		}
		if (!bSpawnedAnyProjectile)
		{
			return false;
		}
	}
	else
	{
		const FVector SpreadDirection = ApplyRandomConeSpread(ShotDirection, SpreadHalfAngleDegrees);
		if (!SpawnProjectile(
			*World,
			LoadedProjectileClass,
			SpreadDirection,
			InstigatorPawn,
			ImpactProfileId,
			ProjectileHitEffectId,
			ProjectileDamageMultiplier,
			ProjectileDamageBonus,
			AimIntentActor,
			AimIntentComponent,
			AimIntentWorldPoint,
			bHasAimIntentWorldPoint,
			BurnSpec,
			BurnApplicationId,
			PenetrationTier))
		{
			return false;
		}
	}

	if (UTunaSweeperNoiseSubsystem* NoiseSubsystem = World->GetSubsystem<UTunaSweeperNoiseSubsystem>())
	{
		const bool bIsShotgun = WeaponTypeTag == TunaSweeperWeaponTags::ShotgunWeaponTypeTag;
		AActor* NoiseInstigator = InstigatorPawn ? static_cast<AActor*>(InstigatorPawn) : GetOwner();
		NoiseSubsystem->ReportNoiseAtLocation(
			SpawnLocation,
			bIsShotgun ? TunaSweeperWeaponTags::ShotgunNoiseLoudness : TunaSweeperWeaponTags::GunshotNoiseLoudness,
			bIsShotgun ? TunaSweeperWeaponTags::ShotgunNoiseMaxRange : TunaSweeperWeaponTags::GunshotNoiseMaxRange,
			TunaSweeperWeaponTags::GunshotNoiseTag,
			this,
			NoiseInstigator);
	}

	LastFireTimeSeconds = CurrentTime;
	EjectShellCasing(*World, InstigatorPawn);
	PlayFirePresentation(bSuppressFireSound);
	return true;
}

void ATunaSweeperWeapon::EjectShellCasing(UWorld& World, APawn* InstigatorPawn)
{
	TSubclassOf<ATunaSweeperShellCasing> CasingClassToSpawn = ShellCasingClass;
	if (!CasingClassToSpawn)
	{
		CasingClassToSpawn = ATunaSweeperShellCasing::StaticClass();
	}

	FTransform ShellEjectionTransform;
	const bool bHasShellEjectionSocket = TryGetWeaponSocketWorldTransform(TunaSweeperWeaponTags::ShellEjectionSocketName, ShellEjectionTransform);

	FVector WeaponForward = (bHasShellEjectionSocket
		? ShellEjectionTransform.GetUnitAxis(EAxis::X)
		: GetActorForwardVector()).GetSafeNormal2D();
	if (WeaponForward.IsNearlyZero())
	{
		WeaponForward = FVector::ForwardVector;
	}

	FVector WeaponRight = (bHasShellEjectionSocket
		? ShellEjectionTransform.GetUnitAxis(EAxis::Y)
		: GetActorRightVector()).GetSafeNormal2D();
	if (WeaponRight.IsNearlyZero())
	{
		WeaponRight = FVector::RightVector;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = InstigatorPawn;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector EjectionLocation = bHasShellEjectionSocket
		? ShellEjectionTransform.GetLocation()
		: GetMuzzleWorldLocation() - WeaponForward * 38.0f + WeaponRight * 18.0f + FVector::UpVector * 12.0f;
	const FRotator ShellEjectionRotation = bHasShellEjectionSocket
		? ShellEjectionTransform.Rotator()
		: WeaponForward.Rotation();
	const FRotator EjectionRotation(
		ShellEjectionRotation.Pitch + FMath::FRandRange(-35.0f, 35.0f),
		ShellEjectionRotation.Yaw,
		ShellEjectionRotation.Roll + FMath::FRandRange(-180.0f, 180.0f));

	ATunaSweeperShellCasing* Casing = World.SpawnActor<ATunaSweeperShellCasing>(
		CasingClassToSpawn,
		EjectionLocation,
		EjectionRotation,
		SpawnParameters);
	if (!Casing)
	{
		return;
	}

	const FVector EjectionVelocity =
		WeaponRight * FMath::FRandRange(135.0f, 180.0f) +
		FVector::UpVector * FMath::FRandRange(70.0f, 105.0f) +
		WeaponForward * FMath::FRandRange(-25.0f, 18.0f);
	const FVector AngularVelocity(
		FMath::FRandRange(-1080.0f, 1080.0f),
		FMath::FRandRange(-1080.0f, 1080.0f),
		FMath::FRandRange(-1080.0f, 1080.0f));
	Casing->LaunchCasing(EjectionVelocity, AngularVelocity);
}

void ATunaSweeperWeapon::PlayFirePresentation(bool bSuppressFireSound)
{
	TriggerMuzzleFlashLight();

	UTunaSweeperEffectCandidateSubsystem::Record(this, WeaponPresentationDataAsset.ToSoftObjectPath(), TEXT("Weapon.Presentation"));
	UTunaSweeperWeaponPresentationDataAsset* PresentationData = WeaponPresentationDataAsset.LoadSynchronous();
	if (!PresentationData)
	{
		return;
	}

	UTunaSweeperEffectCandidateSubsystem::Record(this, PresentationData->MuzzleFlashEffect.ToSoftObjectPath(), TEXT("Weapon.MuzzleFlash"));
	if (UNiagaraSystem* MuzzleFlashEffect = PresentationData->MuzzleFlashEffect.LoadSynchronous())
	{
		if (WeaponMesh && WeaponMesh->DoesSocketExist(TunaSweeperWeaponTags::MuzzleSocketName))
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				MuzzleFlashEffect,
				WeaponMesh,
				TunaSweeperWeaponTags::MuzzleSocketName,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget,
				true);
		}
		else if (MuzzlePoint)
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				MuzzleFlashEffect,
				MuzzlePoint,
				NAME_None,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget,
				true);
		}
	}

	// TEMP_VIDEO_BULLET_STORM: Keep muzzle visuals, but skip only the gunshot audio for capture actors.
	if (!bSuppressFireSound)
	{
		UTunaSweeperEffectCandidateSubsystem::Record(this, PresentationData->FireSound.ToSoftObjectPath(), TEXT("Weapon.FireSound"));
		if (USoundBase* FireSound = PresentationData->FireSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySoundAtLocation(this, FireSound, GetMuzzleWorldLocation());
		}
	}
}

void ATunaSweeperWeapon::TriggerMuzzleFlashLight()
{
	if (!MuzzleFlashLight)
	{
		return;
	}

	MuzzleFlashLight->SetWorldTransform(GetMuzzleWorldTransform());
	MuzzleFlashLight->SetLightColor(MuzzleFlashLightColor);
	MuzzleFlashLight->SetIntensity(FMath::Max(0.0f, MuzzleFlashLightIntensity));
	MuzzleFlashLight->SetAttenuationRadius(FMath::Max(1.0f, MuzzleFlashLightAttenuationRadius));
	MuzzleFlashLight->SetVisibility(MuzzleFlashLightIntensity > 0.0f);

	GetWorldTimerManager().ClearTimer(MuzzleFlashLightTimerHandle);
	GetWorldTimerManager().SetTimer(
		MuzzleFlashLightTimerHandle,
		this,
		&ATunaSweeperWeapon::DeactivateMuzzleFlashLight,
		FMath::Max(0.01f, MuzzleFlashLightDuration),
		false);
}

void ATunaSweeperWeapon::DeactivateMuzzleFlashLight()
{
	if (MuzzleFlashLight)
	{
		MuzzleFlashLight->SetVisibility(false);
	}
}

void ATunaSweeperWeapon::PlayReloadPresentation(TSoftObjectPtr<USoundBase> ReloadSound)
{
	if (USoundBase* LoadedReloadSound = ReloadSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, LoadedReloadSound, GetActorLocation());
	}
}

FVector ATunaSweeperWeapon::GetProjectileSpawnLocation() const
{
	return MuzzlePoint ? MuzzlePoint->GetComponentLocation() : GetActorLocation();
}

ATunaSweeperProjectile* ATunaSweeperWeapon::SpawnProjectile(
	UWorld& World,
	TSubclassOf<ATunaSweeperProjectile> ProjectileClassToSpawn,
	const FVector& ShotDirection,
	APawn* InstigatorPawn,
	FName ImpactProfileId,
	FName ProjectileHitEffectId,
	float ProjectileDamageMultiplier,
	int32 ProjectileDamageBonus,
	AActor* AimIntentActor,
	UPrimitiveComponent* AimIntentComponent,
	const FVector& AimIntentWorldPoint,
	bool bHasAimIntentWorldPoint,
	const FTunaSweeperBurnSpec& BurnSpec,
	const FGuid& BurnApplicationId,
	int32 PenetrationTier)
{
	const FTransform SpawnTransform(ShotDirection.Rotation(), GetProjectileSpawnLocation());
	ATunaSweeperProjectile* SpawnedProjectile = World.SpawnActorDeferred<ATunaSweeperProjectile>(
		ProjectileClassToSpawn, SpawnTransform, this, InstigatorPawn, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (SpawnedProjectile)
	{
		const float BaseDamageAmount = ProjectileClassToSpawn->GetDefaultObject<ATunaSweeperProjectile>()->GetDamageAmount();
		const float ModifiedDamageAmount = TunaSweeperProjectileDamage::Calculate(
			BaseDamageAmount, ProjectileDamageMultiplier, ProjectileDamageBonus);
		SpawnedProjectile->SetDamageAmount(ModifiedDamageAmount);
		SpawnedProjectile->SetPenetrationTier(PenetrationTier);
		SpawnedProjectile->SetBurnSpec(BurnSpec);
		SpawnedProjectile->SetBurnApplicationId(BurnApplicationId);
		SpawnedProjectile->SetImpactProfileId(ImpactProfileId);
		SpawnedProjectile->SetHitEffectId(ProjectileHitEffectId);
		SpawnedProjectile->SetAimIntent(
			AimIntentActor,
			AimIntentComponent,
			AimIntentWorldPoint,
			bHasAimIntentWorldPoint);
		if (InstigatorPawn)
			if (const auto* Participant = InstigatorPawn->FindComponentByClass<UWaveDefenseParticipantComponent>())
				if (AWaveDefenseDirector* Director = Participant->GetDirector())
				{
					auto* Ownership = NewObject<UWaveDefenseParticipantComponent>(SpawnedProjectile);
					Ownership->Initialize(Director, Participant->GetRunId(), Participant->GetToken(), Participant->GetRole());
					Ownership->RegisterComponent();
					auto* Faction = NewObject<UTunaSweeperFactionComponent>(SpawnedProjectile);
					Faction->SetFactionId(TunaSweeperFactionIds::Enemy);
					Faction->SetCanBeCombatTarget(false);
					Faction->RegisterComponent();
					Director->RegisterOwnedActor(SpawnedProjectile);
				}
		SpawnedProjectile->FinishSpawning(SpawnTransform);
		IgnoreNearbyPlayerPassthroughCovers(SpawnedProjectile, InstigatorPawn);
	}

	return SpawnedProjectile;
}

TSubclassOf<ATunaSweeperProjectile> ATunaSweeperWeapon::ResolveProjectileClass() const
{
	if (TSubclassOf<ATunaSweeperProjectile> LoadedClass = ProjectileClass.LoadSynchronous())
	{
		return LoadedClass;
	}
	return ATunaSweeperProjectile::StaticClass();
}

int32 ATunaSweeperWeapon::GetProjectileDamage(float Multiplier, int32 Bonus) const
{
	const ATunaSweeperProjectile* Defaults = ResolveProjectileClass()->GetDefaultObject<ATunaSweeperProjectile>();
	return static_cast<int32>(TunaSweeperCombatValue::Round(
		TunaSweeperProjectileDamage::Calculate(Defaults->GetDamageAmount(), Multiplier, Bonus)));
}

bool ATunaSweeperWeapon::ApplyVisualDefinition(const FTunaSweeperWeaponVisualDefinition& Visual)
{
	UStaticMesh* LoadedMeshAsset = Cast<UStaticMesh>(Visual.Mesh.TryLoad());
	UMaterialInterface* Material = Cast<UMaterialInterface>(Visual.Material.TryLoad());
	if (!LoadedMeshAsset || !Material)
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot load weapon visual assets for %s"), *GetPathName());
		return false;
	}
	const FBox Bounds = LoadedMeshAsset->GetBoundingBox();
	const FVector Size = Bounds.GetSize();
	FRotator Rotation = Visual.Rotation;
	if (Visual.bAlignLongestAxisToX)
	{
		FRotator Alignment = FRotator::ZeroRotator;
		if (Size.Z > Size.X && Size.Z > Size.Y) Alignment = FRotator(90, 0, 0);
		else if (Size.Y > Size.X) Alignment = FRotator(0, -90, 0);
		Rotation = (Visual.Rotation.Quaternion() * Alignment.Quaternion()).Rotator();
	}
	FVector Scale = Visual.Scale;
	if (Visual.FitLengthCm > 0) Scale *= Visual.FitLengthCm / FMath::Max(1.0, (Size * Scale).GetMax());
	FVector Location = Visual.Location;
	if (Visual.bCenterOnBounds) Location -= Rotation.RotateVector(Bounds.GetCenter() * Scale);
	SetWeaponMeshOverride(LoadedMeshAsset, Material, Location, Rotation, Scale);
	return true;
}
