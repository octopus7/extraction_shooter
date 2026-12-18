#include "BossTest/MantisArena.h"
#include "ArenaGauge.h"
#include "ArenaSeal.h"
#include "ArenaRoar.h"
#include "BossTest/BossBounty.h"
#include "MantisModel.h"
#include "MireWake.h"
#include "ArenaWindup.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Combat/TunaSweeperCombatValue.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "TunaSweeperCollisionChannels.h"
#include "UObject/ConstructorHelpers.h"

namespace MantisArena
{
	using namespace MantisPunch;
	const FVector Home(470, -80, 0);
	const FVector Arch(1115, -80, 0);
	constexpr float PoolRadius = 1320.f;
	constexpr float WakeRadius = 1200.f;
	constexpr float PillarRadius = 94.f;
	constexpr float LineEntry = .24f;
	constexpr float BodyRadius = 215.f;
	constexpr int32 BeatCount = 3;
	constexpr int32 GlobesPerBeat = 4;
	constexpr float FirstBeat = .32f;
	constexpr float PopRadius = 160.f;
	constexpr float RippleTime = .34f;

	FVector Surface(FVector Point)
	{
		Point.Z = 0;
		return Point;
	}

	float WaterRadius(const FVector& Point)
	{
		// Match the rock shelf and its dry approach in M_Lagoon. The shore
		// moves by up to 23 cm. Keep 25 cm clear, then bound the radius using
		// the maximum gradient of the ellipse and four sinusoidal offsets.
		const float X = Point.X;
		const float Y = Point.Y;
		if (X <= -1390.f) return 0.f;
		const float D = FMath::Sqrt(FMath::Square(.95f*X)+Y*Y) - 970.f
			+ 34.f*FMath::Sin(.009f*X+.003f*Y) + 29.f*FMath::Sin(.012f*Y-.004f*X)
			+ 15.f*FMath::Cos(.019f*X+.014f*Y) + 9.f*FMath::Sin(.031f*Y-.017f*X);
		const float H = 352.f + .22f*FMath::Max(-X-820.f, 0.f);
		const float Q = FMath::Max(X+650.f, FMath::Abs(Y)-H);
		const float K = FMath::Max(130.f-FMath::Abs(D-Q), 0.f)/130.f;
		const float Shore = FMath::Min(FMath::Min(D,Q)-32.5f*K*K, X+1390.f);
		return FMath::Max(0.f, (Shore-25.f)/2.4f);
	}

	float Extend(float Progress)
	{
		if (Progress < LineEntry) return Aligned * FMath::SmoothStep(0.f, LineEntry, Progress);
		return FMath::Lerp(Aligned, 1.f, FMath::SmoothStep(LineEntry, .54f, Progress));
	}
}

AMantisArenaMode::AMantisArenaMode()
{
	// Use the isolated rifle kit and the existing Home/death reset flow.
	bTentacleTest = true;
	HUDClass = AMantisArenaHUD::StaticClass();
}

float AMantisArenaMode::GetRoarShake() const
{
	return Roar ? Roar->Shake() : 0.f;
}

void AMantisArenaMode::BeginPlay()
{
	Super::BeginPlay();
	Wake = MakeShared<FMireWake>();
	Wake->Initialize(GetWorld(), MantisArena::WaterRadius);
	Seal = MakeShared<FArenaSeal>();
	Seal->Initialize(GetWorld(), FArenaSeal::EStyle::Rockfall);
	Roar = MakeShared<FArenaRoar>();
	Roar->Initialize(GetWorld(),false);
	Bounty = GetWorld()->SpawnActor<ABossBounty>();
	ArenaCamera = GetWorld()->SpawnActor<ACameraActor>();
	ArenaCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	ArenaCamera->GetCameraComponent()->SetFieldOfView(74.f);
	Boss = GetWorld()->SpawnActor<AMantisBoss>();
}

void AMantisArenaMode::ReturnToHub()
{
	WeakPointView = {};
	if (Seal) Seal->Reset();
	if (Roar) Roar->Reset();
	if (Bounty) Bounty->ResetDrop();
	BattleView = CameraDistance = 0.f;
	if (Wake) Wake->Reset();
	if (IsValid(Boss)) Boss->Destroy();
	Super::ReturnToHub();
	Boss = GetWorld()->SpawnActor<AMantisBoss>();
}

void AMantisArenaMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->GetPawn() || !IsValid(ArenaCamera) || !IsValid(Boss)) return;
	FVector Player = PC->GetPawn()->GetActorLocation();
	Wake->Tick(DeltaSeconds, Player);
	Roar->Tick(DeltaSeconds);
	const float Approach = Boss->IsAwake() ? 0.f :
		Seal->FrameEntrance(Player, MantisArena::WakeRadius, 1860.f);
	// Open the view down the dry passage before the mantis steps out of the arch.
	// Framing the far bank does not wake the encounter or start its attack clock.
	const bool bInBattle = Boss->IsAwake() && !Boss->IsHidden();
	BattleView = Seal->Started() && !Boss->IsAwake() ? Approach :
		FMath::FInterpConstantTo(BattleView, bInBattle ? 1.f : Approach, DeltaSeconds, .97f);
	const float Blend = FMath::SmoothStep(0.f, 1.f, BattleView);
	const FVector Center = Boss->IsAwake() ? Boss->GetActorLocation() : MantisArena::Arch;
	const float Range = FVector::Dist2D(Center, Player);
	// Leave space below the gauge for the raised fan tail when looking up the cove.
	const float Lead = FMath::SmoothStep(500.f, 1200.f, float(Center.X - Player.X));
	const FVector Focus = FMath::Lerp(Player + FVector(65,0,-32),
		FMath::Lerp(Player, Center + FVector(0,0,216), .47) + FVector(88*Lead,0,0), Blend);
	// Leave the player above the quick slots while the two subjects are far apart.
	const float Distance = FMath::Lerp(1260.f, 1720.f + .63f*Range + .88f*FMath::Max(Range-1320.f, 0.f), Blend);
	const bool bSnap = CameraDistance == 0.f;
	CameraFocus = bSnap ? Focus : FMath::VInterpTo(CameraFocus, Focus, DeltaSeconds, 7.f);
	CameraDistance = bSnap ? Distance : FMath::FInterpTo(CameraDistance, Distance, DeltaSeconds, 6.f);
	const float Shake = Boss->GetImpact()*FMath::Sin(GetWorld()->GetTimeSeconds()*61.f);
	FRotator View(FMath::Lerp(-53.f,-58.f,Blend) + .52f*Shake, 0, .41f*Shake);
	TOptional<FVector> Pearl;
	if (Boss->IsOpeningPearl() || Boss->IsExposed()) Pearl = Boss->GetPearlLocation();
	float RangeToCamera = CameraDistance;
	Roar->Kick(View,RangeToCamera);
	FVector Framed = CameraFocus;
	Bounty->Frame(Player,Framed,RangeToCamera,View);
	WeakPointView.Apply(*ArenaCamera, *PC, Pearl, Player, View, Framed, RangeToCamera, DeltaSeconds);
	if (PC->GetViewTarget() == PC->GetPawn()) PC->SetViewTarget(ArenaCamera);
}

void AMantisArenaHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Mode = GetWorld()->GetAuthGameMode<AMantisArenaMode>();
	if (!Canvas || !Mode || !IsValid(Mode->Boss)) return;
	const auto* Boss = Mode->Boss.Get();
	if (!Boss->IsAwake() || Boss->IsDefeated()) return;
	ArenaGauge::Draw(*this, *Canvas, Boss->GetHealthFraction(), Boss->GetActionFraction(), Boss->IsExposed());
}

AMantisBoss::AMantisBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
	CreateDefaultSubobject<UTunaSweeperFactionComponent>(TEXT("Faction"))->SetFactionId(TunaSweeperFactionIds::Enemy);
	Vitals = CreateDefaultSubobject<UTunaSweeperVitalsComponent>(TEXT("Vitals"));
	Vitals->PrimaryComponentTick.bStartWithTickEnabled = false;

	auto HitZone = [this](FName Name, float Radius)
	{
		auto* Hit = CreateDefaultSubobject<USphereComponent>(Name);
		Hit->SetupAttachment(RootComponent);
		Hit->InitSphereRadius(Radius);
		Hit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
		Hit->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile, ECR_Block);
		Hit->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Hit->SetCanEverAffectNavigation(false);
		return Hit;
	};
	BodyHit = HitZone(TEXT("Carapace"), MantisArena::BodyRadius);
	BodyHit->SetRelativeLocation(FVector(0,0,155));
	ClamHit = HitZone(TEXT("Scallop"), MantisArena::ClamRadius);
	PearlHit = HitZone(TEXT("PearlHit"), 88.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	auto Effect = [this](FName Name, UStaticMesh* Mesh)
	{
		auto* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(RootComponent);
		Component->SetStaticMesh(Mesh);
		Component->SetCastShadow(false);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetVisibility(false);
		return Component;
	};
	Trail = Effect(TEXT("ChargeLane"), Plane.Object);
	Trail->SetAbsolute(true, false, false);
	for (int32 i = 0; i < MantisArena::BeatCount; ++i)
		Rings.Add(Effect(*FString::Printf(TEXT("Ring%d"), i), Plane.Object));
	for (int32 i = 0; i < MantisArena::BeatCount*MantisArena::GlobesPerBeat; ++i)
		Foam.Add(Effect(*FString::Printf(TEXT("Bubble%d"), i), Sphere.Object));
}

void AMantisBoss::BeginPlay()
{
	Super::BeginPlay();
	Rig = MakeShared<FMantisRig>();
	GroundCues = MakeShared<FArenaWindup>(*this);
	Rig->Build(this);
	auto* Shell = LoadObject<UPhysicalMaterial>(nullptr,TEXT("/Game/Physics/PhysicalMaterials/PM_Stone.PM_Stone"));
	BodyHit->SetPhysMaterialOverride(Shell);
	ClamHit->SetPhysMaterialOverride(Shell);
	PearlHit->SetPhysMaterialOverride(LoadObject<UPhysicalMaterial>(nullptr,TEXT("/Game/Physics/PhysicalMaterials/PM_Flesh.PM_Flesh")));
	TArray<AActor*> Cover;
	UGameplayStatics::GetAllActorsWithTag(this, TEXT("MirePillar"), Cover);
	for (const auto* Pillar : Cover)
		Pillars.Add(MantisArena::Surface(Pillar->GetActorLocation()));
	RockDust = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Effects/SmallBursts/NS_SB_Dust.NS_SB_Dust"));
	GravelSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_Footstep_Gravel.SW_Footstep_Gravel"));
	SplashSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Environment/ShallowPuddle/Audio/SW_ShallowPuddle_Footstep.SW_ShallowPuddle_Footstep"));
	RockStrike = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_Stone_A_Hit.SW_Stone_A_Hit"));
	ImpactRumble = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_barrel_explosion_b.SW_barrel_explosion_b"));
	PearlChime = LoadObject<USoundBase>(nullptr, TEXT("/Game/MainRaid/WaveDefense/SW_WaveDefenseWarning.SW_WaveDefenseWarning"));
	auto* RingMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Tentacle/M_Breach.M_Breach"));
	auto* Film = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Mantis/M_MantisFoam.M_MantisFoam"));
	auto* Lane = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Mantis/M_MantisTrail.M_MantisTrail"));
	Trail->CreateDynamicMaterialInstance(0, Lane);
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		Rings[i]->CreateDynamicMaterialInstance(0, RingMaterial);
		// The smaller satellite bubbles share their main bubble's colour ramp.
		const int32 First = i*MantisArena::GlobesPerBeat;
		auto* Dynamic = Foam[First]->CreateDynamicMaterialInstance(0, Film);
		for (int32 j = 1; j < MantisArena::GlobesPerBeat; ++j)
			Foam[First+j]->SetMaterial(0, Dynamic);
	}
	Enter(EPhase::Dormant, 1.f);
}

float AMantisBoss::GetHealthFraction() const
{
	const auto& State = Vitals->GetVitalsState();
	return State.Health / State.MaxHealth;
}

float AMantisBoss::GetActionFraction() const
{
	if (Phase == EPhase::Windup) return PhaseTime / Duration;
	if (Phase == EPhase::Dash || Phase == EPhase::Clash) return 1.f;
	return IsExposed() ? 1.f - PhaseTime / Duration : 0.f;
}

FVector AMantisBoss::GetPearlLocation() const
{
	return PearlHit->GetComponentLocation();
}

float AMantisBoss::TakeDamage(float Damage, const FDamageEvent& Event, AController* Controller, AActor* Causer)
{
	if (!IsExposed() || !FMath::IsFinite(Damage) || Damage <= 0.f || !Event.IsOfType(FPointDamageEvent::ClassID) ||
		static_cast<const FPointDamageEvent&>(Event).HitInfo.GetComponent() != PearlHit) return 0.f;
	const float Applied = FMath::Min(Vitals->GetVitalsState().Health, TunaSweeperCombatValue::Round(Damage));
	if (Applied <= 0.f) return 0.f;
	FTunaSweeperVitalsDelta Delta;
	Delta.Health = -Applied;
	Vitals->ApplyVitalsDelta(Delta);
	if (Vitals->GetVitalsState().Health <= 0.f)
	{
		Impact = .94f;
		SurfaceImpact(GetPearlLocation(), 265.f);
		Enter(EPhase::Defeated, 1.45f);
		if (auto* Mode = GetWorld()->GetAuthGameMode<AMantisArenaMode>(); Mode && Mode->Bounty)
			Mode->Bounty->Drop(GetActorLocation(),false);
	}
	return Applied;
}

void AMantisBoss::Enter(EPhase Next, float Seconds)
{
	Phase = Next;
	PhaseTime = 0.f;
	Duration = Seconds;
	if (Phase == EPhase::Dormant)
	{
		Age = Impact = 0.f;
		ChargeNumber = 0;
		bHitPillar = false;
		SetActorLocationAndRotation(MantisArena::Home, FRotator(0,180,0));
		FTunaSweeperVitalsState State = Vitals->GetVitalsState();
		State.Health = State.MaxHealth = 540.f;
		Vitals->SetVitalsState(State);
	}
	SetActorHiddenInGame(!IsAwake());
	const bool bSolid = IsAwake() && !IsDefeated() && Phase != EPhase::Rise && !IsRoaring();
	BodyHit->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	ClamHit->SetCollisionEnabled(bSolid && !IsExposed() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	PearlHit->SetCollisionEnabled(IsExposed() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	GroundCues->Clear();
	Trail->SetVisibility(GroundCues->Guided() && (Next == EPhase::Windup || Next == EPhase::Dash));
	for (auto& Ring : Rings) Ring->SetVisibility(false);
	for (auto& Bubble : Foam) Bubble->SetVisibility(false);
}

void AMantisBoss::AdvancePhase(const FVector& Player)
{
	using namespace MantisArena;
	const bool bFast = GetHealthFraction() <= .5f;
	switch (Phase)
	{
	case EPhase::Rise:
		Enter(EPhase::Roar, FArenaRoar::RoarSeconds);
		break;
	case EPhase::Roar:
		Enter(EPhase::Track, 1.35f);
		break;
	case EPhase::Track:
		LockCharge();
		Enter(EPhase::Windup, bFast ? .85f : 1.14f);
		break;
	case EPhase::Windup:
		++AttackSerial;
		bPunchResolved = false;
		PreviousFist = LaneOrigin + GetActorForwardVector()*SwingStart;
		PreviousPlayer = Player;
		SurfaceImpact(Launch, 150.f);
		Enter(EPhase::Dash, .19f + (Reach-ExtendedX)/(bFast ? 3250.f : 2750.f));
		break;
	case EPhase::Dash:
		Impact = bHitPillar ? 1.f : .54f;
		if (bHitPillar) SurfaceImpact(PillarContact, 252.f, true);
		else SurfaceImpact(PreviousFist, 179.f);
		Enter(EPhase::Clash, bHitPillar ? .43f : .24f);
		break;
	case EPhase::Clash:
		if (bHitPillar)
		{
			// Use only the bell's second note (784 Hz, at 73 ms). An ascending
			// fifth cues the first moment the exposed pearl accepts a shot.
			UGameplayStatics::PlaySoundAtLocation(this, PearlChime, PreviousFist, .64f, 1.f, .073f);
			Enter(EPhase::Exposed, 4.8f);
		}
		else Enter(EPhase::Recoil, .87f);
		break;
	case EPhase::Exposed:
		Enter(EPhase::Recoil, 1.09f);
		break;
	case EPhase::Recoil:
		BeatInterval = bFast ? .47f : .57f;
		Fuse = bFast ? .76f : .9f;
		BubbleCenters.Reset(BeatCount);
		Enter(EPhase::Drum, FirstBeat + (BeatCount-1)*BeatInterval + Fuse + RippleTime);
		break;
	case EPhase::Drum:
		Enter(EPhase::Track, bFast ? .91f : 1.13f);
		break;
	default:
		break;
	}
}

bool AMantisBoss::FacePlayer(const FVector& Player, float DeltaSeconds)
{
	const FVector ToPlayer = Player - GetActorLocation();
	// Aim the line passing through the offset left fist, not the body axis.
	const float Offset = FMath::RadiansToDegrees(FMath::Asin(-MantisArena::ExtendedY /
		FMath::Max(260.f, float(ToPlayer.Size2D()))));
	const float Desired = float(ToPlayer.Rotation().Yaw) + Offset;
	const float Yaw = FMath::FixedTurn(float(GetActorRotation().Yaw), Desired, 165.f*DeltaSeconds);
	SetActorRotation(FRotator(0, Yaw, 0));
	return FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Desired)) <= 3.f;
}

void AMantisBoss::LockCharge()
{
	using namespace MantisArena;
	++ChargeNumber;
	Launch = GetActorLocation();
	const FVector Axis = GetActorForwardVector();
	const FVector Side = GetActorRightVector();
	LaneOrigin = Launch + Side*ExtendedY;

	// Clip a straight swept disc to the pool and both solid sea stacks. Use the
	// first point of tangency, including glancing blows at either shoulder.
	const double Along = LaneOrigin | Axis;
	const double Limit = PoolRadius - ClamRadius;
	double End = FMath::Sqrt(Along*Along + Limit*Limit - LaneOrigin.SizeSquared2D()) - Along;
	bHitPillar = false;
	for (const FVector& Pillar : Pillars)
	{
		const FVector Offset = Pillar - LaneOrigin;
		const double Forward = Offset | Axis;
		const double Lateral = Offset | Side;
		const double ChordSq = FMath::Square(ClamRadius + PillarRadius) - Lateral*Lateral;
		if (Forward <= 0. || ChordSq < 0.) continue;
		const double Contact = Forward - FMath::Sqrt(ChordSq);
		if (Contact < End)
		{
			End = Contact;
			bHitPillar = true;
			const FVector Fist = LaneOrigin + Axis*Contact;
			PillarContact = Pillar + (Fist-Pillar).GetSafeNormal2D()*PillarRadius;
		}
	}
	Reach = FMath::Max(ExtendedX, float(End));
	const FVector Start = LaneOrigin + Axis*SwingStart;
	const float Run = Reach - SwingStart;
	Trail->SetWorldLocation(Start + Axis*(Run*.5f) + FVector(0,0,6));
	Trail->SetWorldScale3D(FVector((Run+2*ClamRadius)/100.f, ClamRadius/50.f, 1));
	if (auto* Material = Cast<UMaterialInstanceDynamic>(Trail->GetMaterial(0)))
	{
		Material->SetVectorParameterValue(TEXT("PathStart"), FLinearColor(Start.X,Start.Y,0,1));
		Material->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Axis.X,Axis.Y,0,1));
		Material->SetScalarParameterValue(TEXT("Run"), Run);
		Material->SetScalarParameterValue(TEXT("Radius"), ClamRadius);
	}
}

void AMantisBoss::Strike(APawn* Player, float Clearance, float Damage, const FVector& Travel)
{
	if (auto* Scratch = Player->FindComponentByClass<UTunaSweeperScratchComponent>())
	{
		if (Clearance <= Scratch->GetProjectileNearMissMarginCm())
			Scratch->TryRegisterNearMiss(this, AttackSerial, ETunaSweeperNearMissAttackType::Melee, Clearance, Clearance <= 0.f);
	}
	if (Clearance <= 0.f)
		UGameplayStatics::ApplyPointDamage(Player,Damage,Travel.GetSafeNormal2D(),FHitResult(),nullptr,this,nullptr);
}

void AMantisBoss::SweepPunch(APawn* Player, float Progress)
{
	using namespace MantisArena;
	const FVector Axis = GetActorForwardVector();
	const float Active = (Progress - LineEntry) / (1.f - LineEntry);
	const float Travel = (Reach - ExtendedX) * Active * Active;
	SetActorLocation(Launch + Axis*Travel);
	const FVector Fist = LaneOrigin + Axis*(Travel + CenterX(Extend(Progress)));
	const FVector Feet = Surface(Player->GetActorLocation());
	if (!bPunchResolved)
	{
		// Sweep relative motion once, even if a long frame spans the whole dash.
		const float Clearance = FMath::PointDistToSegment(FVector::ZeroVector,
			PreviousFist - PreviousPlayer, Fist - Feet) - ClamRadius;
		Strike(Player, Clearance, 28.f, Axis);
		bPunchResolved = Clearance <= 0.f;
	}
	PreviousPlayer = Feet;
	PreviousFist = Fist;
}

void AMantisBoss::SurfaceImpact(const FVector& Point, float Radius, bool bPillarStrike) const
{
	const FVector Ground = MantisArena::Surface(Point);
	const float Pitch = FMath::Clamp(1.55f - Radius / 300.f, .57f, 1.27f);
	if (!bPillarStrike && MantisArena::WaterRadius(Ground) > 0.f)
	{
		if (auto* Mode = GetWorld()->GetAuthGameMode<AMantisArenaMode>(); Mode && Mode->Wake)
			Mode->Wake->Splash(Ground, Radius);
		UGameplayStatics::PlaySoundAtLocation(this, SplashSound, Ground, FMath::Min(.86f, Radius*.004f), Pitch);
		return;
	}

	// The pillar burst belongs at the contact point, clear of the shell and
	// its pearl. Smaller beats kick up gravel directly under the pincer.
	const FVector Origin = Ground + FVector(0,0,bPillarStrike ? 103 : 3);
	if (RockDust && FApp::CanEverRender())
	{
		const float Scale = FMath::Clamp(Radius/228.f, .32f, 1.22f);
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, RockDust, Origin, FRotator::ZeroRotator, FVector(Scale));
	}
	if (bPillarStrike)
	{
		UGameplayStatics::PlaySoundAtLocation(this, RockStrike, Origin, .95f, .74f);
		UGameplayStatics::PlaySoundAtLocation(this, ImpactRumble, Origin, .32f, .86f);
	}
	else UGameplayStatics::PlaySoundAtLocation(this, GravelSound, Ground, FMath::Min(.74f, Radius*.003f), Pitch);
}

void AMantisBoss::ShowRing(int32 Index, const FVector& Center, float Radius, float Charge, float Shock, bool bReveal)
{
	auto* Ring = Rings[Index].Get();
	Ring->SetWorldLocation(FVector(Center.X, Center.Y, 6+Index));
	Ring->SetWorldScale3D(FVector(Radius/50.f));
	Ring->SetVisibility(true);
	if (auto* Material = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0)))
	{
		Material->SetScalarParameterValue(TEXT("Charge"), Charge);
		Material->SetScalarParameterValue(TEXT("Shock"), Shock);
		Material->SetScalarParameterValue(TEXT("Reveal"), bReveal ? 1.f : 0.f);
	}
}

void AMantisBoss::UpdateBubbles(APawn* Player, float PreviousTime)
{
	using namespace MantisArena;
	// Each contact fixes a new target. Later beats leave the previous bubbles
	// in place, so moving out of a cluster avoids that particular explosion.
	for (int32 i = 0; i < BeatCount; ++i)
	{
		const float Beat = FirstBeat + i*BeatInterval;
		if (PhaseTime < Beat) break;
		if (BubbleCenters.Num() <= i)
		{
			BubbleCenters.Add(Surface(Player->GetActorLocation()));
			SurfaceImpact(GetActorTransform().TransformPosition(FVector(329,285,0)), 84.f);
		}
		const FVector Center = BubbleCenters[i];
		const float Burst = Beat + Fuse;
		const float Charge = FMath::Clamp((PhaseTime-Beat)/Fuse, 0.f, 1.f);
		const float After = PhaseTime - Burst;
		if (PreviousTime < Burst && PhaseTime >= Burst)
		{
			++AttackSerial;
			const FVector FromBubble = Player->GetActorLocation()-Center;
			Strike(Player, FromBubble.Size2D()-PopRadius, 13.f, FromBubble);
			SurfaceImpact(Center, PopRadius);
			Impact = FMath::Max(Impact, .36f);
		}
		const float Shock = After >= 0.f ? FMath::Max(0.f, 1.f-After/RippleTime) : 0.f;
		if (GroundCues->Guided() && After < RippleTime) ShowRing(i, Center, PopRadius, Charge, Shock, false);
		else Rings[i]->SetVisibility(false);
		if (!GroundCues->Guided() && After < 0.f) GroundCues->Bubble(Center,PopRadius,Charge);

		const int32 Base = i*GlobesPerBeat;
		if (auto* Film = Cast<UMaterialInstanceDynamic>(Foam[Base]->GetMaterial(0)))
			Film->SetScalarParameterValue(TEXT("Charge"), GroundCues->Guided() ? Charge : 0.f);
		for (int32 j = 0; j < GlobesPerBeat; ++j)
		{
			auto* Bubble = Foam[Base+j].Get();
			Bubble->SetVisibility(After < 0.f);
			if (After >= 0.f) continue;
			const float Angle = j*2.0944f + i*1.34f + Charge*1.5f;
			const float Offset = j == 0 ? 0.f : 48.f + Charge*56.f;
			const float Radius = (j == 0 ? 70.f : 18.f + 5.f*j) *
				(GroundCues->Guided() ? .15f+.85f*Charge : .38f+.73f*Charge);
			const float Pulse = FMath::Sin(Charge*15.f + i+j);
			Bubble->SetWorldLocation(Center + FVector(Offset*FMath::Cos(Angle), Offset*FMath::Sin(Angle),
				Radius*(.53f + .35f*Charge + .09f*Pulse)));
			Bubble->SetWorldScale3D(FVector(1,1,1+.12f*Pulse)*(Radius/50.f));
		}
	}
}

void AMantisBoss::Animate()
{
	using namespace MantisArena;
	const float T = PhaseTime / Duration;
	FMantisPose Pose;
	Pose.Age = Age;
	Pose.Impact = Impact;
	if (IsRoaring()) Pose.Roar = T;
	if (Phase == EPhase::Rise) Pose.Dash = .84f*FMath::Sin(UE_PI*T);
	if (Phase == EPhase::Windup)
		Pose.Windup = FMath::SmoothStep(0.f,.76f,T);
	if (Phase == EPhase::Dash)
	{
		Pose.Windup = 1.f;
		Pose.Punch = Extend(T);
		Pose.Dash = T;
	}
	if (Phase == EPhase::Clash || IsExposed() || IsDefeated())
	{
		Pose.Windup = Pose.Punch = 1.f;
		// Plant the fist immediately but let the legs and feelers settle after impact.
		if (Phase == EPhase::Clash) Pose.Dash = 1.f - FMath::SmoothStep(0.f, .15f, PhaseTime);
		if (bHitPillar) Pose.Open = Phase == EPhase::Clash ? FMath::SmoothStep(.09f, 1.f,T) : 1.f;
		if (IsDefeated()) Pose.Defeat = FMath::SmoothStep(.04f,.83f,T);
	}
	if (Phase == EPhase::Recoil)
	{
		Pose.Open = bHitPillar ? 1.f-FMath::SmoothStep(0.f,.49f,T) : 0.f;
		Pose.Punch = 1.f-FMath::SmoothStep(.15f,.95f,T);
		Pose.Windup = 1.f-FMath::SmoothStep(.33f,1.f,T);
		Pose.Dash = .67f*FMath::Sin(UE_PI*T);
	}
	if (Phase == EPhase::Drum)
	{
		for (int32 i = 0; i < BeatCount; ++i)
		{
			const float Offset = PhaseTime - (FirstBeat + BeatInterval*i);
			const float Tap = 1.f-FMath::SmoothStep(.012f, Offset < 0 ? .19f : .24f, FMath::Abs(Offset));
			Pose.Drum = FMath::Max(Pose.Drum, Tap);
		}
		Pose.Dash = .34f*FMath::Sin(UE_PI*T);
	}
	Rig->Pose(Pose);
	ClamHit->SetRelativeLocation(Rig->ClamLocation());
	PearlHit->SetRelativeLocation(Rig->PearlLocation());
	if (Phase == EPhase::Windup && !GroundCues->Guided())
		GroundCues->Dash(LaneOrigin+GetActorForwardVector()*SwingStart,GetActorForwardVector(),Reach-SwingStart,ClamRadius,T);
	GroundCues->Flush();
	if (Trail->IsVisible())
	{
		if (auto* Material = Cast<UMaterialInstanceDynamic>(Trail->GetMaterial(0)))
			Material->SetScalarParameterValue(TEXT("Charge"), GetActionFraction());
	}
	if (IsExposed())
		ShowRing(0, GetPearlLocation(), 108.f+5.f*FMath::Sin(7.f*Age), 0.f, 0.f, true);
}

void AMantisBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace MantisArena;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return;
	const FVector Feet = Surface(Player->GetActorLocation());
	// The arena boundary stays at the mouth of the cave throughout a lunge.
	auto* Arena = GetWorld()->GetAuthGameMode<AMantisArenaMode>();
	if (!IsAwake() && Feet.Size2D() > WakeRadius && !(Arena && Arena->Seal && Arena->Seal->Started())) return;
	if (Arena && Arena->Seal)
	{
		DeltaSeconds = Arena->Seal->Advance(DeltaSeconds, IsDefeated(), [this](FVector Ground, float Size)
		{
			SurfaceImpact(Ground + FVector(FMath::Min(81.f, Size*.45f),0,0), Size, Size > 125);
		});
	}
	if (!IsAwake() && DeltaSeconds <= 0.f) return;
	if (!IsAwake())
	{
		SetActorLocation(Arch);
		Enter(EPhase::Rise, 1.34f);
		// Rear feet enter on alternating beats, clear of the body silhouette.
		SurfaceImpact(GetActorTransform().TransformPosition(FVector(-120,314,0)), 218.f);
	}
	if (IsDefeated() && PhaseTime >= Duration) return;

	// Carry leftover frame time across attack boundaries, particularly the
	// short dash and the delayed detonation of the last bubble.
	float Remaining = DeltaSeconds;
	while (Remaining > UE_SMALL_NUMBER)
	{
		const float Before = PhaseTime;
		const float Step = FMath::Min(Remaining, Duration - PhaseTime);
		Remaining -= Step;
		Age += Step;
		PhaseTime = FMath::Min(Duration, PhaseTime + Step);
		Impact = FMath::Max(0.f, Impact-Step*3.6f);
		const float T = PhaseTime / Duration;
		if (Phase == EPhase::Rise)
		{
			// Walk out of the north arch at ground level, with attacks disabled.
			SetActorLocation(FMath::Lerp(Arch, Home, FMath::SmoothStep(0.f,1.f,T)));
			constexpr float Footfall = UE_PI/9.3f;
			if (Before < Footfall && PhaseTime >= Footfall)
			{
				const FVector StepCenter = FMath::Lerp(Arch, Home, FMath::SmoothStep(0.f,1.f,Footfall/Duration));
				SurfaceImpact(StepCenter + GetActorRotation().RotateVector(FVector(-151,-314,0)), 148.f);
			}
		}
		if (IsDefeated() && Before < .97f && PhaseTime >= .97f)
			SurfaceImpact(GetActorLocation(), 268.f);
		if (Phase == EPhase::Dash)
		{
			// Ignore both damage and near misses until the glove reaches the
			// marked line. Clip player motion too if this frame spans entry.
			const float Start = Duration * LineEntry;
			if (Before < Start)
				PreviousPlayer = FMath::Lerp(PreviousPlayer, Feet, FMath::Min(1.f, (Start - Before) / Step));
			if (PhaseTime >= Start) SweepPunch(Player, T);
		}
		if (Phase == EPhase::Recoil)
		{
			const float Pull = 1.f - FMath::SmoothStep(.09f, 1.f, T);
			SetActorLocation(Launch + GetActorForwardVector()*((Reach-ExtendedX)*Pull));
		}
		if (Phase == EPhase::Drum)
		{
			const FVector Next(470, ChargeNumber % 2 == 1 ? 175 : -175, 0);
			SetActorLocation(FMath::Lerp(Launch, Next, FMath::SmoothStep(0.f,1.f,T)));
		}
		if (Phase == EPhase::Track || Phase == EPhase::Rise || Phase == EPhase::Drum)
		{
			const bool bFacing = FacePlayer(Feet, Step);
			if (Phase == EPhase::Track && !bFacing && PhaseTime >= Duration)
				PhaseTime = Duration - .05f;
		}
		if (Phase == EPhase::Drum) UpdateBubbles(Player, Before);
		if (IsExposed() && Before < .092f && PhaseTime >= .092f)
			UGameplayStatics::PlaySoundAtLocation(this, PearlChime, PreviousFist, .53f, 1.5f, .073f);
		if (IsRoaring() && Arena)
		{
			// The effect is detached after launch, so use the crest of the
			// jaw lift even if the step just skipped across that pose.
			Arena->Roar->Cue(Before,PhaseTime,GetActorTransform().TransformPosition(FVector(340,0,403)));
		}
		if (PhaseTime < Duration || IsDefeated()) break;
		AdvancePhase(Feet);
	}
	// Never pin the player between moving geometry and the sea stacks.
	const bool bCanBlock = Phase != EPhase::Dash && Phase != EPhase::Recoil && Phase != EPhase::Drum &&
		(BodyHit->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block ||
			FVector::Dist2D(Feet, GetActorLocation()) > BodyRadius + 48.f);
	BodyHit->SetCollisionResponseToChannel(ECC_Pawn, bCanBlock ? ECR_Block : ECR_Ignore);
	Animate();
	// Keep the final pose on the shelf, including the slack claws and shut eyes.
	if (IsDefeated() && PhaseTime >= Duration) SetActorTickEnabled(false);
}
