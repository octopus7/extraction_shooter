#include "MireVolley.h"

#include "MireSeed.h"
#include "TentacleModel.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "CollisionShape.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace MireVolley
{
	constexpr float LockLead = .15f;
	constexpr float Radius = 22.f;
	constexpr float Step = 1.f / 45.f;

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

void FMireVolley::Begin()
{
	for (FSeed& Seed : Seeds) Seed = {};
	FirstAttackId += SeedCount;
	LastTime = -1.f;
}

void FMireVolley::Reset(UProceduralMeshComponent* Mesh)
{
	Mesh->SetVisibility(false);
	LastTime = -1.f;
}

void FMireVolley::Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player,
	const FTransform& Head, float Time)
{
	using namespace MireVolley;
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
	MireSeed::FShot Shots[SeedCount];
	for (int32 I = 0; I < SeedCount; ++I)
	{
		FSeed& Seed = Seeds[I];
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

		// Analytic flight and bounded chords keep the apex and sweep stable
		// even if an entire volley is advanced in a single frame.
		float Age = FMath::Max(0.f, Previous - Launch);
		while (Seed.ImpactTime < 0.f && Age < Life)
		{
			const float Next = FMath::Min(Age + Step, Life);
			const FVector Start = Seed.Position(Age);
			const FVector End = Seed.Position(Next);
			FHitResult Wall;
			bool bStop = Owner->GetWorld()->SweepSingleByChannel(Wall, Start, End,
				FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Query);
			float Fraction = bStop ? Wall.Time : 1.f;
			if (End.Z <= Water + Radius)
			{
				const float Fall = (Start.Z - Water - Radius) / FMath::Max(Start.Z - End.Z, 1.e-8);
				Fraction = FMath::Clamp(Fall, 0.f, Fraction);
				bStop = true;
			}
			const bool bHit = Character && Contact(Owner, Character,
				Start + Travel * (1 - Blend(Launch + Age)),
				End + Travel * (1 - Blend(Launch + Next)), FirstAttackId + I, Seed.bNearMiss, Fraction);
			if (bStop || bHit) Seed.ImpactTime = FMath::Lerp(Age, Next, Fraction);
			if (bHit) UGameplayStatics::ApplyDamage(Player, 7.f, nullptr, Owner, nullptr);
			Age = Next;
		}

		const float Burst = Seed.ImpactTime >= 0.f ? Life - Seed.ImpactTime : -1.f;
		if (Burst >= MireSeed::BurstSeconds) continue;
		const float At = Seed.ImpactTime >= 0.f ? Seed.ImpactTime : Life;
		MireSeed::FShot& Shot = Shots[I];
		Shot.Position = Root.InverseTransformPosition(Seed.Position(At));
		Shot.Velocity = Root.InverseTransformVector(Seed.Velocity - FVector(0, 0, Seed.Gravity * At));
		Shot.Life = Life;
		Shot.Burst = Burst;
	}
	MireSeed::Draw(Mesh, Shots);
	LastHead = Head;
	LastPlayer = Current;
	LastTime = Time;
}
