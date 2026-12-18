#include "AI/Hopper/HopperMk3Combat.h"

#include "AI/Hopper/HopperArmModule.h"
#include "AI/Hopper/HopperEnemyCharacter.h"
#include "AI/Hopper/HopperPresentationComponent.h"
#include "AI/TunaSweeperAttackTelegraph.h"
#include "AI/TunaSweeperEnemyAIController.h"
#include "Combat/TunaSweeperCombatValue.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Effect/TunaSweeperCombatPatternEffectActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Sound/SoundBase.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"

namespace HopperMk3
{
    constexpr float Open = .78f;
    constexpr float Flight = .94f;
    constexpr float BlastRadius = 110.f;
    constexpr float SlamReach = 295.f;
    constexpr float HalfAngle = 54.f;
    constexpr float StompReach = 355.f;
    constexpr float StompTravel = .55f;
    constexpr float SlamWindup = 1.12f;
    constexpr float StompWindup = .92f;
    using FX = ATunaSweeperCombatPatternEffectActor;
    using Kind = ETunaSweeperCombatPatternEffect;

    FVector Feet(const AActor& Actor)
    {
        FVector Point = Actor.GetActorLocation();
        if (const auto* Pawn = Cast<ACharacter>(&Actor)) Point.Z -= Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        return Point;
    }

    float Sign(int32 Side) { return Side == 0 ? 1.f : -1.f; }
}

bool UHopperMk3Combat::Initialize(ATunaSweeperHopperEnemyCharacter& Owner)
{
    Mech = &Owner;
    const auto& Parts = Mech->GetPresentation()->Parts;
    Pods[0].Lid = Parts.FindRef(TEXT("Armor_Lid_L")).Get();
    Pods[0].Rack = Parts.FindRef(TEXT("Armor_Trim_L")).Get();
    Pods[1].Lid = Parts.FindRef(TEXT("Armor_Lid_R")).Get();
    Pods[1].Rack = Parts.FindRef(TEXT("Armor_Trim_R")).Get();
    for (auto& Pod : Pods)
    {
        if (!Pod.Lid.IsValid() || !Pod.Rack.IsValid()) return false;
        for (USceneComponent* Child : Pod.Rack->GetAttachChildren())
            if (auto* Box = Cast<UBoxComponent>(Child); Box && Box->ComponentHasTag(TEXT("HopperMechHitBox")))
                Pod.HitBox = Box;
        if (!Pod.HitBox.IsValid()) return false;
    }
    MissileAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Characters/CombatPatterns/Meshes/SM_CP_Missile.SM_CP_Missile"));
    if (!MissileAsset) return false;
    SmokeAsset = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Characters/ForestDrone/M_ForestDrone_CrashSmoke.M_ForestDrone_CrashSmoke"));
    GroundHit = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Effects/SmallBursts/NS_SB_Dust.NS_SB_Dust"));
    Latch = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_GunReloadStart.SW_GunReloadStart"));
    LaunchSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_RollingBomberSpawnerLaunch_FM.SFX_RollingBomberSpawnerLaunch_FM"));
    Blast = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_barrel_explosion_b.SW_barrel_explosion_b"));
    for (int32 Side = 0; Side < 2; ++Side)
    {
        FPod& Pod = Pods[Side];
        Pod.HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // The closed shoulder is a solid box. Give the exposed tube mouths the lip
        // of that box so a round fired upwards can reach what the cursor selects.
        const auto* Armor = Parts.FindRef(Side ? TEXT("Armor_Shoulder_R") : TEXT("Armor_Shoulder_L")).Get();
        if (Armor && Armor->GetStaticMesh())
        {
            FBox Exposed = Pod.Rack->GetStaticMesh()->GetBoundingBox();
            Exposed.Max.X = FMath::Max(Exposed.Max.X, Armor->GetStaticMesh()->GetBoundingBox().Max.X + 2.);
            Pod.HitBox->SetRelativeLocation(Exposed.GetCenter());
            Pod.HitBox->SetBoxExtent(Exposed.GetExtent());
        }
        // Rack vertices include the imported stow translation. Tube pitch is 12.6 cm.
        for (int32 Tube = 0; Tube < 3; ++Tube)
        {
            auto* Mouth = NewObject<USceneComponent>(Mech, NAME_None, RF_Transient);
            Mouth->SetupAttachment(Pod.Rack.Get());
            Mouth->SetRelativeLocation(FVector(16.1, HopperMk3::Sign(Side)*(64.8 + 12.6*Tube), 156.02));
            Mouth->RegisterComponent();
            Pod.Tubes[Tube] = Mouth;
        }
    }
    return true;
}

void UHopperMk3Combat::Sound(USoundBase* Cue, const FVector& At, float Volume, float Pitch) const
{
    if (Cue) UGameplayStatics::PlaySoundAtLocation(Mech, Cue, At, Volume, Pitch);
}

void UHopperMk3Combat::UpdateSmoke(FPod& Pod, float Dt)
{
    if (!SmokeAsset || !FApp::CanEverRender()) return;
    // Each damaged shoulder reuses three wisps.
    Pod.Time += Dt;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pod.Smoke); ++Index)
    {
        const float WispAge = Pod.Time - .33f*Index;
        if (WispAge < 0.f) continue;
        auto* Puff = Pod.Smoke[Index].Get();
        if (!Puff)
        {
            Puff = NewObject<UMaterialBillboardComponent>(Mech, NAME_None, RF_Transient);
            Puff->SetupAttachment(Mech->GetPresentation()->GetBodyRoot());
            Puff->SetCanEverAffectNavigation(false);
            Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Puff->SetGenerateOverlapEvents(false);
            Puff->SetCastShadow(false);
            auto* Soot = UMaterialInstanceDynamic::Create(SmokeAsset, Puff);
            Soot->SetScalarParameterValue(TEXT("WispSeed"), Index*.31f);
            Puff->AddElement(Soot, nullptr, false, 22.f, 24.f, nullptr);
            Puff->RegisterComponent();
            Pod.Smoke[Index] = Puff;
        }
        const float T = FMath::Frac(WispAge);
        const FVector At = Pod.Rack->Bounds.Origin + FVector(7.f*FMath::Sin(WispAge*5.f), 0, 56.f*T);
        Puff->SetWorldLocation(At);
        if (auto* Soot = Cast<UMaterialInstanceDynamic>(Puff->GetMaterial(0)))
            Soot->SetScalarParameterValue(TEXT("PuffAge"), T);
    }
}

void UHopperMk3Combat::UpdatePods(float Dt)
{
    using namespace HopperMk3;
    for (auto& Pod : Pods)
    {
        if (!Pod.Rack.IsValid() || !Pod.Lid.IsValid()) continue;
        if (Pod.Health <= 0.f)
        {
            UpdateSmoke(Pod, Dt);
            continue;
        }
        const float Old = Pod.Time;
        Pod.Time = FMath::Clamp(Old + (Pod.bOpening ? Dt : -Dt), 0.f, Open);
        if (Old == Pod.Time) continue;
        // Inverse of the closed FBX pose. Lift only after the rear hinge is clear.
        const FVector Hinge(-23,0,167);
        const FQuat Spin = FRotator(101.f*FMath::SmoothStep(0.f,.42f,Pod.Time),0,0).Quaternion();
        Pod.Lid->SetRelativeTransform(FTransform(Spin, Hinge - Spin.RotateVector(Hinge)));
        const float Lift = FMath::SmoothStep(.42f, Open, Pod.Time);
        Pod.Rack->SetRelativeLocation(FVector(0,0,19.15f*Lift));
        if (Pod.HitBox.IsValid())
            Pod.HitBox->SetCollisionEnabled(Lift > .48f ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
        if (Pod.Time == Open || Pod.Time == 0.f) Sound(Latch, Pod.Rack->Bounds.Origin, .52f, .78f);
    }
}

float UHopperMk3Combat::HitPart(UPrimitiveComponent* Hit, float Damage)
{
    using namespace HopperMk3;
    for (auto& Pod : Pods)
    {
        if (!Hit || Pod.HitBox.Get() != Hit || !Hit->IsQueryCollisionEnabled() || Pod.Health <= 0.f) continue;
        const float Applied = TunaSweeperCombatValue::Round(Damage * (Pod.Shots == 3 ? 1.5f : 1.f));
        Pod.Health = FMath::Max(0.f, Pod.Health - Applied);
        Pod.ExposureDamage += Applied;
        const FVector At = Pod.Rack->Bounds.Origin;
        if (Pod.Health <= 0.f)
        {
            Pod.bOpening = false;
            Pod.HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Pod.Rack->SetHiddenInGame(true);
            FX::Spawn(Mech->GetWorld(), Kind::RobotDeath, At, 82.f, FVector::UpVector, Mech);
            Pod.Time = 0.f;
            Sound(Blast, At, .75f, 1.1f);
            Recoil = 1.f;
            if (BothPodsLost()) PilotReaction = 1.1f;
        }
        else if (Pod.bOpening && Pod.ExposureDamage >= 24.f && Pod.Shots < 3)
        {
            Pod.bOpening = false;
            FX::Spawn(Mech->GetWorld(), Kind::MissileLaunch, At, 40.f, FVector::UpVector, Mech);
            Sound(Latch, At, 1.f, .65f);
            Recoil = .6f;
        }
        return Applied;
    }
    return Damage;
}

bool UHopperMk3Combat::FindGround(const FVector& At, FVector& Out) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HopperPodGround), false, Mech);
    if (Target.IsValid()) Query.AddIgnoredActor(Target.Get());
    FHitResult Hit;
    if (!Mech->GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0,0,75), At - FVector(0,0,160), ECC_Visibility, Query)
        || Hit.ImpactNormal.Z < .65f || FMath::Abs(At.Z-Hit.ImpactPoint.Z) > 75.) return false;
    Out = Hit.ImpactPoint;
    return true;
}

ATunaSweeperAttackTelegraph* UHopperMk3Combat::WarnAt(const FVector& At)
{
    FActorSpawnParameters Spawn;
    Spawn.Owner = Mech;
    return Mech->GetWorld()->SpawnActor<ATunaSweeperAttackTelegraph>(At, FRotator::ZeroRotator, Spawn);
}

void UHopperMk3Combat::SelectAttack()
{
    using namespace HopperMk3;
    auto* AI = Cast<ATunaSweeperEnemyAIController>(Mech->GetController());
    AActor* Victim = AI ? AI->GetFocusActor() : nullptr;
    if (!IsValid(Victim) || !AI->IsEngagedWith(Victim) || !Victim->CanBeDamaged()) return;
    const auto* Factions = Mech->GetWorld()->GetSubsystem<UTunaSweeperFactionSubsystem>();
    if (!Factions || !Factions->CanTargetActor(Mech, Victim)) return;
    const FVector Delta = Feet(*Victim) - Feet(*Mech);
    if (FMath::Abs(Delta.Z) > 100.) return;
    const bool Facing = Mech->CanAttackHopperTarget(Victim);
    // A radial shockwave can defend the blind side, even before the slow torso turns.
    if (Delta.Size2D() <= 235.)
    {
        const bool bStomp = !Facing || bNextStomp || !IsValid(Mech->GetArmModule(NextSide == 0));
        Start(bStomp ? EAttack::Stomp : EAttack::Slam, *Victim);
        bNextStomp = !bStomp;
        return;
    }
    if (!Facing) return;
    const bool bCanPincer = Pods[0].Health > 0.f && Pods[1].Health > 0.f;
    if (!bCanPincer && (BothPodsLost() || bNextPincer))
    {
        // Without pods, close for melee and use the arms against distant targets.
        if (BothPodsLost() && Delta.Size2D() <= 550.) return;
        Target = Victim;
        if (FindGround(Feet(*Victim), Center)) Mech->BeginBurstAt(Center);
        bNextPincer = false;
        return;
    }
    Start(bNextPincer ? EAttack::Pincer : EAttack::Ripple, *Victim);
    bNextPincer = !bNextPincer;
}

void UHopperMk3Combat::Start(EAttack Next, AActor& Victim)
{
    using namespace HopperMk3;
    Target = &Victim;
    Axis = Mech->GetActorForwardVector().GetSafeNormal2D();
    ActiveSide = NextSide;
    if (Next == EAttack::Ripple && Pods[ActiveSide].Health <= 0.f) ActiveSide = 1-ActiveSide;
    NextSide = 1-ActiveSide;
    Age = 0.f;
    Round = 0;
    bStruck = false;
    WaveRadius = 0.f;
    WaveHits.Reset();
    bFollowThrough = false;
    if (Next == EAttack::Stomp || Next == EAttack::Slam)
    {
        const FVector Ground = Feet(*Mech);
        const auto& Planted = Mech->GetPresentation()->Gait.Feet[ActiveSide];
        const FVector Foot = Planted.bPlanted ? FVector(Planted.Position.X, Planted.Position.Y, Ground.Z) :
            Ground + Mech->GetActorRightVector()*Sign(ActiveSide)*44.f;
        if (!FindGround(Next == EAttack::Stomp ? Foot : Ground, Center)) return;
        Warning = WarnAt(Center);
        if (!Warning.IsValid()) return;
        if (Next == EAttack::Stomp) Warning->InitCircle(Center, StompReach, StompWindup);
        else Warning->InitSector(Center, Axis, SlamReach, HalfAngle, SlamWindup);
    }
    else
    {
        Axis = (Victim.GetActorLocation()-Mech->GetActorLocation()).GetSafeNormal2D();
        Center = Feet(Victim);
        NextShot = 1.18f;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            FPod& Pod = Pods[Side];
            Pod.bOpening = Pod.Health > 0.f && (Next == EAttack::Pincer || Side == ActiveSide);
            Pod.ExposureDamage = 0.f;
            Pod.Shots = 0;
        }
    }
    Attack = Next;
    Sound(Latch, Mech->GetActorLocation(), .68f, .64f);
    Mech->GetCharacterMovement()->StopMovementImmediately();
    if (auto* AI = Cast<ATunaSweeperEnemyAIController>(Mech->GetController())) AI->NotifyCombatPatternStarted();
}

void UHopperMk3Combat::Advance(float Dt)
{
    if (Dt <= 0.f) return;
    if (Mech->BoardingViewer.IsValid() && Mech->BoardingViewer->IsViewingHopper(Mech.Get())) return;
    if (Attack != EAttack::Idle)
    {
        const auto* Factions = Mech->GetWorld()->GetSubsystem<UTunaSweeperFactionSubsystem>();
        if (!Target.IsValid() || !Factions || !Factions->CanTargetActor(Mech,Target.Get()))
        {
            Cancel(false);
            return;
        }
    }
    Age += Dt;
    if (PilotReaction > 0.f)
    {
        PilotReaction = FMath::Max(0.f, PilotReaction - Dt);
        if (auto* Pilot = Mech->GetPresentation()->GetPilotMesh(); IsValid(Pilot))
        {
            const float T = 1.f - PilotReaction/1.1f;
            const float Weight = FMath::Sin(UE_PI*T);
            Pilot->SetRelativeRotation(FRotator(9.f*Weight, 24.f*Weight*FMath::Sin(4.f*UE_PI*T), 0.f));
        }
    }
    Recoil = FMath::Max(0.f, Recoil - Dt*2.6f);
    UpdatePods(Dt);
    UpdateMissiles(Dt);
    switch (Attack)
    {
    case EAttack::Idle:
        if (!Mech->IsStandardCombatSuppressed() && !Mech->BurstRoundsRemaining &&
            Mech->GetWorld()->GetTimeSeconds() >= Mech->NextBurstActionTime) SelectAttack();
        break;
    case EAttack::Ripple:
    case EAttack::Pincer:
        UpdateVolley();
        break;
    case EAttack::Slam:
    case EAttack::Stomp:
        UpdateMelee();
        break;
    case EAttack::Recover:
        Pose(0,0,0);
        if (Age >= Recovery && Missiles.IsEmpty())
        {
            Attack = EAttack::Idle;
            Target.Reset();
            if (bFollowThrough) Mech->BeginBurstAt(Center);
        }
        break;
    }
}

void UHopperMk3Combat::Recover(float Delay)
{
    for (auto& Pod : Pods) Pod.bOpening = false;
    if (Warning.IsValid()) Warning->Destroy();
    Warning.Reset();
    Attack = EAttack::Recover;
    Recovery = Delay;
    Age = 0.f;
    Pose(0,0,0);
}

void UHopperMk3Combat::Cancel(bool bEndEncounter)
{
    for (auto& Missile : Missiles)
        if (Missile.Warning.IsValid()) Missile.Warning->Destroy();
    Missiles.Reset();
    Recoil = 0.f;
    Recover(0.f);
    for (auto& Pod : Pods)
    {
        if (bEndEncounter)
            for (auto& Puff : Pod.Smoke)
                if (Puff.IsValid()) Puff->DestroyComponent();
        if (Pod.Health <= 0.f && !bEndEncounter) continue;
        Pod.Time = 0.f;
        if (Pod.Lid.IsValid()) Pod.Lid->SetRelativeTransform(FTransform::Identity);
        if (Pod.Rack.IsValid()) Pod.Rack->SetRelativeLocation(FVector::ZeroVector);
        if (Pod.HitBox.IsValid()) Pod.HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (PilotReaction > 0.f)
    {
        if (auto* Pilot = Mech->GetPresentation()->GetPilotMesh(); IsValid(Pilot))
            Pilot->SetRelativeRotation(FRotator::ZeroRotator);
        PilotReaction = 0.f;
    }
    auto* P = Mech->GetPresentation();
    if (bEndEncounter && IsValid(P) && P->bMechActive && IsValid(P->GetBodyRoot()) && P->GetBodyRoot()->IsRegistered())
        P->ApplyBodyPose();
    Attack = EAttack::Idle;
    Target.Reset();
    bFollowThrough = false;
}

void UHopperMk3Combat::UpdateVolley()
{
    const bool bPair = Attack == EAttack::Pincer;
    const float Brace = FMath::SmoothStep(0.f,.6f,Age) * (1.f-FMath::SmoothStep(2.f,2.65f,Age));
    Pose((bPair ? 9.f : 4.f)*Brace, -3.f*Brace, 0);
    if (!Pods[0].bOpening && !Pods[1].bOpening)
    {
        Recover(1.2f);
        return;
    }
    if (Round < 3 && Age >= NextShot)
    {
        for (int32 Side = 0; Side < 2; ++Side)
            if (Pods[Side].bOpening && Pods[Side].Time >= HopperMk3::Open) Launch(Side, Round);
        ++Round;
        NextShot = Age + (bPair ? .30f : .39f);
    }
    if (Round == 3 && Age > NextShot + .36f)
    {
        bFollowThrough = bPair && Pods[0].Shots == 3 && Pods[1].Shots == 3;
        Recover(bFollowThrough ? .8f : 1.1f);
    }
}

void UHopperMk3Combat::Launch(int32 Side, int32 Tube)
{
    using namespace HopperMk3;
    auto& Pod = Pods[Side];
    if (!Pod.Tubes[Tube].IsValid()) return;
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Axis);
    FVector Aim;
    if (Attack == EAttack::Pincer)
    {
        Aim = Center + Right*Sign(Side)*182.f + Axis*((Tube-1)*190.f);
    }
    else
    {
        const FVector Motion = Target->GetVelocity().GetClampedToMaxSize2D(480.f);
        const FVector Lead = FVector(Motion.X,Motion.Y,0) * (.36f*Tube);
        Aim = Feet(*Target) + Lead;
        // Never send a forward-facing tube backwards when the target crosses the chassis.
        const double Ahead = FVector::DotProduct(Aim-Mech->GetActorLocation(),Axis);
        Aim += Axis*FMath::Max(0.,110.-Ahead);
    }
    FVector Ground;
    if (!FindGround(Aim, Ground)) return;
    ATunaSweeperAttackTelegraph* Marker = WarnAt(Ground);
    if (!Marker) return;
    Marker->InitCircle(Ground, BlastRadius, Flight);
    auto& Shot = Missiles.AddDefaulted_GetRef();
    Shot.Warning = Marker;
    Shot.Origin = Pod.Tubes[Tube]->GetComponentLocation();
    Shot.Forward = Pod.Tubes[Tube]->GetForwardVector();
    Shot.Impact = Ground;
    auto* Rocket = NewObject<UStaticMeshComponent>(Marker);
    Marker->AddInstanceComponent(Rocket);
    Rocket->SetCanEverAffectNavigation(false);
    Rocket->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rocket->SetGenerateOverlapEvents(false);
    Rocket->SetupAttachment(Marker->GetRootComponent());
    Rocket->SetStaticMesh(MissileAsset);
    const float Height = FMath::Max(1.f,float(MissileAsset->GetBoundingBox().GetSize().Z));
    Rocket->SetRelativeScale3D(FVector(42.f / Height));
    Rocket->RegisterComponent();
    Rocket->SetWorldLocationAndRotation(Shot.Origin, FRotationMatrix::MakeFromZ(Shot.Forward).ToQuat());
    Shot.Mesh = Rocket;
    ++Pod.Shots;
    Recoil = .46f;
    FX::Spawn(Mech->GetWorld(), Kind::MissileLaunch, Shot.Origin, 39.f, Shot.Forward, Mech);
    Sound(LaunchSound, Shot.Origin, .50f, 1.f + .08f*Tube);
}

void UHopperMk3Combat::UpdateMissiles(float Dt)
{
    using namespace HopperMk3;
    for (int32 Index = Missiles.Num()-1; Index >= 0; --Index)
    {
        auto& Shot = Missiles[Index];
        if (!Shot.Warning.IsValid())
        {
            Missiles.RemoveAtSwap(Index);
            continue;
        }
        Shot.Age += Dt;
        const float T = FMath::Min(1.f, Shot.Age / Flight);
        Shot.Warning->SetProgress(T);
        if (T >= 1.f)
        {
            FX::Spawn(Mech->GetWorld(), Kind::Impact, Shot.Impact, BlastRadius, FVector::UpVector, Mech);
            Sound(Blast, Shot.Impact, .40f, 1.2f);
            Strike(*Shot.Warning.Get(), BlastRadius, 14.f);
            Shot.Warning->Destroy();
            Missiles.RemoveAtSwap(Index);
            continue;
        }
        if (!Shot.Mesh.IsValid()) continue;
        // Tangent starts at the moving tube's forward axis and ends in a steep dive.
        const FVector Start = Shot.Forward*400.f;
        const FVector End(0,0,-780.f);
        const FVector At = FMath::CubicInterp(Shot.Origin,Start,Shot.Impact,End,T);
        const FVector Tangent = FMath::CubicInterpDerivative(Shot.Origin,Start,Shot.Impact,End,T).GetSafeNormal();
        Shot.Mesh->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromZ(Tangent).ToQuat());
        Shot.TrailDelay -= Dt;
        if (Shot.TrailDelay <= 0)
        {
            FX::Spawn(Mech->GetWorld(), Kind::MissileTrail, At-Tangent*18.f, 28.f, -Tangent, Shot.Warning.Get());
            Shot.TrailDelay = .065f;
        }
    }
}

void UHopperMk3Combat::Pose(float Crouch, float Lean, float Roll, float Lift, float ArmPitch)
{
    auto* P = Mech->GetPresentation();
    if (!IsValid(P) || !IsValid(P->GetBodyRoot())) return;
    P->CombatOffset = FVector(-Recoil*6.f, -HopperMk3::Sign(ActiveSide)*Lift*.24f, -Crouch);
    P->CombatLean = FRotator(Lean+Recoil*6.f,0,Roll*HopperMk3::Sign(ActiveSide));
    for (int32 Side=0; Side<2; ++Side)
    {
        P->StompLift[Side] = Side == ActiveSide ? Lift : 0.f;
        if (auto* Socket = P->GetArmSocket(Side==0); IsValid(Socket))
            Socket->SetRelativeRotation(FRotator(Side == ActiveSide ? ArmPitch : 0, 0, 0));
    }
}

void UHopperMk3Combat::UpdateMelee()
{
    using namespace HopperMk3;
    if (!Warning.IsValid())
    {
        Recover(.75f);
        return;
    }
    const bool bStamp = Attack == EAttack::Stomp;
    const float Windup = bStamp ? StompWindup : SlamWindup;
    const float Since = Age - Windup;
    const float Raise = FMath::SmoothStep(0.f,Windup*.65f,Age);
    const float Down = FMath::SmoothStep(-.19f,0.f,Since);
    const float Lift = Raise * (1.f - Down);
    const float Land = Down * (1.f-FMath::SmoothStep(.09f, bStamp ? .56f : 1.4f, Since));
    if (bStamp)
        Pose(4*Lift+12*Land, -4*Land, -4*Lift+2*Land, 37*Lift);
    else
        Pose(4*Lift+28*Land, 7*Lift-10*Land, -4*Lift+6*Land, 0, 111*Lift+12*Land);
    if (Since < 0)
    {
        Warning->SetProgress(Age / Windup);
        return;
    }
    if (!bStruck)
    {
        bStruck = true;
        const FVector At = bStamp ? Center : Center + Axis*48.f + Mech->GetActorRightVector()*Sign(ActiveSide)*77.f;
        if (GroundHit && FApp::CanEverRender())
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(Mech, GroundHit, At + FVector(0,0,3), FRotator::ZeroRotator, FVector(bStamp ? .65f : .92f));
        FX::Spawn(Mech->GetWorld(), Kind::Impact, At, bStamp ? 110.f : 143.f, FVector::UpVector, Mech);
        Sound(Blast, At, .76f, .68f);
        Sound(Mech->GetPresentation()->FootfallSound, At, 1.5f, .6f);
        if (!bStamp)
        {
            Strike(*Warning.Get(), SlamReach, 22.f);
            Warning->SetActorHiddenInGame(true);
        }
    }
    if (bStamp)
    {
        const float Front = FMath::Min(1.f, Since / StompTravel);
        Warning->SetWaveFront(Front);
        Strike(*Warning.Get(), Front*StompReach, 16.f, WaveRadius);
        WaveRadius = Front*StompReach;
    }
    if (Since >= (bStamp ? StompTravel : 1.45f)) Recover(bStamp ? .85f : .10f);
}

void UHopperMk3Combat::Strike(ATunaSweeperAttackTelegraph& Marker, float Radius, float Damage, float PreviousRadius)
{
    using namespace HopperMk3;
    auto* World = Mech->GetWorld();
    auto* Factions = World->GetSubsystem<UTunaSweeperFactionSubsystem>();
    if (!Factions) return;
    TArray<AActor*> Hostiles;
    Factions->GetActorsWithAttitude(Mech, ETunaSweeperFactionAttitude::Hostile, Hostiles);
    const FVector Origin = Marker.GetActorLocation();
    const bool bWave = PreviousRadius >= 0.f;
    const bool bFist = &Marker == Warning.Get() && !bWave;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HopperShockCover), false, Mech);
    FCollisionObjectQueryParams Cover;
    Cover.AddObjectTypesToQuery(ECC_WorldStatic);
    Cover.AddObjectTypesToQuery(ECC_WorldDynamic);
    for (AActor* Victim : Hostiles)
    {
        if (!Factions->CanTargetActor(Mech,Victim) || (bWave && WaveHits.Contains(Victim))) continue;
        const FVector Delta = Feet(*Victim)-Origin;
        if (FMath::Abs(Delta.Z)>95.) continue;
        const ACharacter* Pawn = Cast<ACharacter>(Victim);
        const float Extent = Pawn ? Pawn->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.f;
        const float Range = Delta.Size2D();
        if (bWave && Range+Extent < PreviousRadius) continue;
        float Clearance = Range - Extent - Radius;
        if (bFist)
        {
            const double Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Axis,Delta.GetSafeNormal2D()),-1.,1.));
            const double Outside = FMath::Clamp(Angle - FMath::DegreesToRadians(double(HalfAngle)),0.,UE_DOUBLE_PI*.5);
            Clearance = FMath::Max(Clearance, float(Range * FMath::Sin(Outside))-Extent);
        }
        auto* Scratch = Victim->FindComponentByClass<UTunaSweeperScratchComponent>();
        if (Clearance > 0 && (bWave || !Scratch || Clearance > Scratch->GetProjectileNearMissMarginCm())) continue;
        FHitResult Block;
        if (World->LineTraceSingleByObjectType(Block, Origin+FVector(0,0,35), Victim->GetActorLocation(), Cover, Query)
            && Block.GetActor()!=Victim) continue;
        if (bWave) WaveHits.Add(Victim);
        if (Scratch)
            Scratch->TryRegisterNearMiss(&Marker, 0, bWave || bFist ? ETunaSweeperNearMissAttackType::Melee :
                ETunaSweeperNearMissAttackType::Projectile, Clearance, Clearance<=0.f);
        if (Clearance <= 0.f) UGameplayStatics::ApplyDamage(Victim, Damage, Mech->GetController(), Mech, nullptr);
    }
}
