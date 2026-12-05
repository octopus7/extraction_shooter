#include "AI/ForestDroneSmokePuff.h"

#include "Components/MaterialBillboardComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float PuffLifetime = 1.15f;
}

AForestDroneSmokePuff::AForestDroneSmokePuff()
{
	PrimaryActorTick.bCanEverTick = true;
	SmokeBillboard = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("SmokeBillboard"));
	SetRootComponent(SmokeBillboard);
	SmokeBillboard->SetCanEverAffectNavigation(false);
	SmokeBillboard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SmokeBillboard->SetGenerateOverlapEvents(false);
	SmokeBillboard->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Game/Characters/ForestDrone/M_ForestDrone_CrashSmoke.M_ForestDrone_CrashSmoke"));
	SmokeBillboard->AddElement(Material.Object, nullptr, false, 51.f, 48.f, nullptr);
}

void AForestDroneSmokePuff::BeginPlay()
{
	Super::BeginPlay();
	SmokeMaterial = UMaterialInstanceDynamic::Create(SmokeBillboard->GetMaterial(0), this);
	if (!SmokeMaterial)
	{
		Destroy();
		return;
	}
	const float Phase = FMath::FRand();
	const float Angle = Phase * 2.f * PI;
	Drift = FVector(FMath::Cos(Angle) * 9.f, FMath::Sin(Angle) * 9.f, 35.f + 12.f * Phase);
	SmokeMaterial->SetScalarParameterValue(TEXT("WispSeed"), Phase);
	SmokeMaterial->SetScalarParameterValue(TEXT("PuffAge"), 0.f);
	SmokeBillboard->SetMaterial(0, SmokeMaterial);
}

void AForestDroneSmokePuff::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= PuffLifetime)
	{
		Destroy();
		return;
	}
	AddActorWorldOffset(Drift * DeltaSeconds);
	SmokeMaterial->SetScalarParameterValue(TEXT("PuffAge"), Age / PuffLifetime);
}
