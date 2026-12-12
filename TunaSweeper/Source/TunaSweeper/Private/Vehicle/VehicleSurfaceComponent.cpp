#include "Vehicle/VehicleSurfaceComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "Vehicle/TunaSweeperATVActor.h"

namespace VehicleSurface
{
	constexpr float MinSpeed = 14.f;
	constexpr float StampLength = 64.f;
	constexpr int32 MaxPrints = 160;
	constexpr int32 MaxParticles = 320;
	constexpr float Gravity = 980.f;
	constexpr float PrintHold = 1.65f;
	constexpr float PrintFade = 1.45f;
}

UVehicleSurfaceComponent::UVehicleSurfaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Clay(TEXT("/Game/FX/VehicleSurface/M_VehicleMud.M_VehicleMud"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rubber(TEXT("/Game/FX/VehicleSurface/M_TirePrint.M_TirePrint"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SprayFX(TEXT("/Game/FX/VehicleSurface/M_TireSpray.M_TireSpray"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	MudMaterial = Clay.Object;
	TreadMaterial = Rubber.Object;
	SprayMaterial = SprayFX.Object;
	Quad = Plane.Object;
}

void UVehicleSurfaceComponent::BeginPlay()
{
	Super::BeginPlay();
	Vehicle = Cast<ATunaSweeperATVActor>(GetOwner());
	if (!Vehicle || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Random.Initialize(int32(Vehicle->GetUniqueID()));
}

void UVehicleSurfaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Vehicle || DeltaTime <= 0.f) return;
	// Expire the old batch first. Newly sampled contacts occurred within this frame.
	for (int32 Index = Particles.Num() - 1; Index >= 0; --Index)
	{
		FParticle& P = Particles[Index];
		P.Age += DeltaTime;
		if (P.Age >= P.Lifetime) Particles.RemoveAtSwap(Index, EAllowShrinking::No);
	}
	if (Vehicle->IsVehicleDestroyed() || Vehicle->IsHidden() || !Vehicle->VehicleMovement->IsActive())
	{
		for (FWheelTrail& Trail : Trails) Trail = {};
		UpdateMud(DeltaTime, 0, false);
	}
	else SampleWheels(DeltaTime);

	if (Spray || !Particles.IsEmpty()) Animate();
	// Keep a bounded pool while driving. Release parked vehicles' components once the last print fades.
	if (!Prints.IsEmpty() && GetWorld()->GetTimeSeconds() >= Prints[(NextPrint + Prints.Num() - 1) % Prints.Num()].Expires)
	{
		for (const FPrint& Item : Prints)
			if (UDecalComponent* Mark = Item.Decal.Get()) Mark->DestroyComponent();
		Prints.Reset();
		NextPrint = 0;
	}
}

void UVehicleSurfaceComponent::SampleWheels(float DeltaTime)
{
	using namespace VehicleSurface;
	UChaosWheeledVehicleMovementComponent* Movement = Vehicle->VehicleMovement;
	const float Speed = Vehicle->GetVelocity().Size2D();
	const UForestWaterContactSubsystem* Water = GetWorld()->GetSubsystem<UForestWaterContactSubsystem>();
	const FVector Right = Vehicle->GetActorRightVector().GetSafeNormal2D();
	float DirtDistance = 0;
	bool bInWater = false;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Trails); ++Index)
	{
		FWheelTrail& Trail = Trails[Index];
		if (Index >= Movement->GetNumWheels() || !Movement->Wheels.IsValidIndex(Index) || !Movement->Wheels[Index])
		{
			Trail = {};
			continue;
		}
		const FWheelStatus& Hit = Movement->GetWheelState(Index);
		if (!Hit.bIsValid || !Hit.bInContact || Hit.ContactPoint.ContainsNaN())
		{
			Trail = {};
			continue;
		}
		const FVector Ground = Hit.ContactPoint;
		const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
		double WaterZ = Ground.Z;
		const bool bWet = (Water && (Water->FindSurface(Ground, Trail.Surface == ESurface::Water ? .5 : 1.5, WaterZ) ||
			Water->FindPuddle(Ground, WaterZ))) || Surface == SurfaceType6;
		const ESurface Current = bWet ? ESurface::Water : (Surface == SurfaceType9 ? ESurface::Dirt : ESurface::Dry);
		bInWater |= bWet;

		const FVector Point(Ground.X, Ground.Y, WaterZ);
		const FVector Step = Point - Trail.Contact;
		const float Distance = Step.Size2D();
		// Break the stroke at surface changes, teleports, hard reversals and stops.
		const bool bBreak = Current != Trail.Surface || Current == ESurface::Dry || Speed < MinSpeed ||
			Distance > FMath::Min(260.f, Speed * DeltaTime * 2.5f + 65.f) ||
			FVector::DotProduct(Trail.Contact - Trail.Stamp, Step) < -1.;
		if (bBreak)
		{
			Trail = {Point, Point, Current, 0};
			continue;
		}
		const FVector Previous = Trail.Contact;
		Trail.Contact = Point;
		if (Distance < .05f) continue;
		const FVector Travel = Step.GetSafeNormal2D();
		const FVector Outward = Right * (Index % 2 == 0 ? -1. : 1.);
		const float Slip = Hit.bIsSkidding || Hit.bIsSlipping ? FMath::Clamp(FMath::Max(FMath::Abs(Hit.SkidMagnitude),
			FMath::Abs(Hit.SlipMagnitude)) / 360.f, .25f, 1.f) : 0.f;
		const float Width = FMath::Clamp(Movement->Wheels[Index]->WheelWidth, 12.f, 55.f);
		if (!bWet)
		{
			DirtDistance += .25f * Distance * (1.f + Slip);
			// Rear wheels normally re-trace the fronts. Only add the second pair during turns
			// or when the rear wheel on this side is off the soil.
			const bool bShow = Index >= 2 || FMath::Abs(Movement->Wheels[Index]->GetSteerAngle()) > 8.f ||
				Slip > .3f || Trails[Index + 2].Surface != ESurface::Dirt;
			if (bShow)
			{
				const FVector Normal = (Hit.HitLocation - Ground).GetSafeNormal();
				const FVector Up = Normal.Z > .58 ? Normal : FVector::UpVector;
				const FVector Axis = (Point - Trail.Stamp).GetSafeNormal();
				for (int32 Part = 0; Part < 4 && (Point - Trail.Stamp).SizeSquared() >= FMath::Square(StampLength); ++Part)
				{
					const FVector End = Trail.Stamp + Axis * StampLength;
					Print(Trail.Stamp, End, Up, Width, (Index >= 2 ? .69f : .42f) + Slip * .22f);
					Trail.Stamp = End;
				}
			}
			else Trail.Stamp = Point;
		}
		else Trail.Stamp = Point;

		// Distance sampling keeps the spray continuous even at low frame rates. The leading
		// axle throws the bow wave, the trailing axle lifts most of the loose earth.
		const bool bLeading = (Index < 2) == (FVector::DotProduct(Travel, Vehicle->GetActorForwardVector()) > 0.);
		const float Rate = bWet ? (bLeading ? 1.f/14.f : 1.f/24.f) : (bLeading ? .015f : .034f) * (1.f + Slip);
		const float Count = Distance * Rate;
		float First = 1.f - Trail.Emission;
		Trail.Emission = FMath::Frac(Trail.Emission + Count);
		for (int32 Burst = 0; Burst < 9 && First <= Count; ++Burst, First += 1.f)
		{
			const float Fraction = First / Count;
			const FVector Origin = Previous + Step * Fraction + Outward * (.36f * Width);
			Emit(Origin, Travel, Outward, Speed, Slip, bWet, DeltaTime * (1.f - Fraction));
		}
	}
	UpdateMud(DeltaTime, DirtDistance, bInWater);
}

void UVehicleSurfaceComponent::UpdateMud(float DeltaTime, float DirtDistance, bool bInWater)
{
	if (bInWater)
	{
		MudAmount = PeakMud = MudHoldLeft = 0.f;
		RestoreOverlay();
		return;
	}
	if (DirtDistance > 0.f)
	{
		MudAmount = FMath::Min(1.f, MudAmount + DirtDistance / FMath::Max(10.f, FullMudDistance));
		PeakMud = MudAmount;
		MudHoldLeft = MudHoldSeconds;
	}
	else if (MudAmount > 0.f)
	{
		const float FadeTime = FMath::Max(0.f, DeltaTime - MudHoldLeft);
		MudHoldLeft = FMath::Max(0.f, MudHoldLeft - DeltaTime);
		MudAmount = FMath::Max(0.f, MudAmount - FadeTime * PeakMud / FMath::Max(.1f, MudFadeSeconds));
	}
	else return;

	if (MudAmount <= 0.f)
	{
		RestoreOverlay();
		return;
	}
	if (!Mud && MudMaterial)
	{
		Mud = UMaterialInstanceDynamic::Create(MudMaterial, this);
		Mud->SetScalarParameterValue(TEXT("MudHeight"), MudHeight);
		SavedOverlay = Vehicle->VehicleMesh->GetOverlayMaterial();
		Vehicle->VehicleMesh->SetOverlayMaterial(Mud);
	}
	if (Mud) Mud->SetScalarParameterValue(TEXT("MudAmount"), MudAmount);
}

void UVehicleSurfaceComponent::RestoreOverlay()
{
	if (!Mud) return;
	if (Vehicle && IsValid(Vehicle->VehicleMesh) && Vehicle->VehicleMesh->GetOverlayMaterial() == Mud)
		Vehicle->VehicleMesh->SetOverlayMaterial(SavedOverlay);
	SavedOverlay = nullptr;
	Mud = nullptr;
}

void UVehicleSurfaceComponent::Print(const FVector& From, const FVector& To, const FVector& Up, float Width, float Strength)
{
	using namespace VehicleSurface;
	if (!TreadMaterial) return;
	if (NextPrint == Prints.Num()) Prints.AddDefaulted();
	FPrint& Item = Prints[NextPrint];
	NextPrint = (NextPrint + 1) % MaxPrints;
	UDecalComponent* Mark = Item.Decal.Get();
	if (!Mark)
	{
		Mark = NewObject<UDecalComponent>(Vehicle, NAME_None, RF_Transient);
		Mark->SetDecalMaterial(TreadMaterial);
		Mark->SetFadeScreenSize(.0004f);
		Mark->SetAbsolute(true, true, true);
		Item.Decal = Mark;
	}
	// Z follows travel and Y spans the tyre. Keep the projection shallow on sloped banks.
	Mark->DecalSize = FVector(6, Width * .56f, StampLength * .506f);
	Mark->SetWorldLocationAndRotation((From + To) * .5, FRotationMatrix::MakeFromXZ(-Up, To - From).ToQuat());
	Mark->SetDecalColor(FLinearColor(Strength, 1, 1, 1));
	if (!Mark->IsRegistered()) Mark->RegisterComponent();
	Mark->SetFadeOut(PrintHold, PrintFade, false);
	Mark->SetLifeSpan(0); // Reuse the component after the material has faded.
	Item.Expires = GetWorld()->GetTimeSeconds() + PrintHold + PrintFade;
}

void UVehicleSurfaceComponent::Emit(const FVector& Origin, const FVector& Travel, const FVector& Outward,
	float Speed, float Slip, bool bWater, float Age)
{
	using namespace VehicleSurface;
	if (!SprayMaterial || !Quad || (bWater && SplashStrength <= 0.f)) return;
	const float MaxSpeed = bWater ? FMath::Max(100.f, FullSplashSpeed) : 1450.f;
	const float Power = FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);
	auto Add = [&](EParticle Kind, float Side, float Along, float Rise, float Life, float Size)
	{
		if (Particles.Num() >= MaxParticles) return;
		const FVector Position = Origin + Outward * Random.FRandRange(0, 6) + FVector::UpVector * 2.;
		Particles.Add(FParticle{Kind, Position, Outward * Side + Travel * Along + FVector::UpVector * Rise,
			FMath::Min(Age, Life * .5f), Life, Size, Random.FRand()});
	};

	if (bWater)
	{
		const float Force = (.10f + .90f * Power) * SplashStrength;
		const float Lateral = 575.f * Force;
		const float Up = 295.f * Force;
		const float Wake = Speed * .18f;
		Add(EParticle::Spray, Lateral * Random.FRandRange(.52f, .96f), Wake, Up * Random.FRandRange(.65f, .94f),
			FMath::Min(.10f + .32f * Power, 1.44f * Up / Gravity), (14.f + 43.f * Force) * Random.FRandRange(.76f, 1.25f));
		Add(EParticle::Foam, Lateral * Random.FRandRange(.13f, .32f), -15.f, 0, .28f + Power * .17f, 18.f + 38.f * Force);
		const int32 Drops = 1 + (Random.FRand() < Power ? 1 : 0);
		for (int32 i = 0; i < Drops; ++i)
		{
			const float Rise = Up * Random.FRandRange(.68f, 1.35f);
			Add(EParticle::Drop, Lateral * Random.FRandRange(.55f, 1.18f), Wake * Random.FRandRange(-.35f, 1.6f),
				Rise, 2.f * Rise / Gravity, (3.f + 8.f * Force) * Random.FRandRange(.5f, 1.15f));
		}
	}
	else
	{
		const float Force = .26f + .74f * Power + .28f * Slip;
		Add(EParticle::Dust, Random.FRandRange(13, 62), -58.f * Force, 40.f + 50.f * Force, .36f + .21f * Force, 30.f + 55.f * Force);
		const int32 Clods = 1 + FMath::RoundToInt(Force);
		for (int32 i = 0; i < Clods; ++i)
		{
			const float Rise = Random.FRandRange(105, 255) * Force;
			Add(EParticle::Clod, Random.FRandRange(-12, 125) * Force, -Random.FRandRange(135, 379) * Force, Rise,
				2.f * Rise / Gravity, Random.FRandRange(3.4f, 9.6f) * Force);
		}
	}
}

void UVehicleSurfaceComponent::Animate()
{
	using namespace VehicleSurface;
	if (Particles.IsEmpty())
	{
		if (Spray && Spray->GetInstanceCount()) Spray->ClearInstances();
		return;
	}
	if (!Spray)
	{
		Spray = NewObject<UInstancedStaticMeshComponent>(Vehicle, NAME_None, RF_Transient);
		Spray->SetMobility(EComponentMobility::Movable);
		Spray->SetAbsolute(true, true, true);
		Spray->SetCanEverAffectNavigation(false);
		Spray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Spray->SetGenerateOverlapEvents(false);
		Spray->SetCastShadow(false);
		Spray->SetReceivesDecals(false);
		Spray->SetTranslucentSortPriority(8);
		Spray->SetStaticMesh(Quad);
		Spray->SetMaterial(0, SprayMaterial);
		Spray->SetNumCustomDataFloats(3);
		Spray->RegisterComponent();
	}
	// Each particle follows its own world-space trajectory. Batch the five types in one draw.
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	const FVector TowardCamera = Camera ? -Camera->GetCameraRotation().Vector() : FVector::UpVector;
	const FQuat Facing = FRotationMatrix::MakeFromZ(TowardCamera).ToQuat();
	Poses.Reset();
	Visuals.Reset();
	for (const FParticle& P : Particles)
	{
		const float T = P.Age / P.Lifetime;
		const bool bFoam = P.Kind == EParticle::Foam;
		const bool bDust = P.Kind == EParticle::Dust;
		const bool bDrop = P.Kind == EParticle::Drop;
		const bool bSpray = P.Kind == EParticle::Spray;
		const bool bCloud = bFoam || bDust || bSpray;
		const float GravityZ = bFoam || bDust ? 0.f : Gravity;
		FVector Position = P.Origin + P.Velocity * P.Age;
		Position.Z -= .5f * GravityZ * P.Age * P.Age;
		FQuat Rotation = (bFoam ? FQuat::Identity : Facing) * FQuat(FVector::UpVector, P.Seed * 6.28f + T * 2.f);
		if (bDrop)
		{
			const FVector Flight = P.Velocity - FVector::UpVector * (Gravity * P.Age);
			if (FVector::VectorPlaneProject(Flight, TowardCamera).SizeSquared() > .01)
				Rotation = FRotationMatrix::MakeFromZY(TowardCamera, Flight).ToQuat();
		}
		const float Size = P.Diameter * (bCloud ? .52f + T * .89f : 1.f - .31f * T) * .01f;
		const float Opacity = FMath::Clamp((1.f - T) * (bCloud ? 1.5f : 4.f), 0.f, 1.f);
		Poses.Emplace(Rotation, Position, FVector(Size, Size * (bDrop ? 1.96f : 1.f), 1));
		Visuals.Add(float(P.Kind));
		Visuals.Add(Opacity);
		Visuals.Add(P.Seed);
	}
	// The particle count varies each frame. Retain the high water mark between bursts.
	const int32 Live = Poses.Num();
	const int32 Existing = Spray->GetInstanceCount();
	for (int32 i = Existing; i < Live; ++i) Spray->AddInstance(Poses[i], true);
	for (int32 i = Live; i < Existing; ++i)
		Poses.Emplace(FQuat::Identity, Poses[0].GetLocation(), FVector::ZeroVector);
	Spray->BatchUpdateInstancesTransforms(0, Poses, true, false, true);
	Spray->SetCustomData(0, Live - 1, Visuals, true);
}

void UVehicleSurfaceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreOverlay();
	for (const FPrint& Item : Prints)
		if (UDecalComponent* Mark = Item.Decal.Get()) Mark->DestroyComponent();
	if (IsValid(Spray)) Spray->DestroyComponent();
	Super::EndPlay(EndPlayReason);
}
