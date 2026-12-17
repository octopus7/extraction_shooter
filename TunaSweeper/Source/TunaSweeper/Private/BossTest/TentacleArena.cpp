#include "BossTest/TentacleArena.h"
#include "ArenaGauge.h"
#include "ArenaSeal.h"
#include "ArenaRoar.h"
#include "BossTest/BossBounty.h"
#include "MireSurge.h"
#include "MireJet.h"
#include "MireNectar.h"
#include "MireVolley.h"
#include "MireWake.h"
#include "TentacleModel.h"
#include "TentacleMovement.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Combat/TunaSweeperCombatValue.h"
#include "Component/TunaSweeperFactionComponent.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "TunaSweeperCollisionChannels.h"
#include "UObject/ConstructorHelpers.h"

namespace TentacleArena
{
	constexpr float Radius = 185.f;
	constexpr float BreakDamage = 180.f;
	constexpr float EvertSeconds = 1.05f;
	constexpr float ExposureSeconds = 5.f;
	constexpr float RetractSeconds = .88f;
	constexpr float NestRadius = 1200.f;
	constexpr float RetreatRadius = 1540.f;
	constexpr float SlamDuration = .78f;
}

ATentacleArenaMode::ATentacleArenaMode()
{
	bTentacleTest = true;
	HUDClass = ATentacleArenaHUD::StaticClass();
}

float ATentacleArenaMode::GetRoarShake() const
{
	return Roar ? Roar->Shake() : 0.f;
}

void ATentacleArenaMode::BeginPlay()
{
	Super::BeginPlay();
	Wake = MakeShared<FMireWake>();
	Wake->Initialize(GetWorld());
	Seal = MakeShared<FArenaSeal>();
	Seal->Initialize(GetWorld(), FArenaSeal::EStyle::Briars);
	Roar = MakeShared<FArenaRoar>();
	Roar->Initialize(GetWorld(),true);
	Bounty = GetWorld()->SpawnActor<ABossBounty>();
	ArenaCamera = GetWorld()->SpawnActor<ACameraActor>();
	ArenaCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	ArenaCamera->GetCameraComponent()->SetFieldOfView(74.f);
	Boss = GetWorld()->SpawnActor<ATentacleBoss>();
}

void ATentacleArenaMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->GetPawn() || !ArenaCamera || !Boss) return;

	// Widen the shot at the mouth of the passage so the rising head clears the health bar.
	FVector Player = PC->GetPawn()->GetActorLocation();
	Wake->Tick(DeltaSeconds, Player);
	Roar->Tick(DeltaSeconds);
	const float Approach = Boss->IsAwake() ? 0.f :
		Seal->FrameEntrance(Player, TentacleArena::NestRadius, TentacleArena::RetreatRadius);
	const FVector Center = Boss->GetActorLocation();
	const float Range = FVector::Dist2D(Player, Center);
	const bool bShowFight = Boss->IsAwake() && (!Boss->IsDefeated() || Range < TentacleArena::RetreatRadius);
	BattleView = Seal->Started() && !Boss->IsAwake() ? Approach :
		FMath::FInterpConstantTo(BattleView, bShowFight ? 1.f : Approach, DeltaSeconds, .88f);
	const float Blend = FMath::SmoothStep(0.f, 1.f, BattleView);
	// Include the crest of the head when the boss rears up before a strike.
	const float Entry = Boss->GetEntranceTime();
	// Tilt down to a lower viewpoint as the arms plant. Leave headroom
	// above the spray, then follow the weight back into the combat view.
	const float Lift = FMath::SmoothStep(.05f,1.24f,Entry) *
		(1-FMath::SmoothStep(1.62f,FTentacleBreach::Duration,Entry));
	FVector Focus = FMath::Lerp(Player + FVector(98,0,-32),
		FMath::Lerp(Center + FVector(0,0,372), Player, .5), Blend) + FVector(102,0,99)*Lift;
	const float Shake = Boss->GetImpact()*FMath::Sin(GetWorld()->GetTimeSeconds()*56);
	FRotator View(FMath::Lerp(-55.f,-60.f,Blend) + 10.5f*Lift + .38f*Shake, 0, .34f*Shake);
	const float Burst = FMath::SmoothStep(.84f,1.37f,Entry)*(1-FMath::SmoothStep(1.45f,1.94f,Entry));
	float Distance = FMath::Lerp(1240.f, 1680.f + .58f*Range, Blend) + 59*Lift - 168*Burst;
	Roar->Kick(View,Distance);
	Bounty->Frame(Player,Focus,Distance,View);
	WeakPointView.Apply(*ArenaCamera, *PC, Boss->GetTongueFocus(), Player, View, Focus, Distance, DeltaSeconds);
	if (PC->GetViewTarget() == PC->GetPawn()) PC->SetViewTarget(ArenaCamera);
}

void ATentacleArenaMode::ReturnToHub()
{
	WeakPointView = {};
	if (Seal) Seal->Reset();
	if (Roar) Roar->Reset();
	if (Bounty) Bounty->ResetDrop();
	BattleView = 0;
	Wake->Reset();
	if (IsValid(Boss)) Boss->Destroy();
	Super::ReturnToHub();
	Boss = GetWorld()->SpawnActor<ATentacleBoss>();
}

ATentacleBoss::ATentacleBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
	CreateDefaultSubobject<UTunaSweeperFactionComponent>(TEXT("Faction"))->SetFactionId(TunaSweeperFactionIds::Enemy);
	Vitals = CreateDefaultSubobject<UTunaSweeperVitalsComponent>(TEXT("Vitals"));
	Vitals->PrimaryComponentTick.bStartWithTickEnabled = false;
	auto MakeMesh = [this](FName Name)
	{
		auto* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};
	Body = MakeMesh(TEXT("Mantle"));
	BreachAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BreachAudio"));
	BreachAudio->SetupAttachment(RootComponent);
	BreachAudio->SetAutoActivate(false);
	BreachAudio->SetVolumeMultiplier(.78f);
	JetAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("JetAudio"));
	JetAudio->SetupAttachment(RootComponent);
	JetAudio->SetAutoActivate(false);
	JetAudio->SetVolumeMultiplier(.38f);
	JetAudio->SetPitchMultiplier(.65f);
	SurgeAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SurgeAudio"));
	SurgeAudio->SetupAttachment(RootComponent);
	SurgeAudio->SetAutoActivate(false);
	SurgeAudio->SetVolumeMultiplier(.55f);
	MintJet = MakeMesh(TEXT("MintJet"));
	MintWarning = MakeMesh(TEXT("MintWarning"));
	TongueNectar = MakeMesh(TEXT("TongueNectar"));
	Seeds = MakeMesh(TEXT("Seeds"));
	for (auto* Part : {MintJet.Get(), MintWarning.Get(), TongueNectar.Get(), Seeds.Get()})
	{
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
		Part->SetHiddenInSceneCapture(true);
	}
	Spray = MakeMesh(TEXT("BreachSpray"));
	Spray->SetCastShadow(false);
	Spray->SetVisibility(false);
	Spray->SetHiddenInSceneCapture(true);
	Wave = MakeMesh(TEXT("Crest"));
	Wave->SetCastShadow(false);
	Wave->SetVisibility(false);
	Tongue = MakeMesh(TEXT("Proboscis"));
	for (int32 i = 0; i < 6; ++i)
		Arms.Add(MakeMesh(*FString::Printf(TEXT("Arm%d"), i)));

	// Reflect the animated flesh, leaving the projected attack cues and foam in the main view.
	const FName ReflectionTag(TEXT("MireReflection"));
	Body->ComponentTags.Add(ReflectionTag);
	Tongue->ComponentTags.Add(ReflectionTag);
	for (auto& Arm : Arms) Arm->ComponentTags.Add(ReflectionTag);

	auto ConfigureHit = [this](UShapeComponent* Hit)
	{
		Hit->SetupAttachment(RootComponent);
		Hit->SetCanEverAffectNavigation(false);
		Hit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
		Hit->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile, ECR_Block);
		Hit->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	};
	ShellHit = CreateDefaultSubobject<USphereComponent>(TEXT("ShellHit"));
	ConfigureHit(ShellHit);
	ShellHit->InitSphereRadius(231.f);
	ShellHit->SetRelativeLocation(FVector(0, 0, 150));
	ShellHit->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	// This query shape follows the unfolded muscle. Only the tongue renders.
	TongueHit = CreateDefaultSubobject<UCapsuleComponent>(TEXT("TongueHit"));
	ConfigureHit(TongueHit);
	TongueHit->InitCapsuleSize(90.f, 163.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	for (int32 i = 0; i < 3; ++i)
	{
		auto* Ring = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Warning%d"), i));
		Ring->SetupAttachment(RootComponent);
		Ring->SetStaticMesh(Plane.Object);
		Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ring->SetCastShadow(false);
		Ring->SetHiddenInSceneCapture(true);
		Ring->SetVisibility(false);
		Markers.Add(Ring);
	}
}

void ATentacleBoss::BeginPlay()
{
	Super::BeginPlay();
	Rig = MakeShared<FTentacleRig>();
	Surge = MakeShared<FMireSurge>();
	Jet = MakeShared<FMireJet>();
	Jet->Initialize(this);
	Nectar = MakeShared<FMireNectar>();
	Volley = MakeShared<FMireVolley>();
	MintJet->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_MintJet.M_MintJet")));
	MintWarning->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_MintWindup.M_MintWindup")));
	TongueNectar->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_MireNectar.M_MireNectar")));
	PodSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Audio/Imported/SW_Footstep_Water.SW_Footstep_Water"));
	NectarSound = LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/ShallowPuddle/Audio/SW_ShallowPuddle_Footstep.SW_ShallowPuddle_Footstep"));
	auto* Tissue = LoadObject<UPhysicalMaterial>(nullptr,TEXT("/Game/Physics/PhysicalMaterials/PM_Flesh.PM_Flesh"));
	ShellHit->SetPhysMaterialOverride(Tissue);
	TongueHit->SetPhysMaterialOverride(Tissue);
	BreachAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/SW_MireBreach.SW_MireBreach")));
	JetAudio->SetSound(BreachAudio->GetSound());
	SurgeAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/SW_MireSurge.SW_MireSurge")));
	SlapSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Environment/Tentacle/SW_MireSlap.SW_MireSlap"));
	Spray->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_BreachSpray.M_BreachSpray")));
	Spray->SetMaterial(1, LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_BreachCurtain.M_BreachCurtain")));
	TentacleModel::BuildBody(Body);
	Rig->Tongue.Build(Tongue);
	for (int32 i=0; i<Arms.Num(); ++i) Rig->Arms[i].Build(Arms[i],i);
	auto* Breach = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Tentacle/M_Breach.M_Breach"));
	for (auto& Marker : Markers) Marker->CreateDynamicMaterialInstance(0, Breach);
	Enter(EPhase::Dormant,1);
}

float ATentacleBoss::GetHealthFraction() const
{
	return Vitals->GetVitalsState().Health / MaxHP;
}

float ATentacleBoss::GetStaggerFraction() const
{
	return IsExposed() ? TimeLeft / PhaseLength : Stagger / TentacleArena::BreakDamage;
}

FVector ATentacleBoss::GetWeakPointLocation() const
{
	return Rig ? GetActorTransform().TransformPosition(Rig->Tongue.WeakPoint()) : GetActorLocation();
}

TOptional<FVector> ATentacleBoss::GetTongueFocus() const
{
	// Frame the resting spot as the tongue spills, not its moving tip.
	if (Phase == EPhase::Falling && PhaseLength-TimeLeft > .21f)
		return GetActorTransform().TransformPosition(Landing);
	if (IsExposed()) return GetWeakPointLocation();
	return {};
}

float ATentacleBoss::GetImpact() const
{
	if (Phase == EPhase::Emerging) return FTentacleBreach::Recoil(GetEntranceTime());
	if (Phase == EPhase::Warning) return FMath::SmoothStep(0.f,1.f,1.f-TimeLeft/.13f);
	if (Phase == EPhase::Slam) return FMath::Square(FMath::Max(0.f,1.f-(PhaseLength-TimeLeft)/.37f));
	return 0;
}

void ATentacleBoss::Splash(const FVector& LocalHit, float Radius)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
		Mode->Wake->Splash(GetActorLocation() + LocalHit, Radius);
}

void ATentacleBoss::Enter(EPhase Next, float Duration)
{
	bDefeatedWhileExposed = Next == EPhase::Dead && IsExposed();
	if (Phase == EPhase::Undertow)
	{
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
			Mode->Wake->Boil(FVector::ZeroVector,0.f);
		if (Next == EPhase::Idle) Rig->Dive = {};
	}
	if (Next == EPhase::Falling || Next == EPhase::Dead || Next == EPhase::Dormant)
	{
		Shelter.Reset();
		ShelteredMoves = 0;
	}
	if (Phase == EPhase::Jet)
	{
		if (Next != EPhase::Idle) MintJet->SetVisibility(false);
		MintWarning->SetVisibility(false);
		JetAudio->Stop();
	}
	if (Phase == EPhase::Surge) SurgeAudio->Stop();
	if (Phase == EPhase::Volley)
	{
		Volley->Reset(Seeds);
		TentacleModel::UpdatePods(Body,-1.f);
	}
	Phase = Next;
	Wave->SetVisibility(Next == EPhase::Surge);
	// The intake and the breaking crest share the wave's 1.48 s windup.
	if (Next == EPhase::Surge) SurgeAudio->Play();
	if (Next != EPhase::Emerging) Spray->SetVisibility(false);
	if (Next == EPhase::Dead)
	{
		Splash(FVector::ZeroVector,440);
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Bounty)
			Mode->Bounty->Drop(GetActorLocation(),true);
	}
	if (IsExposed())
	{
		const FVector Target = Rig->Tongue.WeakPoint();
		TongueHit->SetRelativeLocationAndRotation(Target,
			FQuat::FindBetweenNormals(FVector::UpVector, Landing.GetSafeNormal2D()));
		Splash(Target, 138);
	}
	else if (Next == EPhase::Recovery)
	{
		// The trailing tip lifts off after the thick folds. Leave a small wake
		// on the surface when the tongue slides back between the teeth.
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
			Mode->Wake->Ripple(GetWeakPointLocation() + Facing * 214, 76.f);
	}
	if (Next == EPhase::Slam && !Strikes.IsEmpty())
	{
		for (const FStrike& Strike : Strikes) Splash(Strike.Target, TentacleArena::Radius);
		// The fan lands on one beat. Centre a single heavier hit on its middle arm.
		const bool bFan = Strikes.Num() > 1;
		const FVector Center = GetActorLocation() + Strikes[Strikes.Num()/2].Target;
		UGameplayStatics::PlaySoundAtLocation(this, SlapSound, Center, bFan ? .76f : .63f, bFan ? .86f : 1.f);
	}
	TimeLeft = PhaseLength = Duration;
	if (!IsAwake())
	{
		BreachAudio->Stop();
		Nectar->Reset(TongueNectar);
		Tuck = JetLean = 0;
		LastSplat = -1;
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
			Mode->Wake->Reset();
		FTunaSweeperVitalsState State = Vitals->GetVitalsState();
		State.Health = State.MaxHealth = MaxHP;
		Vitals->SetVitalsState(State);
		Stagger = Age = AttackIndex = 0;
		Yaw = 180;
		Rig->Stance.Reset(Yaw);
		Facing = -FVector::ForwardVector;
		Landing = FVector::ZeroVector;
	}
	SetActorHiddenInGame(!IsAwake());
	if (Phase != EPhase::Warning && Phase != EPhase::Slam)
	{
		// Keep the last reach and lift for an interrupted windup. The arms
		// settle with the falling body while its damage indicators disappear.
		if (Phase != EPhase::Falling && Phase != EPhase::Dead) Strikes.Reset();
		for (auto& Marker : Markers) Marker->SetVisibility(false);
	}
	TongueHit->SetCollisionEnabled(IsExposed() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	ShellHit->SetCollisionEnabled(IsAwake() && !IsDefeated() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

AActor* ATentacleBoss::CoveringPillar(const APawn* Player) const
{
	const FVector Start = GetActorLocation()+FVector(0,0,112);
	const FVector End(Player->GetActorLocation().X,Player->GetActorLocation().Y,Start.Z);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MireShelter),false,this);
	Query.AddIgnoredActor(Player);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Query)) return nullptr;
	return Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MirePillar")) ? Hit.GetActor() : nullptr;
}

void ATentacleBoss::Aim(APawn* TargetPawn)
{
	const FVector Player = TargetPawn->GetActorLocation();
	// One safe use of cover never triggers retaliation. Leave the shadow of
	// this specific pillar, change cover or stagger the boss to break the chain.
	if (ShelteredMoves >= 2 && Shelter.IsValid())
	{
		Shelter.Reset();
		ShelteredMoves = 0;
		auto& Dive = Rig->Dive;
		Dive = {};
		Dive.Target = Player-GetActorLocation();
		Dive.Target.Z = 0;
		Dive.Arm = Dive.Target.Y >= 0 ? 0 : 1;
		Enter(EPhase::Undertow, FTentacleDive::Duration);
		SetRing(0,Dive.Target,FTentacleDive::Radius,0.f,0.f);
		return;
	}
	// Lock the targets once. The same coordinates drive the discs, arm tips and damage.
	const FVector Direction = (Player - GetActorLocation()).GetSafeNormal2D();
	const double Distance = FVector::Dist2D(Player, GetActorLocation());
	// Give each large area attack a distinct lead-in. The pattern advances on
	// commitment, so an interrupted attack is never repeated on recovery.
	const int32 Move = AttackIndex++ % 6;
	if (Move == 0 || Move == 3)
	{
		Shelter.Reset();
		ShelteredMoves = 0;
	}
	else if (AActor* Pillar = CoveringPillar(TargetPawn))
	{
		Shelter = Pillar;
		++ShelteredMoves;
	}
	if (Move == 1 || Move == 4)
	{
		Enter(EPhase::Volley, FMireVolley::Duration);
		Volley->Begin();
		Volley->Advance(Seeds,this,TargetPawn,Body->GetRelativeTransform(),0);
		return;
	}
	if (Move == 2)
	{
		Enter(EPhase::Jet, FMireJet::Duration);
		Jet->Begin(this,TargetPawn,MintWarning,(AttackIndex/6)%2 != 0);
		return;
	}
	if (Move == 5)
	{
		Enter(EPhase::Surge, FMireSurge::Duration);
		Surge->Begin(Wave,this,TargetPawn);
		return;
	}
	const int32 Spread = (Move == 3 || GetHealthFraction() < .5f) ? 1 : 0;
	const int32 Lead = Move == 3 ? 1 : 0;
	for (int32 i = -Spread; i <= Spread; ++i)
	{
		const FVector Target = Direction.RotateAngleAxis(i * 32.f, FVector::UpVector) * Distance;
		const int32 Arm = i == 0 ? Lead : 2 + (i > 0 ? 1 : 0);
		Strikes.Add({Arm, Target});
	}
	Enter(EPhase::Warning, GetHealthFraction() < .5f ? 1.12f : 1.45f);
}

void ATentacleBoss::Impact(APawn* Player)
{
	for (const FStrike& Strike : Strikes)
	{
		if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation() + Strike.Target) <= TentacleArena::Radius)
		{
			UGameplayStatics::ApplyDamage(Player, 20.f, nullptr, this, nullptr);
			break;
		}
	}
}

FTunaSweeperImpactTargetResponse ATentacleBoss::GetImpactResponse_Implementation(const FHitResult& Hit) const
{
	FTunaSweeperImpactTargetResponse Response;
	if (Hit.GetComponent() == TongueHit)
	{
		// The tongue supplies the liquid burst. Retain the flesh impact audio.
		Response.EffectScaleMultiplier = 0;
		Response.bSuppressDecal = true;
	}
	return Response;
}

float ATentacleBoss::TakeDamage(float Damage, const FDamageEvent& Event, AController* Controller, AActor* Causer)
{
	const float HP = Vitals->GetVitalsState().Health;
	if (HP <= 0 || !FMath::IsFinite(Damage) || Damage <= 0 || !Event.IsOfType(FPointDamageEvent::ClassID)) return 0;
	const auto* Hit = static_cast<const FPointDamageEvent&>(Event).HitInfo.GetComponent();
	const bool bTongue = Hit == TongueHit && IsExposed();
	const bool bShell = Hit == ShellHit && (Phase == EPhase::Idle || Phase == EPhase::Warning || Phase == EPhase::Slam ||
		Phase == EPhase::Surge || Phase == EPhase::Jet || Phase == EPhase::Volley || Phase == EPhase::Undertow);
	if (!bTongue && !bShell) return 0;
	const float Applied = FMath::Min(HP, TunaSweeperCombatValue::Round(Damage * (bTongue ? 3.f : 1.f)));
	if (Applied <= 0) return 0;
	if (bTongue)
	{
		const auto& Shot = static_cast<const FPointDamageEvent&>(Event);
		const auto& Root = GetActorTransform();
		const FVector Wound = Rig->Tongue.NearestWound(Root.InverseTransformPosition(Shot.HitInfo.ImpactPoint));
		Nectar->Hit(Wound,Root.InverseTransformVectorNoScale(Shot.ShotDirection));
		if (Age-LastSplat > .15f)
		{
			LastSplat = Age;
			UGameplayStatics::PlaySoundAtLocation(this,NectarSound,Root.TransformPosition(Wound),.32f,.72f);
		}
	}
	FTunaSweeperVitalsDelta Delta;
	Delta.Health = -Applied;
	Vitals->ApplyVitalsDelta(Delta);
	if (Vitals->GetVitalsState().Health <= 0) Enter(EPhase::Dead, 1.6f);
	else if (bShell)
	{
		Stagger = FMath::Min(Stagger+Applied, TentacleArena::BreakDamage);
		if (Stagger >= TentacleArena::BreakDamage)
		{
			const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
			const FVector Toward = Player ? (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, Facing) : Facing;
			Landing = Toward * 520 + FVector(0, 0, 85);
			Enter(EPhase::Falling, TentacleArena::EvertSeconds);
		}
	}
	return Applied;
}

void ATentacleBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return;
	if (IsDefeated() && TimeLeft <= 0.f) return;
	const FVector Offset = Player->GetActorLocation() - GetActorLocation();
	auto* Arena = GetWorld()->GetAuthGameMode<ATentacleArenaMode>();
	if (!IsAwake() && Offset.Size2D() > TentacleArena::NestRadius && !(Arena && Arena->Seal && Arena->Seal->Started())) return;
	if (Arena && Arena->Seal)
	{
		DeltaSeconds = Arena->Seal->Advance(DeltaSeconds, IsDefeated(), [this,Arena](FVector Point, float Size)
		{
			if (FMath::Abs(Point.Y)>100.) Arena->Wake->Ripple(Point,Size*1.28f);
			else Arena->Wake->Splash(Point,Size*1.29f);
			UGameplayStatics::PlaySoundAtLocation(this, PodSound, Point, .49f, .89f - Size*.0016f);
		});
	}
	if (!IsAwake() && DeltaSeconds <= 0.f) return;
	if (!IsAwake())
	{
		Facing = Offset.GetSafeNormal2D(UE_SMALL_NUMBER,Facing);
		Yaw = Facing.Rotation().Yaw;
		Rig->Stance.Reset(Yaw);
		Rig->Breach.Begin(Yaw);
		Enter(EPhase::Emerging,FTentacleBreach::Duration);
	}
	// Keep the jaw aligned with the resting tongue until it has cleared the ground.
	if (Phase == EPhase::Idle || Phase == EPhase::Volley || (Phase == EPhase::Emerging && GetEntranceTime() > FTentacleBreach::Crest) ||
		(Phase == EPhase::Recovery && TimeLeft < PhaseLength * .4f))
		Facing = Offset.GetSafeNormal2D();
	else if (Phase == EPhase::Falling) Facing = Landing.GetSafeNormal2D();

	Age += DeltaSeconds;
	const float PreviousEntry = GetEntranceTime();
	TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
	if (Phase == EPhase::Emerging)
	{
		auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>();
		// The clip has 180 ms of pressure build-up before the sheet tears.
		constexpr float Cue = FTentacleBreach::BreakSurface - .18f;
		const float Entry = GetEntranceTime();
		if (PreviousEntry < Cue && Entry >= Cue)
			BreachAudio->Play(Entry-Cue);
		Rig->Breach.Advance(Entry,Spray,Mode ? Mode->Wake.Get() : nullptr);
	}
	if (Phase == EPhase::Surge)
	{
		const float Elapsed = PhaseLength - TimeLeft;
		if (Elapsed >= FMireSurge::ChargeSeconds && Elapsed-DeltaSeconds < FMireSurge::ChargeSeconds)
			Splash(FVector::ZeroVector, 490);
		Surge->Advance(Wave,this,Player,Elapsed);
	}
	if (Phase == EPhase::Jet)
	{
		const float Seconds = PhaseLength-TimeLeft;
		Facing = Jet->Direction(Seconds);
		if (Seconds >= FMireJet::Charge && Seconds-DeltaSeconds < FMireJet::Charge && Seconds < FMireJet::Stop)
			JetAudio->Play(.48f + (Seconds-FMireJet::Charge)*.65f);
	}
	if (ShelteredMoves && (!Shelter.IsValid() || Shelter.Get() != CoveringPillar(Player)))
	{
		ShelteredMoves = 0;
		Shelter.Reset();
	}
	auto& Dive = Rig->Dive;
	if (Phase == EPhase::Undertow)
	{
		const float Before = Dive.Time;
		Dive.Time = PhaseLength-TimeLeft;
		const float Lead = FTentacleDive::Warning;
		const FVector Point = GetActorLocation()+Dive.Target;
		if (Dive.Time < Lead)
		{
			const float Charge = Dive.Time/Lead;
			SetRing(0,Dive.Target,FTentacleDive::Radius,Charge,0.f);
			if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
				Mode->Wake->Boil(Point,Charge);
			for (const float Cue : {.06f,.59f,.98f,1.24f})
				if (Before < Cue && Dive.Time >= Cue && Dive.Time-Cue < .15f)
					UGameplayStatics::PlaySoundAtLocation(this,PodSound,Point,.46f,1.f+Cue*.43f,.21f);
		}
		else if (Before < Lead)
		{
			Markers[0]->SetVisibility(false);
			if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
			{
				Mode->Wake->Boil(Point,0.f);
				Mode->Wake->Splash(Point,FTentacleDive::Radius);
			}
			UGameplayStatics::PlaySoundAtLocation(this,BreachAudio->GetSound(),Point,.39f,1.38f,.49f);
			const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Player);
			if ((!Character || !Character->IsDamageInvulnerable()) &&
				FVector::DistSquared2D(Player->GetActorLocation(),Point) <= FMath::Square(FTentacleDive::Radius))
				UGameplayStatics::ApplyDamage(Player,20.f,nullptr,this,nullptr);
		}
		if (Before < Lead+.83f && Dive.Time >= Lead+.83f) Splash(Dive.Target,104.f);
	}
	else if (Dive.Arm != INDEX_NONE)
	{
		Dive.Interrupted += DeltaSeconds;
		if (Dive.Interrupted >= .75f) Dive = {};
	}
	Animate(1.f - TimeLeft / PhaseLength, DeltaSeconds, Player);
	if (IsRoaring() && Arena)
	{
		const float Now = PhaseLength-TimeLeft;
		Arena->Roar->Cue(Now-DeltaSeconds,Now,Body->GetComponentTransform().TransformPosition(FVector(201,0,108)));
	}
	if (TimeLeft > 0) return;
	switch (Phase)
	{
	case EPhase::Emerging: Enter(EPhase::Roar, FArenaRoar::RoarSeconds); break;
	case EPhase::Roar: Enter(EPhase::Idle, 1.1f); break;
	case EPhase::Idle: Aim(Player); break;
	case EPhase::Undertow: Enter(EPhase::Idle, .94f); break;
	case EPhase::Warning:
		Enter(EPhase::Slam, TentacleArena::SlamDuration);
		Impact(Player);
		break;
	case EPhase::Jet:
	case EPhase::Volley:
	case EPhase::Surge:
	case EPhase::Slam: Enter(EPhase::Idle, 1.25f); break;
	case EPhase::Falling: Enter(EPhase::Exposed, TentacleArena::ExposureSeconds); break;
	case EPhase::Exposed:
		Stagger = 0;
		Enter(EPhase::Recovery, TentacleArena::RetractSeconds);
		break;
	case EPhase::Recovery: Enter(EPhase::Idle, .8f); break;
	case EPhase::Dead:
		// Finish transient spray before freezing the body on the shallows.
		Nectar->Reset(TongueNectar);
		MintJet->SetVisibility(false);
		SetActorTickEnabled(false);
		break;
	default: break;
	}
}

void ATentacleBoss::SetRing(int32 Index, const FVector& Target, float Radius, float Charge, float Shock)
{
	auto* Ring = Markers[Index].Get();
	Ring->SetRelativeLocation(FVector(Target.X,Target.Y,6));
	Ring->SetRelativeScale3D(FVector(Radius / 50.f));
	Ring->SetVisibility(true);
	if (auto* Material = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0)))
	{
		Material->SetScalarParameterValue(TEXT("Charge"),Charge);
		Material->SetScalarParameterValue(TEXT("Shock"),Shock);
	}
}

void ATentacleBoss::Animate(float T, float DeltaSeconds, APawn* Player)
{
	const float Ease = FMath::SmoothStep(0.f,1.f,T);
	const bool bEvert = Phase == EPhase::Falling;
	const float Droop = bEvert ? Ease : Phase == EPhase::Recovery ? 1-Ease :
		(IsExposed() || bDefeatedWhileExposed) ? 1.f : 0.f;
	// The jaw draws back first, then throws its weight forward as the folds unroll.
	const float Heave = bEvert ? FMath::SmoothStep(0.f,.20f,T)*(1-FMath::SmoothStep(.20f,.51f,T)) : 0.f;
	const float Throw = bEvert ? FMath::SmoothStep(.28f,.56f,T)*(1-FMath::SmoothStep(.56f,.93f,T)) : 0.f;
	const bool bEntering = Phase == EPhase::Emerging;
	const float Entry = GetEntranceTime();
	const auto Breach = bEntering ? FTentacleBreach::HeadAt(Entry) : FTentacleBreach::FHead{};
	const float Life = IsDefeated() ? 1-Ease : 1.f;
	const bool bWarning = Phase == EPhase::Warning;
	const float Elapsed = PhaseLength-TimeLeft;
	const bool bJet = Phase == EPhase::Jet;
	// Keep a partial curl through an interrupted cast, easing the tongue out
	// of the cheek before the heavier folds are everted.
	if (bJet)
	{
		Tuck = FMath::SmoothStep(.04f,.82f,Elapsed)*(1-FMath::SmoothStep(FMireJet::Stop,FMireJet::Duration,Elapsed));
		JetLean = FMath::SmoothStep(.91f,1.37f,Elapsed)*(1-FMath::SmoothStep(FMireJet::Stop,3.94f,Elapsed));
	}
	else
	{
		Tuck = FMath::Max(0.f,Tuck-DeltaSeconds*3.7f);
		JetLean = FMath::Max(0.f,JetLean-DeltaSeconds*4.1f);
	}
	const float Pressure = Phase == EPhase::Surge ? Elapsed / FMireSurge::ChargeSeconds :
		bJet ? Elapsed / 1.13f : 0.f;
	const float Windup = bWarning ? FMath::SmoothStep(0.f,.68f,T)*(1-FMath::SmoothStep(.76f,1.f,T)) :
		FMath::SmoothStep(0.f,.91f,Pressure)*(1-FMath::SmoothStep(.92f,1.14f,Pressure));
	const float Shock = bEntering ? 0.f : GetImpact();
	// Draw in, then project the open maw above the shoulder line. The
	// pressure wave starts a beat after the lift begins, on the vocal peak.
	const float Draw = IsRoaring() ? FMath::SmoothStep(0.f,.19f,Elapsed)*(1-FMath::SmoothStep(.20f,.38f,Elapsed)) : 0.f;
	const float Cry = IsRoaring() ? FMath::SmoothStep(.18f,.40f,Elapsed)*(1-FMath::SmoothStep(.94f,1.46f,Elapsed)) : 0.f;
	const float Tremor = Cry*FMath::Sin(Elapsed*32.f);
	const float Collapse = 1.f-Life;
	const float Breath = Life*FMath::Sin(Age*2.08f);
	Yaw = FMath::FixedTurn(Yaw,float(Facing.Rotation().Yaw), DeltaSeconds*(Phase == EPhase::Falling ? 266.f : 112.f));
	uint8 Occupied = Rig->Dive.Arm != INDEX_NONE ? 1 << Rig->Dive.Arm : 0;
	for (const auto& Strike : Strikes) Occupied |= 1 << Strike.Arm;
	const bool bCanStep = !bEntering && !bEvert && !IsExposed() && !IsDefeated() && Droop < .5f;
	const uint8 Landed = Rig->Stance.Advance(DeltaSeconds,Yaw,bCanStep,Occupied);
	const float Weight = (1-Droop)*Life;
	const float Roll = Rig->Stance.Shift * Weight;
	const float Height = 217 + Breath*10 - Droop*91 + Windup*41 - Shock*37 + Breach.Lift + Heave*32 - Throw*10 - Collapse*(bDefeatedWhileExposed ? 58 : 149)
		- 44*Draw + 98*Cry + 5*Tremor
		+ Rig->Stance.Heave*Weight*14;
	const FRotator FacingRotation(2*Breath - 18*Droop + 9*Windup - 6*Shock + 10*Heave - 4*Throw + Breach.Pitch - 17*JetLean - 11*Draw + 18*Cry + 1.8f*Tremor - Collapse*7,
		Yaw,3*FMath::Sin(Age*1.35f) + Breach.Roll + 2.8f*Roll - 34*Collapse);
	const FVector Position = FVector(0,0,Height) + Facing*(Shock*44-Windup*26+Droop*28-Heave*29+Throw*22+Breach.Reach+JetLean*36+Cry*38-Draw*25)
		+ (FVector::UpVector ^ Facing)*(14*Roll);
	const FTransform Head(FacingRotation, Position, FVector(1+.014*Breath-.48*Breach.Stretch,
		1+.022*Breath-.48*Breach.Stretch+.08*Cry,1-.012*Breath+Breach.Stretch+.081*Cry-.05*Draw));
	Body->SetRelativeTransform(Head);
	const float LidTime = FMath::Fmod(Age+1.45f,4.14f);
	const float Blink = FMath::Max(1-(bEntering ? Breach.Open : Life),FMath::Max(.82f*Droop,1-FMath::SmoothStep(0.f,.135f,FMath::Abs(LidTime-.135f))));
	const float Look = FMath::Clamp(float(FMath::FindDeltaAngleDegrees(double(Yaw),Facing.Rotation().Yaw)) / 42.f,-1.f,1.f);
	if (Rig->LastBlink != Blink || Age-Rig->EyeTime > .064f || Age < Rig->EyeTime)
	{
		const float Gaze = .73f*Look + .2f*FMath::Sin(Age*2);
		const float Elevation = -.34f + .26f*Windup + .1f*Breath;
		TentacleModel::UpdateEyes(Body,Blink,Gaze,Elevation);
		Rig->LastBlink = Blink;
		Rig->EyeTime = Age;
	}
	Rig->Tongue.Pose(Tongue, Head, Landing, Age, Droop, Windup, Shock, bEntering ? Breach.Open : 1.f,Tuck);
	Nectar->Advance(TongueNectar,Head,Rig->Tongue,Droop*Life,DeltaSeconds);
	if (bJet) Jet->Advance(this,Player,MintJet,MintWarning,Head,Elapsed);
	else if (MintJet->IsVisible()) Jet->Drain(MintJet,DeltaSeconds);
	if (Phase == EPhase::Volley)
	{
		if (Elapsed-DeltaSeconds < 1.3f) TentacleModel::UpdatePods(Body,Elapsed);
		Volley->Advance(Seeds,this,Player,Head,Elapsed);
		for (int32 I=0; I<3; ++I)
		{
			const float Cue = TentacleModel::SeedLaunchTime(I);
			if (Elapsed >= Cue && Elapsed-DeltaSeconds < Cue && Elapsed-Cue < .2f)
			{
				const FVector Socket = Body->GetComponentTransform().TransformPosition(TentacleModel::SeedSocket(I));
				UGameplayStatics::PlaySoundAtLocation(this,PodSound,Socket,.76f,1.18f+.115f*I,.2f);
			}
		}
	}
	if (IsExposed()) TongueHit->SetRelativeLocation(Rig->Tongue.WeakPoint());

	for (int32 i=0; i<Arms.Num(); ++i)
	{
		float Attack = 0;
		float Lift = 0;
		FVector Target = FVector::ZeroVector;
		for (int32 j = 0; j < Strikes.Num(); ++j)
		{
			if (Strikes[j].Arm != i) continue;
			Target = Strikes[j].Target;
			if (Phase == EPhase::Falling || Phase == EPhase::Dead)
			{
				Attack = Strikes[j].Reach * (1-Ease);
				Lift = Strikes[j].Lift * (1-Ease);
				continue;
			}
			Attack = bWarning ? FMath::SmoothStep(0.f,.7f,T) : 1-FMath::SmoothStep(.14f,1.f,T);
			Lift = bWarning ? 1-FMath::SmoothStep(.74f,1.f,T) : .21f*FMath::Sin(T*UE_PI);
			Strikes[j].Reach = Attack;
			Strikes[j].Lift = Lift;
			if (bWarning || T < .33f)
				SetRing(j, Target, TentacleArena::Radius, bWarning ? T : 1.f, Shock);
			else Markers[j]->SetVisibility(false);
		}
		const FVector Tip = Rig->PoseArm(Arms[i],i,Head,Age,bEntering,FMath::Max(Droop,Collapse),1.f-.083f*Collapse,Attack,Lift,Target);
		if ((Landed & (1<<i)) && bCanStep)
		{
			if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
				Mode->Wake->Ripple(GetActorTransform().TransformPosition(Tip), 82.f);
		}
	}
}

void ATentacleArenaHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>();
	if (!Canvas || !Mode || !IsValid(Mode->Boss)) return;
	const auto* Boss = Mode->Boss.Get();
	if (!Boss->IsAwake() || Boss->IsDefeated()) return;
	ArenaGauge::Draw(*this, *Canvas, Boss->GetHealthFraction(), Boss->GetStaggerFraction(), Boss->IsExposed());
}
