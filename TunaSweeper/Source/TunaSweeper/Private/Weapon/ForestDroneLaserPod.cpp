#include "Weapon/ForestDroneLaserPod.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Weapon/ForestDroneBolt.h"

AForestDroneLaserPod::AForestDroneLaserPod()
{
	PodMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PodMesh"));
	SetRootComponent(PodMesh);
	PodMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PodMesh->SetGenerateOverlapEvents(false);
	PodMesh->SetCanEverAffectNavigation(false);
	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(PodMesh);
	Muzzle->SetRelativeLocation(FVector(16.f, 0.f, -7.5f));
	MeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(
		TEXT("/Game/Characters/ForestDrone/SM_ForestDrone_LaserPod.SM_ForestDrone_LaserPod")));
	ShotSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
		TEXT("/Game/Characters/ForestDrone/S_ForestDrone_Pulse.S_ForestDrone_Pulse")));
	BoltClass = AForestDroneBolt::StaticClass();
}

void AForestDroneLaserPod::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PodMesh->SetStaticMesh(MeshAsset.LoadSynchronous());
}

FVector AForestDroneLaserPod::GetMuzzleLocation() const
{
	return Muzzle->GetComponentLocation();
}

bool AForestDroneLaserPod::IsReadyToFire() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() >= NextShotTime;
}

bool AForestDroneLaserPod::TryFire(APawn& Shooter, const FVector& AimPoint)
{
	if (!IsReadyToFire() || !EmitShot(&Shooter, AimPoint)) return false;
	NextShotTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.05f, ShotInterval);
	return true;
}

bool AForestDroneLaserPod::EmitShot_Implementation(APawn* Shooter, FVector AimPoint)
{
	const FVector Origin = GetMuzzleLocation();
	const FVector Direction = (AimPoint - Origin).GetSafeNormal();
	if (!IsValid(Shooter) || !BoltClass || Direction.IsNearlyZero()) return false;
	FActorSpawnParameters Params;
	Params.Owner = Shooter;
	Params.Instigator = Shooter;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATunaSweeperProjectile* Bolt = GetWorld()->SpawnActor<ATunaSweeperProjectile>(BoltClass, Origin, Direction.Rotation(), Params);
	if (!Bolt) return false;
	Bolt->IgnoreActor(this);
	if (USoundBase* Sound = ShotSound.LoadSynchronous())
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Origin);
	return true;
}
