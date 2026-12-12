#include "AI/TunaSweeperRollingBomberSpawner.h"
#include "Combat/TunaSweeperCombatValue.h"

#include "AI/TunaSweeperRollingBomber.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "Component/TunaSweeperVisionSubjectComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"
#include "Subsystem/TunaSweeperRaidPlacementSubsystem.h"
#include "UObject/ConstructorHelpers.h"

namespace TunaSweeperRollingBomberSpawner
{
	const TCHAR* DefaultRollingBomberClassPath = TEXT("/Script/TunaSweeper.TunaSweeperRollingBomber");
	const TCHAR* DefaultLaunchSoundPath =
		TEXT("/Game/Audio/SFX/SFX_RollingBomberSpawnerLaunch_FM.SFX_RollingBomberSpawnerLaunch_FM");
	constexpr int32 ProceduralSampleRate = 48000;
	constexpr int32 ProceduralChannelCount = 1;
	constexpr float ProceduralSoundDurationSeconds = 0.42f;
	constexpr float LaunchSpeedScale = 0.5f;
	constexpr float LaunchPitchScale = 0.6f;
	constexpr float LaunchPointHeight = 55.0f;
	constexpr float FallbackSpawnHeight = 35.0f;

	float CalculateEnvelope(float TimeSeconds, float DurationSeconds)
	{
		constexpr float AttackSeconds = 0.018f;
		constexpr float ReleaseSeconds = 0.16f;
		const float AttackAlpha = FMath::Clamp(TimeSeconds / AttackSeconds, 0.0f, 1.0f);
		const float ReleaseAlpha = FMath::Clamp((DurationSeconds - TimeSeconds) / ReleaseSeconds, 0.0f, 1.0f);
		return FMath::Min(AttackAlpha, ReleaseAlpha);
	}
}

ATunaSweeperRollingBomberSpawner::ATunaSweeperRollingBomberSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(true);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	TowerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerMesh"));
	TowerMesh->SetupAttachment(SceneRoot);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TowerAsset(
		TEXT("/Game/Characters/RollingBomber/SM_RB_Tower.SM_RB_Tower"));
	TowerMesh->SetStaticMesh(TowerAsset.Object);
	TowerMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	TowerMesh->SetCollisionObjectType(ECC_WorldDynamic);
	TowerMesh->SetCollisionResponseToAllChannels(ECR_Block);

	LaunchPoint = CreateDefaultSubobject<USceneComponent>(TEXT("LaunchPoint"));
	LaunchPoint->SetupAttachment(SceneRoot);
	LaunchPoint->SetRelativeLocation(FVector(0.0f, 0.0f, TunaSweeperRollingBomberSpawner::LaunchPointHeight));

	VisionSubjectComponent = CreateDefaultSubobject<UTunaSweeperVisionSubjectComponent>(TEXT("VisionSubject"));
	FactionComponent = CreateDefaultSubobject<UTunaSweeperFactionComponent>(TEXT("FactionComponent"));
	FactionComponent->SetFactionId(TunaSweeperFactionIds::Enemy);

	RollingBomberClass = TSoftClassPtr<ATunaSweeperRollingBomber>(
		FSoftObjectPath(TunaSweeperRollingBomberSpawner::DefaultRollingBomberClassPath));
	LaunchSound = TSoftObjectPtr<USoundBase>(
		FSoftObjectPath(TunaSweeperRollingBomberSpawner::DefaultLaunchSoundPath));
}

void ATunaSweeperRollingBomberSpawner::BeginPlay()
{
	Super::BeginPlay();

	bSpawnerDestroyed = false;
	bSpawnerActivated = false;
	MaxHealth = FMath::Max(1.0f, TunaSweeperCombatValue::Round(MaxHealth));
	CurrentHealth = MaxHealth;
	InitialSpawnCount = FMath::Max(1, InitialSpawnCount);
	MaxSpawnCount = FMath::Max(InitialSpawnCount, MaxSpawnCount);
	WaveIntervalSeconds = FMath::Max(0.01f, WaveIntervalSeconds);
	SpawnIntervalSeconds = FMath::Max(0.01f, SpawnIntervalSeconds);
	ActivationCheckIntervalSeconds = FMath::Max(0.01f, ActivationCheckIntervalSeconds);
	CurrentWaveSpawnCount = FMath::Clamp(InitialSpawnCount, 1, MaxSpawnCount);

	if (IsPlayerWithinActivationRange())
	{
		ActivateSpawner();
	}
	else
	{
		StartActivationCheck();
	}
}

void ATunaSweeperRollingBomberSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopSpawning();
	ActiveProceduralLaunchSounds.Reset();

	Super::EndPlay(EndPlayReason);
}

float ATunaSweeperRollingBomberSpawner::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	if (bSpawnerDestroyed || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}
	if (const UWorld* World = GetWorld())
	{
		const AActor* FactionSource = DamageCauser
			? DamageCauser
			: static_cast<AActor*>(EventInstigator);
		if (const UTunaSweeperFactionSubsystem* FactionSubsystem =
			World->GetSubsystem<UTunaSweeperFactionSubsystem>();
			FactionSubsystem && !FactionSubsystem->CanApplyCombatEffect(FactionSource, this))
		{
			return 0.0f;
		}
	}

	const float AppliedDamage = FMath::Min(CurrentHealth, TunaSweeperCombatValue::Round(DamageAmount));
	if (AppliedDamage <= 0.0f) return 0.0f;
	CurrentHealth = FMath::Max(0.0f, CurrentHealth - AppliedDamage);
	if (CurrentHealth <= 0.0f)
	{
		if (EventInstigator && EventInstigator->IsPlayerController())
		{
			if (UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>())
			{
				TunaGameInstance->AddRaidExperience(ExperienceValue);
			}
		}
		DestroySpawner();
	}

	return AppliedDamage;
}

void ATunaSweeperRollingBomberSpawner::ConfigureSpawnerDefaults(
	const TSoftClassPtr<ATunaSweeperRollingBomber>& InRollingBomberClass,
	const TSoftObjectPtr<USoundBase>& InLaunchSound,
	int32 InInitialSpawnCount,
	int32 InMaxSpawnCount,
	float InWaveIntervalSeconds,
	float InSpawnIntervalSeconds,
	float InLaunchSpeedMin,
	float InLaunchSpeedMax,
	float InLaunchPitchMinDegrees,
	float InLaunchPitchMaxDegrees,
	float InMaxHealth,
	int32 InExperienceValue)
{
	if (!InRollingBomberClass.IsNull())
	{
		RollingBomberClass = InRollingBomberClass;
	}
	if (!InLaunchSound.IsNull())
	{
		LaunchSound = InLaunchSound;
	}

	InitialSpawnCount = FMath::Max(1, InInitialSpawnCount);
	MaxSpawnCount = FMath::Max(InitialSpawnCount, InMaxSpawnCount);
	WaveIntervalSeconds = FMath::Max(0.01f, InWaveIntervalSeconds);
	SpawnIntervalSeconds = FMath::Max(0.01f, InSpawnIntervalSeconds);
	LaunchSpeedMin = FMath::Max(0.0f, InLaunchSpeedMin * TunaSweeperRollingBomberSpawner::LaunchSpeedScale);
	LaunchSpeedMax = FMath::Max(
		LaunchSpeedMin,
		InLaunchSpeedMax * TunaSweeperRollingBomberSpawner::LaunchSpeedScale);
	LaunchPitchMinDegrees = FMath::Clamp(
		InLaunchPitchMinDegrees * TunaSweeperRollingBomberSpawner::LaunchPitchScale,
		0.0f,
		89.0f);
	LaunchPitchMaxDegrees = FMath::Clamp(
		InLaunchPitchMaxDegrees * TunaSweeperRollingBomberSpawner::LaunchPitchScale,
		LaunchPitchMinDegrees,
		89.0f);
	MaxHealth = FMath::Max(1.0f, TunaSweeperCombatValue::Round(InMaxHealth));
	CurrentHealth = MaxHealth;
	ExperienceValue = FMath::Max(0, InExperienceValue);
	CurrentWaveSpawnCount = FMath::Clamp(InitialSpawnCount, 1, MaxSpawnCount);
}

void ATunaSweeperRollingBomberSpawner::StartActivationCheck()
{
	if (bSpawnerDestroyed || bSpawnerActivated)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().SetTimer(
		ActivationTimerHandle,
		this,
		&ATunaSweeperRollingBomberSpawner::CheckActivationRange,
		ActivationCheckIntervalSeconds,
		true,
		0.0f);
}

void ATunaSweeperRollingBomberSpawner::CheckActivationRange()
{
	if (bSpawnerDestroyed)
	{
		StopSpawning();
		return;
	}

	if (bSpawnerActivated)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(ActivationTimerHandle);
		}
		return;
	}

	if (IsPlayerWithinActivationRange())
	{
		ActivateSpawner();
	}
}

void ATunaSweeperRollingBomberSpawner::ActivateSpawner()
{
	if (bSpawnerDestroyed || bSpawnerActivated)
	{
		return;
	}

	bSpawnerActivated = true;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActivationTimerHandle);
	}

	StartWave();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			WaveTimerHandle,
			this,
			&ATunaSweeperRollingBomberSpawner::StartWave,
			WaveIntervalSeconds,
			true,
			WaveIntervalSeconds);
	}
}

void ATunaSweeperRollingBomberSpawner::StartWave()
{
	if (bSpawnerDestroyed || !bSpawnerActivated || PendingSpawnCount > 0)
	{
		return;
	}

	PendingSpawnCount = FMath::Clamp(CurrentWaveSpawnCount, 1, MaxSpawnCount);
	CurrentWaveSpawnCount = FMath::Clamp(CurrentWaveSpawnCount * 2, 1, MaxSpawnCount);
	SpawnNextQueuedRollingBomber();
}

void ATunaSweeperRollingBomberSpawner::SpawnNextQueuedRollingBomber()
{
	if (bSpawnerDestroyed || !bSpawnerActivated)
	{
		StopSpawning();
		return;
	}

	UWorld* World = GetWorld();
	if (!World || PendingSpawnCount <= 0)
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
		}
		return;
	}

	float LaunchYawDegrees = 0.0f;
	const FVector LaunchVelocity = BuildLaunchVelocity(LaunchYawDegrees);
	const FVector SpawnLocation = LaunchPoint
		? LaunchPoint->GetComponentLocation()
		: GetActorLocation() + FVector(0.0f, 0.0f, TunaSweeperRollingBomberSpawner::FallbackSpawnHeight);
	const FRotator SpawnRotation(0.0f, LaunchYawDegrees, 0.0f);

	ATunaSweeperRollingBomber* SpawnedBomber = nullptr;
	if (RollingBomberProfileId.IsNone())
	{
		UClass* BomberClass = RollingBomberClass.LoadSynchronous();
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnedBomber = World->SpawnActor<ATunaSweeperRollingBomber>(
			BomberClass ? BomberClass : ATunaSweeperRollingBomber::StaticClass(), SpawnLocation, SpawnRotation, SpawnParameters);
	}
	else
	{
		auto* Placement = UGameInstance::GetSubsystem<UTunaSweeperRaidPlacementSubsystem>(GetGameInstance());
		if (Placement)
		{
			SpawnedBomber = Cast<ATunaSweeperRollingBomber>(Placement->SpawnEnemyFromProfile(
				*World, RollingBomberProfileId, FTransform(SpawnRotation, SpawnLocation),
				ATunaSweeperRollingBomber::StaticClass(), this));
		}
	}
	if (SpawnedBomber)
	{
		if (UTunaSweeperFactionComponent* SpawnedFaction =
			SpawnedBomber->FindComponentByClass<UTunaSweeperFactionComponent>())
		{
			SpawnedFaction->SetFactionId(
				FactionComponent ? FactionComponent->GetFactionId() : TunaSweeperFactionIds::Enemy);
		}
		SpawnedBomber->LaunchFromSpawner(LaunchVelocity);
		PlayLaunchSound();
	}

	--PendingSpawnCount;
	if (PendingSpawnCount > 0)
	{
		World->GetTimerManager().SetTimer(
			BurstTimerHandle,
			this,
			&ATunaSweeperRollingBomberSpawner::SpawnNextQueuedRollingBomber,
			SpawnIntervalSeconds,
			false);
	}
	else
	{
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}
}

void ATunaSweeperRollingBomberSpawner::StopSpawning()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActivationTimerHandle);
		World->GetTimerManager().ClearTimer(WaveTimerHandle);
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}

	PendingSpawnCount = 0;
}

void ATunaSweeperRollingBomberSpawner::DestroySpawner()
{
	if (bSpawnerDestroyed)
	{
		return;
	}

	bSpawnerDestroyed = true;
	StopSpawning();
	SetActorEnableCollision(false);
	Destroy();
}

ATunaSweeperTopDownCharacter* ATunaSweeperRollingBomberSpawner::ResolvePlayerTarget() const
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	ATunaSweeperTopDownCharacter* PlayerCharacter = Cast<ATunaSweeperTopDownCharacter>(PlayerPawn);
	if (!PlayerCharacter || PlayerCharacter->IsDead())
	{
		return nullptr;
	}
	if (const UWorld* World = GetWorld())
	{
		if (const UTunaSweeperFactionSubsystem* FactionSubsystem =
			World->GetSubsystem<UTunaSweeperFactionSubsystem>();
			FactionSubsystem && !FactionSubsystem->CanTargetActor(this, PlayerCharacter))
		{
			return nullptr;
		}
	}

	return PlayerCharacter;
}

bool ATunaSweeperRollingBomberSpawner::IsPlayerWithinActivationRange() const
{
	const ATunaSweeperTopDownCharacter* PlayerCharacter = ResolvePlayerTarget();
	if (!PlayerCharacter)
	{
		return false;
	}

	return FVector::DistSquared2D(PlayerCharacter->GetActorLocation(), GetActorLocation()) <=
		FMath::Square(FMath::Max(0.0f, ActivationRangeCm));
}

FVector ATunaSweeperRollingBomberSpawner::BuildLaunchVelocity(float& OutYawDegrees) const
{
	OutYawDegrees = FMath::FRandRange(0.0f, 360.0f);
	const float PitchDegrees = FMath::FRandRange(LaunchPitchMinDegrees, LaunchPitchMaxDegrees);
	const float Speed = FMath::FRandRange(LaunchSpeedMin, LaunchSpeedMax);
	const FRotator LaunchRotation(PitchDegrees, OutYawDegrees, 0.0f);
	return LaunchRotation.Vector() * Speed;
}

void ATunaSweeperRollingBomberSpawner::PlayLaunchSound()
{
	if (USoundBase* LoadedLaunchSound = LaunchSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, LoadedLaunchSound, GetActorLocation());
		return;
	}

	PlayProceduralLaunchSound();
}

void ATunaSweeperRollingBomberSpawner::PlayProceduralLaunchSound()
{
	USoundWaveProcedural* ProceduralSound = CreateProceduralLaunchSound();
	if (!ProceduralSound)
	{
		return;
	}

	ActiveProceduralLaunchSounds.Add(ProceduralSound);
	UGameplayStatics::PlaySoundAtLocation(this, ProceduralSound, GetActorLocation());

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const TWeakObjectPtr<ATunaSweeperRollingBomberSpawner> WeakThis(this);
	const TWeakObjectPtr<USoundWaveProcedural> WeakSound(ProceduralSound);
	FTimerHandle CleanupTimerHandle;
	World->GetTimerManager().SetTimer(
		CleanupTimerHandle,
		FTimerDelegate::CreateLambda([WeakThis, WeakSound]()
		{
			ATunaSweeperRollingBomberSpawner* Spawner = WeakThis.Get();
			USoundWaveProcedural* Sound = WeakSound.Get();
			if (!Spawner || !Sound)
			{
				return;
			}

			Spawner->ActiveProceduralLaunchSounds.RemoveAll(
				[Sound](const TObjectPtr<USoundWaveProcedural>& Candidate)
				{
					return Candidate == Sound;
				});
		}),
		TunaSweeperRollingBomberSpawner::ProceduralSoundDurationSeconds + 0.25f,
		false);
}

USoundWaveProcedural* ATunaSweeperRollingBomberSpawner::CreateProceduralLaunchSound()
{
	USoundWaveProcedural* SoundWave = NewObject<USoundWaveProcedural>(this);
	if (!SoundWave)
	{
		return nullptr;
	}

	const int32 SampleCount = FMath::CeilToInt(
		TunaSweeperRollingBomberSpawner::ProceduralSampleRate *
		TunaSweeperRollingBomberSpawner::ProceduralSoundDurationSeconds);
	TArray<uint8> PcmData;
	PcmData.SetNumUninitialized(SampleCount * sizeof(int16));
	int16* Samples = reinterpret_cast<int16*>(PcmData.GetData());

	const float CarrierFrequency = FMath::FRandRange(110.0f, 190.0f);
	const float ModulatorFrequency = FMath::FRandRange(390.0f, 720.0f);
	const float ModulationIndex = FMath::FRandRange(3.5f, 7.5f);
	const float ChirpFrequency = FMath::FRandRange(35.0f, 70.0f);
	const float DurationSeconds = TunaSweeperRollingBomberSpawner::ProceduralSoundDurationSeconds;
	for (int32 SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex)
	{
		const float TimeSeconds = static_cast<float>(SampleIndex) / TunaSweeperRollingBomberSpawner::ProceduralSampleRate;
		const float NormalizedTime = FMath::Clamp(TimeSeconds / DurationSeconds, 0.0f, 1.0f);
		const float Envelope = TunaSweeperRollingBomberSpawner::CalculateEnvelope(TimeSeconds, DurationSeconds);
		const float CarrierSweep = CarrierFrequency + ChirpFrequency * NormalizedTime;
		const float Modulator = FMath::Sin(2.0f * UE_PI * ModulatorFrequency * TimeSeconds) * ModulationIndex * Envelope;
		const float Body = FMath::Sin(2.0f * UE_PI * CarrierSweep * TimeSeconds + Modulator);
		const float Click = FMath::Sin(2.0f * UE_PI * CarrierFrequency * 3.0f * TimeSeconds) * FMath::Pow(1.0f - NormalizedTime, 4.0f);
		const float Sample = FMath::Clamp((Body * 0.75f + Click * 0.25f) * Envelope * 0.45f, -1.0f, 1.0f);
		Samples[SampleIndex] = static_cast<int16>(Sample * 32767.0f);
	}

	SoundWave->SetSampleRate(TunaSweeperRollingBomberSpawner::ProceduralSampleRate);
	SoundWave->NumChannels = TunaSweeperRollingBomberSpawner::ProceduralChannelCount;
	SoundWave->Duration = DurationSeconds;
	SoundWave->bLooping = false;
	SoundWave->SoundGroup = SOUNDGROUP_Effects;
	SoundWave->QueueAudio(PcmData.GetData(), PcmData.Num());
	return SoundWave;
}
