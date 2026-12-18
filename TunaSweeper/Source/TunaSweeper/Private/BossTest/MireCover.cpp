#include "MireCover.h"

#include "MireWake.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace MireCover
{
	constexpr float SinkSeconds = .36f;
	constexpr float WarnSeconds = .72f;
	constexpr float KnockSeconds = .145f;
	constexpr float SecondContact = .105f;

	// Two short slips against the bed, each followed by a hard stop.
	// Never rock back past the resting face, even on a low frame rate.
	float Knock(float Time)
	{
		return .66f*FMath::Clamp((.058f-Time)/.024f,0.f,1.f)
			+ .34f*FMath::Clamp((SecondContact-Time)/.021f,0.f,1.f);
	}
}

void FMireCover::Initialize(UWorld* World)
{
	TArray<UStaticMeshComponent*> Art;
	auto* Dust = LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/Effects/SmallBursts/NS_SB_Dust.NS_SB_Dust"));
	TArray<AActor*> Shapes;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		auto* Mesh = It->GetStaticMeshComponent();
		if (It->ActorHasTag(TEXT("MirePillar"))) Shapes.Add(*It);
		else if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("SM_WardenPillar")))
			Art.Add(Mesh);
	}
	for (auto* Shape : Shapes)
	{
		auto** Stone = Art.FindByPredicate([Shape](const UStaticMeshComponent* Mesh)
		{
			return FVector::DistSquared2D(Mesh->GetComponentLocation(),Shape->GetActorLocation()) < 4.;
		});
		if (!ensure(Stone)) continue;
		Shape->SetCanBeDamaged(true);
		(*Stone)->SetMobility(EComponentMobility::Movable);
		// Include clearance for the crown tipping as it falls through the water.
		const auto& Bounds = (*Stone)->Bounds;
		const float SinkDepth = Bounds.Origin.Z + Bounds.BoxExtent.Z + .35*Bounds.BoxExtent.Size2D() + 8.;
		FRock& Rock = Rocks.Add_GetRef({Shape,*Stone,(*Stone)->GetComponentTransform(),SinkDepth});
		if (FApp::CanEverRender()) Rock.BuildCracks();
		if (Dust && FApp::CanEverRender())
		{
			// One short, reusable burst per stone. The normal ambient cloud
			// hangs too long over the next attack, so run only this burst faster.
			Rock.Dust = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World,Dust,Rock.Rest.GetLocation(),
				FRotator::ZeroRotator,FVector(1.48),false,false,ENCPoolMethod::None,false);
			if (auto* Puff = Rock.Dust.Get())
			{
				Puff->SetForceSolo(true);
				Puff->SetCustomTimeDilation(2.65f);
			}
		}
	}

	Shards.InitializeRocks(World);
	StoneSound.Reset(LoadObject<USoundBase>(nullptr,TEXT("/Game/Audio/Imported/SW_Stone_A_Hit.SW_Stone_A_Hit")));
}

void FMireCover::Restore(FRock& Rock)
{
	Rock.Health = MaxHealth;
	Rock.ShowWear();
	Rock.SinceBreak = Rock.KnockLeft = Rock.KnockStrength = 0.f;
	if (auto* Art = Rock.Stone.Get())
	{
		Art->SetWorldTransform(Rock.Rest);
		Art->SetVisibility(true);
	}
	if (auto* Shape = Rock.Blocker.Get()) Shape->SetActorEnableCollision(true);
	++Revision;
}

void FMireCover::Reset()
{
	for (auto& Rock : Rocks)
	{
		Restore(Rock);
		if (auto* Puff = Rock.Dust.Get()) Puff->DeactivateImmediate();
	}
	Shards.Reset();
}

void FMireCover::StrikeArea(const FVector& Point, float Range, float Amount, FMireWake& Wake)
{
	float Water = 1.f;
	for (auto& Rock : Rocks)
	{
		const FVector Center = Rock.Rest.GetLocation();
		const float Distance = FVector::Dist2D(Center,Point);
		if (Rock.Health<=0 || Distance>Range+Radius) continue;
		// A direct hit on the crown throws dust above it and a smaller
		// skirt of water around its base. A grazing strike can do both.
		Water = FMath::Min(Water,.26f+.74f*FMath::SmoothStep(Radius,Radius+Range*.83f,Distance));
		if (auto* Puff = Rock.Dust.Get())
		{
			// The arm travels out of the nest. If it reaches past a pillar,
			// the wrist strikes the top first, on the side facing the boss.
			const FVector Inward = -Center.GetSafeNormal2D();
			const FVector Out = (Point-Center).GetSafeNormal2D(UE_SMALL_NUMBER,Inward);
			const float AcrossTop = FMath::SmoothStep(-.17f,.85f,float(Out | -Inward));
			FVector Contact = Center + FMath::Lerp(Out*FMath::Min(Distance,Radius*.79f),Inward*31.,AcrossTop);
			Contact.Z = FMath::Lerp(184.f,223.f,AcrossTop);
			Puff->SetWorldLocation(Contact);
			Puff->Activate(true);
		}
		Damage(Rock.Blocker.Get(),Amount,Wake,Point);
	}
	Wake.Strike(Point,Range,Water);
}

void FMireCover::Damage(AActor* Blocker, float Amount, FMireWake& Wake, const FVector& Source)
{
	if (!Blocker || Amount <= 0 || !FMath::IsFinite(Amount)) return;
	FRock* Rock = Rocks.FindByPredicate([Blocker](const FRock& R){ return R.Blocker.Get()==Blocker; });
	if (!Rock || Rock->Health <= 0) return;
	Rock->Health = FMath::Max(0.f,Rock->Health-Amount);
	Rock->ShowWear();
	const bool bBroken = Rock->Health <= 0.f;
	const FVector Point = Rock->Rest.GetLocation();
	if (bBroken || Rock->KnockLeft <= 0.f)
	{
		const FVector Push = (Point-Source).GetSafeNormal2D(UE_SMALL_NUMBER,Point.GetSafeNormal2D());
		Rock->Hinge = FVector::UpVector ^ Push;
		Rock->KnockLeft = bBroken ? 0.f : MireCover::KnockSeconds;
		Rock->KnockStrength = FMath::Clamp(Amount/30.f,.46f,1.f);
		if (!bBroken) SetHeight(*Rock,1.f);
		Shards.Shatter(Point,bBroken);
		UGameplayStatics::PlaySoundAtLocation(Blocker,StoneSound.Get(),Point,bBroken ? .89f : .30f,bBroken ? .57f : .92f);
	}
	if (!bBroken) return;
	Blocker->SetActorEnableCollision(false);
	++Revision;
	Rock->SinceBreak = 0.f;
	Wake.Splash(Point,213.f);
}

void FMireCover::SetHeight(const FRock& Rock, float Height) const
{
	auto* Art = Rock.Stone.Get();
	if (!Art) return;
	// Rigid stone throughout. Damage seats it deeper, never squashes it.
	const float Wear = Rock.SinceBreak >= RegrowAfter ? 0.f : 1.f-Rock.Health/MaxHealth;
	const float Kick = Rock.KnockStrength*MireCover::Knock(MireCover::KnockSeconds-Rock.KnockLeft);
	const float Fall = 1.f-Height;
	FTransform Pose = Rock.Rest;
	Pose.AddToTranslation((Rock.Hinge ^ FVector::UpVector)*(Kick*3.5f)
		- FVector::UpVector*(Fall*Rock.SinkDepth + Wear*8.f + Kick*1.6f));
	Pose.SetRotation(FQuat(Rock.Hinge,Fall*.32f+Kick*.041f)*Rock.Rest.GetRotation());
	Art->SetWorldTransform(Pose);
	Art->SetVisibility(Height > .001f);
}

void FMireCover::Advance(float DeltaSeconds, const APawn& Player, FMireWake& Wake)
{
	const auto* Capsule = Cast<UCapsuleComponent>(Player.GetRootComponent());
	const float Exclusion = Radius + (Capsule ? Capsule->GetScaledCapsuleRadius() : 45.f) + 12.f;
	for (auto& Rock : Rocks)
	{
		if (Rock.Health > 0)
		{
			if (Rock.KnockLeft <= 0.f) continue;
			constexpr float Contact = MireCover::KnockSeconds-MireCover::SecondContact;
			const float Before = Rock.KnockLeft;
			Rock.KnockLeft = FMath::Max(0.f,Before-DeltaSeconds);
			if (Before > Contact && Rock.KnockLeft <= Contact && Rock.KnockStrength > .6f)
				UGameplayStatics::PlaySoundAtLocation(&Player,StoneSound.Get(),Rock.Rest.GetLocation(),.18f,.72f);
			SetHeight(Rock,1.f);
			continue;
		}

		const FVector Point = Rock.Rest.GetLocation();
		const float Before = Rock.SinceBreak;
		Rock.SinceBreak += DeltaSeconds;
		if (Before < MireCover::SinkSeconds)
			SetHeight(Rock,1.f-FMath::Square(FMath::Min(1.f,Rock.SinceBreak/MireCover::SinkSeconds)));

		// If someone runs over the spring, ease the stone down again and
		// replay the warning after they leave. Never spawn a blocker on a pawn.
		constexpr float Warn = RegrowAfter-MireCover::WarnSeconds;
		if (Rock.SinceBreak < Warn) continue;
		if (FVector::DistSquared2D(Player.GetActorLocation(),Point) <= FMath::Square(Exclusion))
		{
			Rock.SinceBreak = FMath::Max(Warn-.05f,Before-DeltaSeconds*3.f);
			if (Before > RegrowAfter) SetHeight(Rock,FMath::SmoothStep(RegrowAfter,RegrowAfter+RiseSeconds,Rock.SinceBreak));
			continue;
		}
		if (Before < Warn) Wake.Ripple(Point,172.f);
		if (Rock.SinceBreak < RegrowAfter) continue;
		if (Before < RegrowAfter) Wake.Splash(Point,168.f);
		if (Rock.SinceBreak >= RegrowAfter+RiseSeconds)
		{
			Restore(Rock);
			Wake.Ripple(Point,155.f);
		}
		else SetHeight(Rock,FMath::SmoothStep(RegrowAfter,RegrowAfter+RiseSeconds,Rock.SinceBreak));
	}
	Shards.Advance(DeltaSeconds,Wake);
}
