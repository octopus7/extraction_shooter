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
#include "MireSpill.h"
#include "ArenaWindup.h"
#include "MireCover.h"
#include "MireFragments.h"
#include "TentacleModel.h"
#include "TentacleMovement.h"
#include "TideCaveOpening.h"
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
#include "Subsystem/TunaSweeperBgmSubsystem.h"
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
	constexpr float SlamShake = .48f;
}

ATentacleArenaMode::ATentacleArenaMode()
{
	bTentacleTest = true;
	HUDClass = ATentacleArenaHUD::StaticClass();
}

ATideCaveGameMode::ATideCaveGameMode()
{
	bUseCombatTestSession = false;
	PlayerControllerClass = ATunaSweeperPlayerController::StaticClass();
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
	// The corpse stops ticking after it settles. Keep the fluid in world
	// space and let the arena carry its surface motion through the reward.
	auto* Pool = GetWorld()->SpawnActor<AActor>();
	DeathSpill = NewObject<UProceduralMeshComponent>(Pool,TEXT("DeathSpill"),RF_Transient);
	Pool->SetRootComponent(DeathSpill);
	Spill = MakeShared<FMireSpill>();
	Spill->Initialize(DeathSpill);
	DeathSpill->RegisterComponent();
	Cover = MakeShared<FMireCover>();
	Cover->Initialize(GetWorld());
	for (const auto& Rock : Cover->Rocks)
		if (auto* Blocker = Rock.Blocker.Get())
			Blocker->OnTakeAnyDamage.AddDynamic(this,&ATentacleArenaMode::OnCoverDamage);

	// Keep these on the arena. They must stop on retry and must not travel
	// with the game's persistent title / hub music component.
	auto Music = [this](FName Name, const TCHAR* Asset)
	{
		auto* Audio = NewObject<UAudioComponent>(this,Name,RF_Transient);
		Audio->SetAutoActivate(false);
		Audio->bAllowSpatialization = false;
		Audio->bStopWhenOwnerDestroyed = true;
		Audio->SetSound(LoadObject<USoundBase>(nullptr,Asset));
		Audio->RegisterComponent();
		return Audio;
	};
	EntryMusic = Music(TEXT("EntryMusic"),TEXT("/Game/Environment/Tentacle/Audio/SW_MireEntry.SW_MireEntry"));
	BattleMusic = Music(TEXT("BattleMusic"),TEXT("/Game/Environment/Tentacle/Audio/SW_MireBattle.SW_MireBattle"));
	VictoryMusic = Music(TEXT("VictoryMusic"),TEXT("/Game/Environment/Tentacle/Audio/SW_MireVictory.SW_MireVictory"));
	RewardMusic = Music(TEXT("RewardMusic"),TEXT("/Game/Environment/Tentacle/Audio/SW_MireReward.SW_MireReward"));
	Seal = MakeShared<FArenaSeal>();
	Seal->Initialize(GetWorld(), FArenaSeal::EStyle::Briars);
	Roar = MakeShared<FArenaRoar>();
	Roar->Initialize(GetWorld(),true);
	Bounty = GetWorld()->SpawnActor<ABossBounty>();
	ArenaCamera = GetWorld()->SpawnActor<ACameraActor>();
	ArenaCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	ArenaCamera->GetCameraComponent()->SetFieldOfView(74.f);
	Boss = GetWorld()->SpawnActor<ATentacleBoss>();
	if (IsA<ATideCaveGameMode>())
	{
		Opening = MakeShared<FTideCaveOpening>();
		Opening->Initialize(GetWorld());
	}
}

void ATentacleArenaMode::StartEntrance()
{
	if (auto* Bgm = GetGameInstance()->GetSubsystem<UTunaSweeperBgmSubsystem>())
		Bgm->FadeOutAndStop(.25f);
	EntryMusic->FadeIn(.10f,.51f);
}

void ATentacleArenaMode::StartBattle()
{
	// The wave loops in the audio mixer. A game-thread restart would leave
	// a frame-sized hole every time the last phrase wraps into the pickup.
	EntryMusic->FadeOut(.19f,0.f);
	BattleMusic->FadeIn(.15f,.53f);
}

void ATentacleArenaMode::PlayVictory(FVector DrainDirection)
{
	BattleMusic->FadeOut(.21f,0.f);
	VictoryMusic->FadeIn(.05f,.55f);
	Spill->Start(Boss->GetActorLocation(),DrainDirection);
	if (Bounty) Bounty->Drop(Boss->GetActorLocation(),true);
}

void ATentacleArenaMode::PlayReward()
{
	VictoryMusic->FadeOut(.26f,0.f);
	RewardMusic->FadeIn(.12f,.51f);
}

void ATentacleArenaMode::OnCoverDamage(AActor* Target, float Damage, const UDamageType*, AController* InstigatorController, AActor* Causer)
{
	if (IsValid(Boss) && Boss->IsAwake() && !Boss->IsDefeated())
	{
		const AActor* Source = InstigatorController && InstigatorController->GetPawn() ? InstigatorController->GetPawn() : Causer;
		Cover->Damage(Target,Damage,*Wake,IsValid(Source) ? Source->GetActorLocation() : Boss->GetActorLocation());
	}
}

void ATentacleArenaMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Boss && Boss->IsDefeated()) Spill->Tick(DeltaSeconds);
	auto* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->GetPawn() || !ArenaCamera || !Boss) return;

	// Widen the shot at the mouth of the passage so the rising head clears the health bar.
	FVector Player = PC->GetPawn()->GetActorLocation();
	Cover->Advance(DeltaSeconds,*PC->GetPawn(),*Wake);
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
	FRotator View(FMath::Lerp(-55.f,-60.f,Blend) + 10.5f*Lift, 0, 0);
	const float Burst = FMath::SmoothStep(.84f,1.37f,Entry)*(1-FMath::SmoothStep(1.45f,1.94f,Entry));
	float Distance = FMath::Lerp(1240.f, 1680.f + .58f*Range, Blend) + 59*Lift - 168*Burst;
	Roar->Kick(View,Distance);
	Boss->ApplyCameraImpacts(Focus,View,Distance);
	Bounty->Frame(Player,Focus,Distance,View);
	if (Opening && Boss->IsDefeated())
		Opening->Advance(*this, DeltaSeconds, Player, Focus, Distance, View);
	WeakPointView.Apply(*ArenaCamera, *PC, Boss->GetTongueFocus(), Player, View, Focus, Distance, DeltaSeconds);
	if (PC->GetViewTarget() == PC->GetPawn()) PC->SetViewTarget(ArenaCamera);
}

void ATentacleArenaMode::ReturnToHub()
{
	WeakPointView = {};
	for (auto* Audio : {EntryMusic.Get(), BattleMusic.Get(), VictoryMusic.Get(), RewardMusic.Get()})
		if (Audio) Audio->Stop();
	if (Cover) Cover->Reset();
	if (Spill) Spill->Reset();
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
	FootAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("FootAudio"));
	FootAudio->SetupAttachment(RootComponent);
	FootAudio->SetAutoActivate(false);
	FootAudio->bCanPlayMultipleInstances = true;
	SlamAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SlamAudio"));
	SlamAudio->SetupAttachment(RootComponent);
	SlamAudio->SetAutoActivate(false);
	RetortAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("RetortAudio"));
	RetortAudio->SetupAttachment(Body);
	RetortAudio->SetRelativeLocation(FVector(201,0,108));
	RetortAudio->SetAutoActivate(false);
	RetortAudio->SetVolumeMultiplier(.74f);
	JetAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("JetAudio"));
	JetAudio->SetupAttachment(RootComponent);
	JetAudio->SetAutoActivate(false);
	JetAudio->SetVolumeMultiplier(.62f);
	SurgeAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SurgeAudio"));
	SurgeAudio->SetupAttachment(RootComponent);
	SurgeAudio->SetAutoActivate(false);
	SurgeAudio->SetVolumeMultiplier(.55f);
	MintJet = MakeMesh(TEXT("MintJet"));
	MintWarning = MakeMesh(TEXT("MintWarning"));
	TongueNectar = MakeMesh(TEXT("TongueNectar"));
	Seeds = MakeMesh(TEXT("Seeds"));
	Flesh = MakeMesh(TEXT("Flesh"));
	Flesh->SetCastShadow(false);
	Flesh->SetVisibility(false);
	Flesh->SetHiddenInSceneCapture(true);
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
	GroundCues = MakeShared<FArenaWindup>(*this,true);
	Surge = MakeShared<FMireSurge>();
	Jet = MakeShared<FMireJet>();
	Jet->Initialize(this);
	Nectar = MakeShared<FMireNectar>();
	Volley = MakeShared<FMireVolley>();
	FleshHits = MakeShared<FMireFragments>();
	FleshHits->Initialize(Flesh);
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
	JetAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireJet.SW_MireJet")));
	SeedLaunch = LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireSeedLaunch.SW_MireSeedLaunch"));
	SeedSplash = LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireSeedSplash.SW_MireSeedSplash"));
	SeedBounce = LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireSeedBounce.SW_MireSeedBounce"));
	SurgeAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/SW_MireSurge.SW_MireSurge")));
	SlapSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Environment/Tentacle/SW_MireSlap.SW_MireSlap"));
	FootAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireFootfall.SW_MireFootfall")));
	SlamAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireSlamWeight.SW_MireSlamWeight")));
	RetortAudio->SetSound(LoadObject<USoundBase>(nullptr,
		TEXT("/Game/Environment/Tentacle/Audio/SW_MireRetort.SW_MireRetort")));
	Spray->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_BreachSpray.M_BreachSpray")));
	Spray->SetMaterial(1, LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_BreachCurtain.M_BreachCurtain")));
	TentacleModel::BuildBody(Body,Rig->Eyes,Rig->Jaw);
	Rig->Tongue.Build(Tongue);
	for (int32 i=0; i<Arms.Num(); ++i) Rig->Arms[i].Build(Arms[i],i);
	auto* Breach = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Tentacle/M_Breach.M_Breach"));
	for (auto& Marker : Markers) Marker->CreateDynamicMaterialInstance(0, Breach);
	Enter(EPhase::Dormant,1);
}

void ATentacleBoss::PlayLiquidImpact(const FVector& Point, bool bWater, float Pitch, float Gain) const
{
	UGameplayStatics::PlaySoundAtLocation(this,bWater ? SeedSplash.Get() : SeedBounce.Get(),
		Point,Gain*(bWater ? .5f : .55f),Pitch);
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

void ATentacleBoss::Plant(int32 Arm, const FVector& Tip, const APawn& Player)
{
	// Staggered tips take the load together. Render each wake but articulate
	// only one bass transient for the entire supporting tripod.
	if (Age-LastFoot < .17f || IsRoaring() || (Phase==EPhase::Recovery && Rig->Recoveries==1)) return;
	if ((Phase==EPhase::Warning && TimeLeft<.14f) ||
		(Phase==EPhase::Slam && PhaseLength-TimeLeft<TentacleArena::SlamShake)) return;
	LastFoot = Age;
	const FVector Contact = GetActorTransform().TransformPosition(Tip);
	const float Far = FMath::SmoothStep(360.f,1740.f,float(FVector::Dist2D(Player.GetActorLocation(),Contact)));
	FootWeight = (1.f-.43f*Far)*(Phase == EPhase::Emerging ? 1.15f : 1.f);
	FootSide = FMath::Clamp(float(Tip.Y)/530.f,-1.f,1.f);
	FootAudio->SetRelativeLocation(Tip);
	FootAudio->SetPitchMultiplier(.91f+.035f*(Arm%3)+.032f*FMath::Sin(Age*9.f));
	FootAudio->SetVolumeMultiplier(.65f*FootWeight);
	FootAudio->Play();
}

float ATentacleBoss::GetFootfall() const
{
	if (IsDefeated() || IsExposed() || Phase==EPhase::Falling || IsRoaring()) return 0.f;
	const float T = Age-LastFoot;
	if (T < 0.f || T >= .28f) return 0.f;
	// A fast weight drop, a single softer return, then complete stillness.
	const float Drop = (.51f+.49f*FMath::SmoothStep(0.f,.033f,T))*(1.f-FMath::SmoothStep(.033f,.114f,T));
	const float Settle = FMath::SmoothStep(.074f,.15f,T)*(1.f-FMath::SmoothStep(.15f,.28f,T));
	return FootWeight*(Drop-.28f*Settle);
}

void ATentacleBoss::ApplyCameraImpacts(FVector& Focus, FRotator& View, float& Distance) const
{
	if (Phase == EPhase::Emerging)
	{
		const float Shake = GetImpact()*FMath::Sin(GetWorld()->GetTimeSeconds()*56);
		View.Pitch += .38f*Shake;
		View.Roll += .34f*Shake;
	}
	const float T = PhaseLength-TimeLeft;
	if (Phase==EPhase::Slam && T<TentacleArena::SlamShake && !Strikes.IsEmpty())
	{
		// Anchor the first drop to contact, independent of world time. A fan
		// shares a single centre of pressure instead of stacking three jolts.
		const float Side = FMath::Clamp(float(Strikes[Strikes.Num()/2].Target.Y)/740.f,-1.f,1.f);
		const float Force = Strikes.Num()>1 ? 1.14f : 1.f;
		const float Drop = (.73f+.27f*FMath::SmoothStep(0.f,.042f,T))*(1.f-FMath::SmoothStep(.045f,.129f,T));
		const float Return = FMath::SmoothStep(.083f,.156f,T)*(1.f-FMath::SmoothStep(.156f,.282f,T));
		const float Bed = FMath::Sin(48.f*T)*(1.f-FMath::SmoothStep(.043f,TentacleArena::SlamShake,T));
		const float Push = Force*(Drop-.38f*Return+.106f*Bed);
		Focus += FVector(-52.,Side*16.,-36.)*Push;
		Distance += 92.f*Push;
		View.Pitch -= 1.28f*Push;
		View.Roll += .95f*Side*Push+.47f*Force*Bed;
		return;
	}
	const float Weight = GetFootfall();
	Focus += FVector(-13.,FootSide*4.,-9.)*Weight;
	Distance += 23.f*Weight;
	View.Pitch -= .36f*Weight;
	View.Roll += .42f*FootSide*Weight;
}

void ATentacleBoss::Splash(const FVector& LocalHit, float Radius)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
		Mode->Wake->Splash(GetActorLocation() + LocalHit, Radius);
}

void ATentacleBoss::Enter(EPhase Next, float Duration)
{
	if (!(Volley->IsCoasting() && (Next == EPhase::Idle || Next == EPhase::Jet)))
		GroundCues->Clear();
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
		Rig->Flinch = {};
		RetortAudio->Stop();
	}
	if (IsExposed() || Next == EPhase::Dormant) Rig->Tongue.ClearFlinch();
	if (Phase == EPhase::Jet)
	{
		if (Next != EPhase::Idle) MintJet->SetVisibility(false);
		MintWarning->SetVisibility(false);
		JetAudio->Stop();
	}
	if (Phase == EPhase::Surge) SurgeAudio->Stop();
	if (Phase == EPhase::Volley) TentacleModel::UpdatePods(Body,-1.f,Volley->Num());
	// Rolling seeds can finish during the jet's telegraph. The circular
	// wave, stagger and attacks with their own ground markers stay exclusive.
	if (Next != EPhase::Idle && Next != EPhase::Jet) Volley->Reset(Seeds);
	Phase = Next;
	Wave->SetVisibility(Next == EPhase::Surge);
	// The intake and the breaking crest share the wave's 1.48 s windup.
	if (Next == EPhase::Surge) SurgeAudio->Play();
	// SW_MireJet includes the intake, opening of the throat and spray tail.
	if (Next == EPhase::Jet) JetAudio->Play();
	if (Next != EPhase::Emerging) Spray->SetVisibility(false);
	if (Next == EPhase::Dead)
	{
		Splash(FVector::ZeroVector,440);
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
			Mode->PlayVictory(bDefeatedWhileExposed ? Landing.GetSafeNormal2D(UE_SMALL_NUMBER,Facing) : Facing);
		UGameplayStatics::PlaySoundAtLocation(this,NectarSound,GetActorLocation(),.61f,.59f);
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
		if (++Rig->Recoveries == 1) RetortAudio->Play();
		// The trailing tip lifts off after the thick folds. Leave a small wake
		// on the surface when the tongue slides back between the teeth.
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Wake)
			Mode->Wake->Ripple(GetWeakPointLocation() + Facing * 214, 76.f);
	}
	if (Next == EPhase::Slam && !Strikes.IsEmpty())
	{
		if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
			for (const auto& Strike : Strikes)
				Mode->Cover->StrikeArea(GetActorLocation()+Strike.Target,TentacleArena::Radius,38.f,*Mode->Wake);
		// The fan lands on one beat. Centre a single heavier hit on its middle arm.
		const bool bFan = Strikes.Num() > 1;
		const FVector Center = GetActorTransform().TransformPosition(Strikes[Strikes.Num()/2].Target);
		// Keep the wet slap over a much deeper strike. Clear any footfall
		// still settling so it can't cancel or double the primary impact.
		LastFoot = -1.f;
		SlamAudio->SetWorldLocation(Center);
		SlamAudio->SetPitchMultiplier(bFan ? .91f : 1.f);
		SlamAudio->SetVolumeMultiplier(bFan ? 1.f : .92f);
		SlamAudio->Play();
		UGameplayStatics::PlaySoundAtLocation(this,SlapSound,Center,bFan ? .69f : .58f,bFan ? .86f : 1.f);
	}
	TimeLeft = PhaseLength = Duration;
	if (!IsAwake())
	{
		BreachAudio->Stop();
		FootAudio->Stop();
		SlamAudio->Stop();
		LastFoot = -1.f;
		Rig->Watch = {};
		Rig->Recoveries = 0;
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
		// Keep the last reach and bend for an interrupted windup. The arms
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
		if (GroundCues->Guided()) SetRing(0,Dive.Target,FTentacleDive::Radius,0.f,0.f);
		return;
	}
	// Lock the targets once. The same coordinates drive water, arm tips and damage.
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
		Volley->Begin(GetHealthFraction());
		Volley->Advance(Seeds,this,TargetPawn,Body->GetRelativeTransform(),0,*GroundCues);
		return;
	}
	if (Move == 2)
	{
		Enter(EPhase::Jet, FMireJet::Duration);
		Jet->Begin(this,TargetPawn,MintWarning,(AttackIndex/6)%2 != 0,GroundCues->Guided());
		return;
	}
	if (Move == 5)
	{
		Enter(EPhase::Surge, FMireSurge::Duration);
		Surge->Begin(Wave,this,TargetPawn,GroundCues->Guided());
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
			UGameplayStatics::ApplyPointDamage(Player,20.f,Strike.Target.GetSafeNormal2D(),FHitResult(),nullptr,this,nullptr);
			break;
		}
	}
}

FTunaSweeperImpactTargetResponse ATentacleBoss::GetImpactResponse_Implementation(const FHitResult& Hit) const
{
	FTunaSweeperImpactTargetResponse Response;
	// Each surface supplies its own burst. Retain the flesh impact audio.
	if (Hit.GetComponent() == TongueHit || Hit.GetComponent() == ShellHit)
	{
		Response.EffectScaleMultiplier = 0.f;
		Response.bSuppressDecal = true;
	}
	return Response;
}

float ATentacleBoss::TakeDamage(float Damage, const FDamageEvent& Event, AController* Controller, AActor* Causer)
{
	const float HP = Vitals->GetVitalsState().Health;
	if (HP <= 0 || !FMath::IsFinite(Damage) || Damage <= 0 || !Event.IsOfType(FPointDamageEvent::ClassID)) return 0;
	const auto& Shot = static_cast<const FPointDamageEvent&>(Event);
	const auto* Hit = Shot.HitInfo.GetComponent();
	const bool bTongue = Hit == TongueHit && IsExposed();
	const bool bShell = Hit == ShellHit && (Phase == EPhase::Idle || Phase == EPhase::Warning || Phase == EPhase::Slam ||
		Phase == EPhase::Surge || Phase == EPhase::Jet || Phase == EPhase::Volley || Phase == EPhase::Undertow);
	if (!bTongue && !bShell) return 0;
	const float Applied = FMath::Min(HP, TunaSweeperCombatValue::Round(Damage * (bTongue ? 3.f : 1.f)));
	if (Applied <= 0) return 0;
	const auto& Root = GetActorTransform();
	const FVector Point = Root.InverseTransformPosition(Shot.HitInfo.ImpactPoint);
	const FVector Aim = Root.InverseTransformVectorNoScale(Shot.ShotDirection);
	if (bTongue)
	{
		const FVector Wound = Rig->Tongue.Hit(Point);
		Nectar->Hit(Wound,Aim);
		if (Age-LastSplat > .15f)
		{
			LastSplat = Age;
			UGameplayStatics::PlaySoundAtLocation(this,NectarSound,Root.TransformPosition(Wound),.32f,.72f);
		}
	}
	else
	{
		Rig->Flinch.Hit(Body->GetRelativeTransform(),Point,Aim,Applied);
		FleshHits->Tear(Point,Root.InverseTransformVectorNoScale(Shot.HitInfo.ImpactNormal),Aim);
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
		if (!IsAwake() && !Arena->Seal->Started()) Arena->StartEntrance();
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
		Rig->Eyes.BeginAttempt();
		Enter(EPhase::Emerging,FTentacleBreach::Duration);
	}
	// Keep the jaw aligned with the resting tongue until it has cleared the ground.
	if (Phase == EPhase::Idle || Phase == EPhase::Volley || (Phase == EPhase::Emerging && GetEntranceTime() > FTentacleBreach::Crest) ||
		(Phase == EPhase::Recovery && TimeLeft < PhaseLength * .4f))
		Facing = Offset.GetSafeNormal2D();
	else if (Phase == EPhase::Falling) Facing = Landing.GetSafeNormal2D();

	Age += DeltaSeconds;
	const float PreviousEntry = GetEntranceTime();
	const float PreviousElapsed = PhaseLength-TimeLeft;
	TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
	if (Phase == EPhase::Emerging)
	{
		auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>();
		// The clip has 180 ms of pressure build-up before the sheet tears.
		constexpr float Cue = FTentacleBreach::BreakSurface - .18f;
		const float Entry = GetEntranceTime();
		if (PreviousEntry < Cue && Entry >= Cue)
			BreachAudio->Play(Entry-Cue);
		Rig->EntryContacts = Rig->Breach.Advance(Entry,Spray,Mode ? Mode->Wake.Get() : nullptr);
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
			if (GroundCues->Guided())
			{
				SetRing(0,Dive.Target,FTentacleDive::Radius,Charge,0.f);
				if (Arena) Arena->Wake->Boil(Point,Charge);
			}
			else GroundCues->Boil(Point,FTentacleDive::Radius,Charge,true);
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
				Mode->Cover->StrikeArea(Point,FTentacleDive::Radius,22.f,*Mode->Wake);
			}
			UGameplayStatics::PlaySoundAtLocation(this,BreachAudio->GetSound(),Point,.39f,1.38f,.49f);
			const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Player);
			if ((!Character || !Character->IsDamageInvulnerable()) &&
				FVector::DistSquared2D(Player->GetActorLocation(),Point) <= FMath::Square(FTentacleDive::Radius))
				UGameplayStatics::ApplyPointDamage(Player,20.f,(Player->GetActorLocation()-Point).GetSafeNormal2D(),
					FHitResult(),nullptr,this,nullptr);
		}
		if (Before < Lead+.83f && Dive.Time >= Lead+.83f) Splash(Dive.Target,104.f);
	}
	else if (Dive.Arm != INDEX_NONE)
	{
		Dive.Interrupted += DeltaSeconds;
		if (Dive.Interrupted >= .75f) Dive = {};
	}
	Rig->Flinch.Age += DeltaSeconds;
	Rig->Tongue.AdvanceFlinch(DeltaSeconds);
	Animate(1.f - TimeLeft / PhaseLength, DeltaSeconds, Player);
	GroundCues->Flush();
	if (IsRoaring() && Arena)
	{
		const float Now = PhaseLength-TimeLeft;
		Arena->Roar->Cue(Now-DeltaSeconds,Now,Body->GetComponentTransform().TransformPosition(FVector(201,0,108)));
	}
	else if (Phase == EPhase::Recovery && Rig->Recoveries==1 && Arena && TimeLeft>0)
	{
		const float Now = PhaseLength-TimeLeft;
		if (PreviousElapsed < FTentacleRetort::Peak && Now >= FTentacleRetort::Peak)
			Arena->Roar->Retort(RetortAudio->GetComponentLocation(),Body->GetForwardVector().GetSafeNormal2D());
	}
	if (TimeLeft > 0) return;
	switch (Phase)
	{
	case EPhase::Emerging: Enter(EPhase::Roar, FArenaRoar::RoarSeconds); break;
	case EPhase::Roar:
		if (Arena) Arena->StartBattle();
		Enter(EPhase::Idle, 1.1f);
		break;
	case EPhase::Idle: Aim(Player); break;
	case EPhase::Undertow: Enter(EPhase::Idle, .14f); break;
	case EPhase::Warning:
		Enter(EPhase::Slam, TentacleArena::SlamDuration);
		Impact(Player);
		break;
	case EPhase::Volley:
		// A wave cannot overlap rolling seeds. Keep that tail only while
		// visible projectiles remain.
		Enter(EPhase::Idle, Seeds->IsVisible() && AttackIndex%6 == 5 ? FMireVolley::AfterVolley : .19f);
		break;
	case EPhase::Jet: Enter(EPhase::Idle, .22f); break;
	case EPhase::Surge: Enter(EPhase::Idle, .38f); break;
	case EPhase::Slam: Enter(EPhase::Idle, .18f); break;
	case EPhase::Falling: Enter(EPhase::Exposed, TentacleArena::ExposureSeconds); break;
	case EPhase::Exposed:
		Stagger = 0;
		Enter(EPhase::Recovery, TentacleArena::RetractSeconds);
		break;
	case EPhase::Recovery: Enter(EPhase::Idle, .25f); break;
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
	const bool bRetort = Phase==EPhase::Recovery && Rig->Recoveries==1;
	const FTentacleRetort Rage = bRetort ? FTentacleRetort::At(PhaseLength-TimeLeft) : FTentacleRetort{};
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
	const float Windup = bWarning ? FMath::SmoothStep(0.f,.59f,T)*FMath::SmoothStep(.07f,.48f,TimeLeft) :
		FMath::SmoothStep(0.f,.91f,Pressure)*(1-FMath::SmoothStep(.92f,1.14f,Pressure));
	const float Shock = bEntering ? 0.f : GetImpact();
	// Draw in, then project the open maw above the shoulder line. The
	// pressure wave starts a beat after the lift begins, on the vocal peak.
	const float Draw = IsRoaring() ? FMath::SmoothStep(0.f,.19f,Elapsed)*(1-FMath::SmoothStep(.20f,.38f,Elapsed)) : 0.f;
	const float Cry = IsRoaring() ? FMath::SmoothStep(.18f,.40f,Elapsed)*(1-FMath::SmoothStep(.94f,1.46f,Elapsed)) : 0.f;
	const float Tremor = Cry*FMath::Sin(Elapsed*32.f);
	const float Collapse = 1.f-Life;
	Yaw = FMath::FixedTurn(Yaw,float(Facing.Rotation().Yaw), DeltaSeconds*(Phase == EPhase::Falling ? 266.f : 112.f));
	auto& Watch = Rig->Watch;
	const bool bWatching = Phase==EPhase::Idle || Phase==EPhase::Volley || Phase==EPhase::Undertow;
	const FVector ToPlayer = Player->GetActorLocation()-GetActorLocation();
	const float Look = FMath::Clamp(float(FMath::FindDeltaAngleDegrees(double(Yaw),ToPlayer.Rotation().Yaw))/33.f,-1.f,1.f);
	Watch.Advance(DeltaSeconds,bWatching,Look);
	const float Breath = Life*FMath::Sin(Watch.Clock*2.08f);
	uint8 Occupied = Rig->Dive.Arm != INDEX_NONE ? 1 << Rig->Dive.Arm : 0;
	for (const auto& Strike : Strikes) Occupied |= 1 << Strike.Arm;
	const bool bCanStep = !bEntering && !bEvert && !IsExposed() && !IsDefeated() && Droop < .5f;
	const uint8 Landed = Rig->Stance.Advance(DeltaSeconds,Yaw,bCanStep,Occupied);
	const float Weight = (1-Droop)*Life;
	const float Roll = Rig->Stance.Shift * Weight;
	const float Height = 217 + Breath*10 - Droop*91 + Windup*41 - Shock*37 + Breach.Lift + Heave*32 - Throw*10 - Collapse*(bDefeatedWhileExposed ? 58 : 149)
		- 44*Draw + 98*Cry + 5*Tremor
		+ Rig->Stance.Heave*Weight*14 + 17*Watch.Draw - 21*Watch.Lock - 11*GetFootfall();
	const FRotator FacingRotation(2*Breath - 18*Droop + 9*Windup - 6*Shock + 10*Heave - 4*Throw + Breach.Pitch - 17*JetLean - 11*Draw + 18*Cry + 1.8f*Tremor - Collapse*7,
		Yaw,3*FMath::Sin(Watch.Clock*1.35f) + Breach.Roll + 2.8f*Roll - 34*Collapse + 6.5f*Watch.Twitch);
	const FVector Position = FVector(0,0,Height) + Facing*(Shock*44-Windup*26+Droop*28-Heave*29+Throw*22+Breach.Reach+JetLean*36+Cry*38-Draw*25)
		+ (FVector::UpVector ^ Facing)*(14*Roll+16*Watch.Twitch) + Facing*(34*Watch.Lock-16*Watch.Swallow);
	const FTransform CastHead(FacingRotation, Position, FVector(1+.014*Breath-.48*Breach.Stretch,
		1+.022*Breath-.48*Breach.Stretch+.08*Cry,1-.012*Breath+Breach.Stretch+.081*Cry-.05*Draw));
	// Reactions belong to the visible rig. Locked strikes, collision, and
	// projectile paths continue to use the pose from before the hit.
	FTransform Head = CastHead;
	const float Flinch = Rig->Flinch.Weight();
	const float HitSide = Rig->Flinch.Side;
	if (Flinch>0.f || bRetort)
	{
		const float Shift = Flinch * (bJet ? .28f : Phase==EPhase::Volley ? .56f : 1.f);
		const FVector Right = FVector::UpVector ^ Facing;
		Head.AddToTranslation(Rig->Flinch.Push*(37.*Shift) + Right*(45.*Rage.Turn - 10.*HitSide*Shift)
			+ FVector::UpVector*(15.*Shift + 94.*Rage.Open - 26.*Rage.Gather)
			+ Facing*(39.*Rage.Open - 38.*Rage.Gather));
		Head.SetRotation((FacingRotation + FRotator(7.*Shift + 22.*Rage.Open - 11.*Rage.Gather,
			-8.*HitSide*Shift + 18.*Rage.Turn,7.*HitSide*Shift - 11.*Rage.Turn)).Quaternion());
	}
	Body->SetRelativeTransform(Head);
	const float Wince = FMath::Min(1.f,Flinch);
	Rig->Jaw.Pose(Body,FMath::Max(Watch.Draw,Rage.Gather),Watch.Twitch,Wince,HitSide,Rage.Open);
	const float LidTime = FMath::Fmod(Age+1.45f,4.14f);
	const float Blink = FMath::Max(1-(bEntering ? Breach.Open : Life),FMath::Max(.23f*Droop,(1-Watch.Lock)*(1-FMath::SmoothStep(0.f,.135f,FMath::Abs(LidTime-.135f)))));
	const float LastCharge = Rig->Eyes.Charge;
	// Fill one eye per quarter of the break meter, then unwind the same
	// sequence over the vulnerable interval. Never shuffle on recovery.
	Rig->Eyes.Charge = FMath::FInterpConstantTo(LastCharge,GetStaggerFraction(),DeltaSeconds,1.28f);
	if (Rig->LastBlink != Blink || LastCharge != Rig->Eyes.Charge || Rig->Eyes.Flinch != Wince ||
		(Wince>0 && Rig->Eyes.HitSide != HitSide) || Age-Rig->EyeTime > (bWatching ? .031f : .064f) || Age < Rig->EyeTime)
	{
		Rig->Eyes.Flinch = Wince;
		Rig->Eyes.HitSide = HitSide;
		Rig->Eyes.SecondaryLook = Watch.Follow;
		Rig->Eyes.Squint = Watch.Lock;
		const float Elevation = -.34f + .26f*Windup + .1f*Breath - .23f*Watch.Lock;
		TentacleModel::UpdateEyes(Body,Rig->Eyes,Blink,Watch.Gaze,Elevation);
		Rig->LastBlink = Blink;
		Rig->EyeTime = Age;
	}
	const float Spill = bRetort ? Droop*(1.f-FMath::SmoothStep(.012f,.29f,Elapsed)) : Droop;
	Rig->Tongue.Pose(Tongue, Head, Landing, Watch.Clock, Spill, Windup, Shock, bEntering ? Breach.Open : 1.f,
		FMath::Max3(Tuck,.54f*Watch.Swallow,.84f*Rage.Tuck));
	Nectar->Advance(TongueNectar,Head,Rig->Tongue,Spill*Life,DeltaSeconds);
	if (auto* Mode = GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
		FleshHits->Advance(DeltaSeconds,*Mode->Wake);
	if (bJet)
	{
		Jet->Advance(this,Player,MintJet,MintWarning,CastHead,Elapsed);
		if (!GroundCues->Guided()) Jet->Drift(*GroundCues,GetActorLocation(),Elapsed);
	}
	else if (MintJet->IsVisible()) Jet->Drain(MintJet,DeltaSeconds);
	if (Phase == EPhase::Volley)
	{
		if (Elapsed-DeltaSeconds < TentacleModel::PodsAtRest(Volley->Num()))
			TentacleModel::UpdatePods(Body,Elapsed,Volley->Num());
		Volley->Advance(Seeds,this,Player,CastHead,Elapsed,*GroundCues);
		for (int32 I=0; I<Volley->Num(); ++I)
		{
			const float Cue = TentacleModel::SeedLaunchTime(I);
			if (Elapsed >= Cue && Elapsed-DeltaSeconds < Cue && Elapsed-Cue < .2f)
			{
				const FVector Socket = Body->GetComponentTransform().TransformPosition(TentacleModel::SeedSocket(I));
				const float Pitch = .96f+.04f*TentacleModel::SeedPod(I)+.012f*(I%2);
				UGameplayStatics::PlaySoundAtLocation(this,SeedLaunch,Socket,.70f,Pitch);
			}
		}
	}
	else if ((Phase == EPhase::Idle || bJet) && Volley->IsCoasting())
	{
		Volley->Advance(Seeds,this,Player,CastHead,Volley->CoastTime(DeltaSeconds),*GroundCues);
		if (!Seeds->IsVisible())
		{
			Volley->Reset(Seeds);
			if (Phase == EPhase::Idle) TimeLeft = FMath::Min(TimeLeft,.19f);
		}
	}
	if (IsExposed()) TongueHit->SetRelativeLocation(Rig->Tongue.WeakPoint());

	for (int32 i=0; i<Arms.Num(); ++i)
	{
		float Attack = 0;
		float SecondsFromImpact = 0;
		FVector Target = FVector::ZeroVector;
		for (int32 j = 0; j < Strikes.Num(); ++j)
		{
			if (Strikes[j].Arm != i) continue;
			Target = Strikes[j].Target;
			if (Phase == EPhase::Falling || Phase == EPhase::Dead)
			{
				Attack = Strikes[j].Reach * (1-Ease);
				SecondsFromImpact = Strikes[j].SecondsFromImpact;
				continue;
			}
			Attack = bWarning ? FMath::SmoothStep(0.f,.62f,T) : 1-FMath::SmoothStep(.14f,1.f,T);
			SecondsFromImpact = bWarning ? -TimeLeft : Elapsed;
			Strikes[j].Reach = Attack;
			Strikes[j].SecondsFromImpact = SecondsFromImpact;
			if (!GroundCues->Guided())
			{
				if (bWarning) GroundCues->Boil(GetActorLocation()+Target,TentacleArena::Radius,T,false);
			}
			else if (bWarning || T < .33f)
				SetRing(j, Target, TentacleArena::Radius, bWarning ? T : 1.f, Shock);
			else Markers[j]->SetVisibility(false);
		}
		// The corpse stops ticking after this pose. Leave its persistent vertex buffer at rest.
		if (IsDefeated() && TimeLeft <= 0.f) Rig->Arms[i].ResetMotionHistory();
		const FVector Tip = Rig->PoseArm(Arms[i],i,Head,Watch.Clock,bEntering,FMath::Max(Droop,Collapse),
			1.f-.083f*Collapse,Attack,SecondsFromImpact,Target);
		if (bEntering && (Rig->EntryContacts & (1<<i)))
			Plant(i,Tip,*Player);
		else if ((Landed & (1<<i)) && bCanStep)
		{
			Plant(i,Tip,*Player);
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
	ArenaGauge::Draw(*this, *Canvas, Boss->GetHealthFraction());
}
