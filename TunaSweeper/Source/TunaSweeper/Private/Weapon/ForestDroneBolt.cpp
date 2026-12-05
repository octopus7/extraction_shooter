#include "Weapon/ForestDroneBolt.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInterface.h"

AForestDroneBolt::AForestDroneBolt()
{
	// Keep the standard swept point damage and the player's near-miss checks.
	PrimaryActorTick.bCanEverTick = true;
	bStopsOnProtectedActors = true;
	CollisionComponent->InitSphereRadius(4.5f);
	ProjectileMovement->InitialSpeed = 950.f;
	ProjectileMovement->MaxSpeed = 950.f;
	ProjectileMovement->OnProjectileStop.AddDynamic(this, &AForestDroneBolt::OnFlightStopped);
	DamageAmount = 7.f;
	LifeSeconds = 1.6f;
	VisualMesh->SetRelativeScale3D(FVector(0.5f, 0.095f, 0.095f));
	VisualMesh->SetRelativeLocation(FVector(-20.f, 0.f, 0.f));
	VisualMesh->SetCastShadow(false);
	VisualMesh->SetReceivesDecals(false);
	BoltMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(
		TEXT("/Game/Characters/ForestDrone/M_ForestDrone_Bolt.M_ForestDrone_Bolt")));
}

void AForestDroneBolt::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = BoltMaterial.LoadSynchronous())
		VisualMesh->SetMaterial(0, Material);
}

void AForestDroneBolt::OnFlightStopped(const FHitResult& Hit)
{
	// A world-geometry sweep may stop on a shape that has no gameplay actor to receive a hit.
	Destroy();
}
