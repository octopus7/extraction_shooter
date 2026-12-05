#include "AI/ForestDroneSmokePuff.h"

#include "Components/MaterialBillboardComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float PuffLifetime = 1.15f;
	constexpr float SmokeFlashSeconds = .105f;
	constexpr float SmokeFlashOpacity = .23f;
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
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SmokeScatter(
		TEXT("/Game/Characters/Hopper/Materials/M_HopperEscapeSmoke.M_HopperEscapeSmoke"));
	EdgeMaterial = SmokeScatter.Object;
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

void AForestDroneSmokePuff::IlluminateEdge(const FVector& LightLocation)
{
	if (!EdgeMaterial || ArcLitSmokeEdge) return;
	// The main soot material is unlit. A small wisp on the light-facing edge receives
	// the momentary blue scatter; the black center and the later exhaust stay intact.
	ArcLitSmokeEdge = NewObject<UMaterialBillboardComponent>(this, TEXT("ArcLitSmokeEdge"), RF_Transient);
	ArcLitSmokeEdge->SetupAttachment(SmokeBillboard);
	ArcLitSmokeEdge->SetRelativeLocation((LightLocation - GetActorLocation()).GetSafeNormal() * 13.f);
	ArcLitSmokeEdge->SetCanEverAffectNavigation(false);
	ArcLitSmokeEdge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArcLitSmokeEdge->SetGenerateOverlapEvents(false);
	ArcLitSmokeEdge->SetCastShadow(false);
	ArcLitSmokeEdge->SetTranslucentSortPriority(1);
	EdgeInstance = UMaterialInstanceDynamic::Create(EdgeMaterial, ArcLitSmokeEdge);
	EdgeInstance->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(.07f, .28f, .88f));
	EdgeInstance->SetScalarParameterValue(TEXT("EmissiveStrength"), .85f);
	EdgeInstance->SetScalarParameterValue(TEXT("Opacity"), SmokeFlashOpacity);
	ArcLitSmokeEdge->AddElement(EdgeInstance, nullptr, false, 13.f, 10.f, nullptr);
	ArcLitSmokeEdge->RegisterComponent();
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
	if (ArcLitSmokeEdge)
	{
		if (Age >= SmokeFlashSeconds)
		{
			ArcLitSmokeEdge->DestroyComponent();
			ArcLitSmokeEdge = nullptr;
			EdgeInstance = nullptr;
		}
		else
		{
			const float Fade = 1.f - Age / SmokeFlashSeconds;
			EdgeInstance->SetScalarParameterValue(TEXT("Opacity"), SmokeFlashOpacity * Fade * Fade);
		}
	}
}
