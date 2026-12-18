#include "MireVolley.h"

#include "ArenaWindup.h"
#include "MireSeed.h"
#include "MireWake.h"
#include "TentacleModel.h"
#include "BossTest/TentacleArena.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "CollisionShape.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace MireVolley
{
	constexpr float LockLead = .15f;
	constexpr float Radius = 22.f;
	constexpr float Step = 1.f / 45.f;
	constexpr float RollSpeed = 725.f;

	// The first pair peel apart, the third cuts back toward the nest.
	// Subsequent pairs reuse the two outside lanes without retargeting.
	FVector RollVelocity(const FVector& Incoming, int32 Index)
	{
		const FVector Forward = Incoming.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector Across = FVector::UpVector ^ Forward;
		if (Index == 1) return -Across * RollSpeed;
		if (Index == 2) return (Across - Forward * .46).GetSafeNormal2D() * (RollSpeed * .91);
		return Across * RollSpeed;
	}

	// A tall arc must still stop at the same cover that blocks the low wave.
	// Pick a point just inside the near face so the 3D sweep hits actual rock.
	FVector Aim(UWorld* World, const FVector& Start, const FVector& Target, double Water,
		const FCollisionQueryParams& Query)
	{
		const FVector From(Start.X, Start.Y, Water + 112.);
		const FVector To(Target.X, Target.Y, From.Z);
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(Radius), Query) && Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MirePillar")))
			return Hit.Location + (To - From).GetSafeNormal2D() * Radius;
		return Target;
	}

	// Character capsules can ignore visibility traces. Sweep relative to the
	// moving capsule, stopping the test at the first wall or water contact.
	bool Contact(AActor* Owner, ATunaSweeperTopDownCharacter* Player, const FVector& From,
		const FVector& To, int32 AttackId, bool& bNearMiss, float& Fraction)
	{
		UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
		if (!Capsule || !Capsule->IsQueryCollisionEnabled()) return false;
		const FVector End = FMath::Lerp(From, To, Fraction);
		if (Player->IsRolling())
		{
			if (auto* Scratch = Player->GetScratchComponent(); Scratch && !bNearMiss)
			{
				const FVector Center = Capsule->GetComponentLocation();
				const FVector Axis = Capsule->GetUpVector() * Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere();
				FVector A, B;
				FMath::SegmentDistToSegmentSafe(From, End, Center - Axis, Center + Axis, A, B);
				const float Gap = FVector::Distance(A, B) - Capsule->GetScaledCapsuleRadius() - Radius;
				// Wait until closest approach to award a graze. A seed entering
				// the outer margin may still cross the capsule on the next chord.
				const bool bClosest = Gap <= 0.f || ((End - From) | (A - B)) >= 0. || Fraction < 1.f;
				if (bClosest && Gap <= Scratch->GetProjectileNearMissMarginCm())
					bNearMiss = Scratch->TryRegisterNearMiss(Owner, AttackId,
						ETunaSweeperNearMissAttackType::Projectile, Gap, Gap <= 0.f);
			}
			return false;
		}
		FHitResult Hit;
		if (!Capsule->SweepComponent(Hit, From, End, FQuat::Identity, FCollisionShape::MakeSphere(Radius)))
			return false;
		Fraction *= Hit.Time;
		return true;
	}
}

FVector FMireVolley::FSeed::Position(float Age) const
{
	if (RollStart < 0.f)
	{
		const double T = Age - FMath::Max(DropStart, 0.f);
		return Start + Velocity * T - FVector(0, 0, .5 * Gravity * T * T);
	}
	const double T = Age - RollStart;
	if (TurnSeconds <= 0.f) return Start + Velocity * T;
	const double Angle = TurnRate * FMath::Min(T, double(TurnSeconds));
	const FVector Offset = Start - Pillar + Velocity * FMath::Max(0., T - TurnSeconds);
	return Pillar + Offset.RotateAngleAxis(Angle, FVector::UpVector);
}

FVector FMireVolley::FSeed::VelocityAt(float Age) const
{
	if (RollStart < 0.f) return Velocity - FVector(0, 0, Gravity * (Age - FMath::Max(DropStart,0.f)));
	if (TurnSeconds <= 0.f) return Velocity;
	const double Angle = TurnRate * FMath::Min(Age - RollStart, TurnSeconds);
	return Velocity.RotateAngleAxis(Angle, FVector::UpVector);
}

void FMireVolley::FSeed::RoundPillar(const FVector& Nest, int32 Index)
{
	// Follow the cylinder to the shoulder, then continue along its tangent.
	// Aim from the pillar toward the nest, never toward a moving player.
	Pillar.Z = Start.Z;
	const FVector Front = (Nest - Pillar).GetSafeNormal2D();
	const FVector Radial = (Start - Pillar).GetSafeNormal2D();
	const double Side = Index == 1 ? -1. : 1.;
	const double Bearing = FMath::Atan2((Front ^ Radial).Z, Front | Radial);
	const double Arc = FMath::Max(0., FMath::DegreesToRadians(Index == 2 ? 56. : 77.) - Side * Bearing);
	const double Speed = MireVolley::RollSpeed * (Index == 2 ? .71 : .86);
	const double Rate = Speed / FMath::Max(1., FVector::Dist2D(Start,Pillar));
	Velocity = (FVector::UpVector ^ Radial) * (Side * Speed);
	TurnRate = FMath::RadiansToDegrees(Side * Rate);
	TurnSeconds = float(Arc / Rate);
}

void FMireVolley::FSeed::Land(const FVector& Point, float Age, const FVector& Nest, int32 Lane)
{
	Start = FVector(Point.X,Point.Y,Nest.Z+MireVolley::Radius+5.);
	if (DropStart >= 0.f && Support.IsValid() && Support->GetActorEnableCollision())
		RoundPillar(Nest,Lane);
	else Velocity = MireVolley::RollVelocity(Velocity,Lane);
	Gravity = 0.;
	RollStart = Age;
}

bool FMireVolley::FSeed::Reflect(const FHitResult& Wall, const FVector& Point, float Age)
{
	if (RollStart < 0.f || bRebounded || Wall.bStartPenetrating) return false;
	const FVector Normal = Wall.Normal.GetSafeNormal2D();
	const FVector Incoming = VelocityAt(Age);
	if ((Incoming | Normal) >= 0.) return false;
	Start = Point + Normal*.5;
	Velocity = Incoming.MirrorByVector(Normal)*.82;
	TurnSeconds = 0.f;
	bRebounded = true;
	RollStart = Age;
	return true;
}

void FMireVolley::FSeed::Preview(UWorld& World, const FCollisionQueryParams& Query, const FVector& Nest,
	int32 Lane, float Life, float Expiry, FArenaWindup& Cues) const
{
	using namespace MireVolley;
	if (bRebounded || Expiry-Life < .1f) return;
	const float Lead = Cues.Guided() ? .51f : .34f;
	const float Horizon = FMath::Min(Life+Lead,Expiry);
	// Predict on a copy so the hint can never consume a rebound or damage
	// cover. Straight rolls cost one sphere sweep, even at low frame rates.
	FSeed Out = *this;
	if (RollStart < 0.f)
	{
		if (DropStart < 0.f || !Support.IsValid() || !Support->GetActorEnableCollision()) return;
		const double Height = FMath::Max(0.,Start.Z-Nest.Z-Radius);
		const float At = DropStart + float((Velocity.Z + FMath::Sqrt(Velocity.Z*Velocity.Z + 2.*Gravity*Height))/Gravity);
		if (At > Horizon || At < Life) return;
		Out.Land(Position(At),At,Nest,Lane);
	}
	else
	{
		// During a wrapped turn, use the same short chords as the simulation.
		float At = Life;
		while (At < Horizon)
		{
			const float Next = At-RollStart < TurnSeconds ? FMath::Min(At+Step,Horizon) : Horizon;
			FHitResult Hit;
			if (World.SweepSingleByChannel(Hit,Position(At),Position(Next),FQuat::Identity,
				ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query))
			{
				if (!Out.Reflect(Hit,Hit.Location,FMath::Lerp(At,Next,Hit.Time))) return;
				break;
			}
			At = Next;
		}
		if (!Out.bRebounded) return;
	}
	// Stop short of a second wall, and never draw a tail beyond expiry.
	const float Span = FMath::Min(Expiry-Out.RollStart, Cues.Guided() ? .34f : .28f);
	if (Span < .10f) return;
	FVector Path[8];
	int32 Count = 1;
	Path[0] = Out.Start;
	for (; Count<UE_ARRAY_COUNT(Path); ++Count)
	{
		Path[Count] = Out.Position(Out.RollStart+Span*Count/(UE_ARRAY_COUNT(Path)-1));
		if (World.SweepTestByChannel(Path[Count-1],Path[Count],FQuat::Identity,
			ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query)) break;
	}
	Cues.Rebound(MakeArrayView(Path,Count),Lead-(Out.RollStart-Life),Life);
}

void FMireVolley::Begin(float HealthFraction)
{
	// Commit once so a hit during the burst cannot add an unannounced shot.
	SeedCount = HealthFraction <= .35f ? Capacity : HealthFraction <= .70f ? 5 : 3;
	for (FSeed& Seed : Seeds) Seed = {};
	FirstAttackId += Capacity;
	LastTime = -1.f;
}

void FMireVolley::Reset(UProceduralMeshComponent* Mesh)
{
	Mesh->SetVisibility(false);
	SeedCount = 0;
	LastTime = -1.f;
}

void FMireVolley::Advance(UProceduralMeshComponent* Mesh, ATentacleBoss* Owner, APawn* Player,
	const FTransform& Head, float Time, FArenaWindup& Cues)
{
	using namespace MireVolley;
	if (Time >= Duration+AfterVolley)
	{
		Reset(Mesh);
		return;
	}
	const FTransform& Root = Owner->GetActorTransform();
	const double Water = Root.GetLocation().Z;
	const FVector Current = Player->GetActorLocation();
	auto* Character = Cast<ATunaSweeperTopDownCharacter>(Player);
	if (LastTime < 0.f)
	{
		LastHead = Head;
		LastPlayer = Current;
	}
	const float Previous = FMath::Max(LastTime, 0.f);
	auto Blend = [&](float At)
	{
		return Time > Previous ? FMath::Clamp((At - Previous) / (Time - Previous), 0.f, 1.f) : 1.f;
	};
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MireVolley), false, Owner);
	Query.AddIgnoredActor(Player);
	const FVector Travel = Current - LastPlayer;
	MireSeed::FShot Shots[Capacity];
	for (int32 I = 0; I < SeedCount; ++I)
	{
		FSeed& Seed = Seeds[I];
		const int32 Lane = I < 3 ? I : (I - 3) % 2;
		const float Launch = TentacleModel::SeedLaunchTime(I);
		const float Lock = Launch - LockLead;
		if (Previous < Lock && Time >= Lock)
			Seed.Target = FMath::Lerp(LastPlayer, Current, Blend(Lock));
		const float Life = Time - Launch;
		if (Life < 0.f) continue;
		if (Previous < Launch)
		{
			FTransform Pose;
			Pose.Blend(LastHead, Head, Blend(Launch));
			Seed.Start = Root.TransformPosition(Pose.TransformPosition(TentacleModel::SeedSocket(I)));
			const FVector Goal = Aim(Owner->GetWorld(), Seed.Start, Seed.Target, Water, Query);
			const double Flight = FMath::Clamp(FVector::Dist2D(Seed.Start, Goal) / 1100., .48, 1.4);
			// Clear the crown even at point-blank range, then continue past
			// the locked position under the same acceleration until impact.
			const double Arch = FMath::Max(115., .28 * (Seed.Start.Z - Goal.Z) + 20.);
			Seed.Gravity = 8. * Arch / (Flight * Flight);
			Seed.Velocity = (Goal - Seed.Start) / Flight + FVector(0, 0, .5 * Seed.Gravity * Flight);
		}

		// Leave time for the terminal splash before the next attack. A chord
		// ending at contact spends its remaining time on the new trajectory.
		const float Expiry = Duration + AfterVolley - MireSeed::BurstSeconds - Launch;
		const float Until = FMath::Min(Life, Expiry);
		float Age = FMath::Max(0.f, Previous - Launch);
		while (Seed.ImpactTime < 0.f && Age < Until)
		{
			const float Next = FMath::Min(Age + Step, Until);
			const bool bRolling = Seed.RollStart >= 0.f;
			const FVector Start = Seed.Position(Age);
			const FVector End = Seed.Position(Next);
			FHitResult Wall;
			const bool bWall = Owner->GetWorld()->SweepSingleByChannel(Wall, Start, End,
				FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Query);
			float Fraction = bWall ? Wall.Time : 1.f;
			bool bLand = !bRolling && bWall && Wall.ImpactNormal.Z > .75 && Wall.ImpactPoint.Z <= Water + 5.;
			if (!bRolling && End.Z <= Water + Radius)
			{
				const float Fall = (Start.Z - Water - Radius) / FMath::Max(Start.Z - End.Z, 1.e-8);
				if (Fall <= Fraction)
				{
					Fraction = FMath::Max(0.f, Fall);
					bLand = true;
				}
			}
			const bool bHit = Character && Contact(Owner, Character,
				Start + Travel * (1 - Blend(Launch + Age)),
				End + Travel * (1 - Blend(Launch + Next)), FirstAttackId + I, Seed.bNearMiss, Fraction);
			Age = FMath::Lerp(Age, Next, Fraction);
			const FVector Point = FMath::Lerp(Start, End, Fraction);
			if (bRolling) Seed.RollDistance += FVector::Dist2D(Start, Point);
			if (bHit)
			{
				Seed.ImpactTime = Age;
				// The player may be facing away from the ricochet. Report the
				// final incoming tangent, including the turn around a pillar.
				UGameplayStatics::ApplyPointDamage(Player,7.f,Seed.VelocityAt(Age).GetSafeNormal(),
					FHitResult(),nullptr,Owner,nullptr);
				break;
			}
			if (!bLand && !bWall) continue;
			// Only the transition into a surface plays a cue. A late tick
			// can simulate many substeps and several projectiles at once.
			if (Life-Age < .10f && (bLand || !Wall.bStartPenetrating))
				Owner->PlayLiquidImpact(Point,bLand,.95f+.025f*((I*3)%5),
					bLand && Seed.DropStart>=0.f ? .76f : 1.f);
			if (!bLand && Wall.GetActor() && Wall.GetActor()->ActorHasTag(TEXT("MirePillar")) &&
				(bRolling || Seed.DropStart < 0.f))
				UGameplayStatics::ApplyDamage(Wall.GetActor(),bRolling ? 6.f : 9.f,nullptr,Owner,nullptr);
			if (!bLand && !bRolling && Seed.DropStart < 0.f && Wall.GetActor() &&
				Wall.GetActor()->ActorHasTag(TEXT("MirePillar")) && Wall.GetComponent())
			{
				// Lose forward momentum against the rock and fall down its
				// near face. Keep this seed's attack ID and remaining lifetime.
				Seed.Pillar = Wall.GetComponent()->Bounds.Origin;
				Seed.Support = Wall.GetActor();
				const FVector Out = (Point - Seed.Pillar).GetSafeNormal2D(UE_SMALL_NUMBER,
					(Root.GetLocation() - Seed.Pillar).GetSafeNormal2D());
				Seed.DropStart = Age;
				Seed.Start = Point + Out * 2.;
				Seed.Velocity = Out * 46. - FVector::UpVector * 68.;
				Seed.Gravity = 1640.;
				continue;
			}
			if (bLand) Seed.Land(Point,Age,Root.GetLocation(),Lane);
			else if (!Seed.Reflect(Wall,Point,Age))
			{
				Seed.ImpactTime = Age;
				break;
			}
			if (auto* Arena = Owner->GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Arena && Arena->Wake)
				Arena->Wake->Splash(Point, bLand ? 66.f : 90.f);
		}
		if (Seed.ImpactTime < 0.f && Life >= Expiry) Seed.ImpactTime = Expiry;
		if (Seed.ImpactTime < 0.f && (Seed.RollStart >= 0.f || Seed.DropStart >= 0.f))
			Seed.Preview(*Owner->GetWorld(),Query,Root.GetLocation(),Lane,Life,Expiry,Cues);

		const float Burst = Seed.ImpactTime >= 0.f ? Life - Seed.ImpactTime : -1.f;
		if (Burst >= MireSeed::BurstSeconds) continue;
		const float At = Seed.ImpactTime >= 0.f ? Seed.ImpactTime : Life;
		MireSeed::FShot& Shot = Shots[I];
		Shot.Position = Root.InverseTransformPosition(Seed.Position(At));
		Shot.Velocity = Root.InverseTransformVector(Seed.VelocityAt(At));
		Shot.Life = Life;
		Shot.Burst = Burst;
		if (Seed.DropStart >= 0.f) Shot.DropAge = At - Seed.DropStart;
		if (Seed.RollStart >= 0.f)
		{
			Shot.SurfaceAge = At - Seed.RollStart;
			Shot.RollDistance = Seed.RollDistance;
		}
	}
	MireSeed::Draw(Mesh, MakeArrayView(Shots, SeedCount));
	LastHead = Head;
	LastPlayer = Current;
	LastTime = Time;
}
