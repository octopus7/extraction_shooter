#include "ArenaSeal.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

void FArenaSeal::Initialize(UWorld* World, EStyle InStyle)
{
	Style = InStyle;
	const bool bRoots = Style == EStyle::Briars;
	// Behind the 12 m wake line, inside the parallel banks of each passage.
	// A single, high query shape prevents a reverse roll between moving pieces.
	AActor* Actor = World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Actor, TEXT("ArenaSeal"), RF_Transient);
	Actor->SetRootComponent(Box);
	Box->SetCanEverAffectNavigation(false);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->CanCharacterStepUpOn = ECB_No;
	Box->InitBoxExtent(FVector(85, bRoots ? 254 : 317, 445));
	Box->SetWorldLocation(FVector(bRoots ? -1410 : -1455, 0, 0));
	Box->RegisterComponent();
	Barrier = Box;

	auto Add = [&](UStaticMesh* Art, FVector Foot, FRotator Rotation, FVector Scale, float Delay, float Travel)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Actor, NAME_None, RF_Transient);
		Mesh->SetupAttachment(Box);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetStaticMesh(Art);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		Pieces.Add({Mesh,Foot,Rotation,Scale,Delay,Travel});
	};
	if (bRoots)
	{
		auto* Briar = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Environment/Tentacle/SM_BriarRoot.SM_BriarRoot"));
		Add(Briar, {-22,-151,-23}, {5,13,13}, {.84,.82,.81}, 0.f, .54f);
		Add(Briar, {-11,158,-19}, {-7,164,19}, {.73,.74,.93}, .09f, .51f);
		Add(Briar, {21,9,-13}, {2,-9,-7}, {.64,.69,.55}, .22f, .52f);
	}
	else
	{
		// Tilt pieces of the stratified roof across one another. The broad
		// fallen slabs are distinct from the upright punchable sea stacks.
		auto* Shelf = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Environment/Mantis/SM_CoveFallA.SM_CoveFallA"));
		auto* Spur = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Environment/Mantis/SM_CoveFallB.SM_CoveFallB"));
		Add(Shelf, {-28,17,-25}, {6,-11,9}, {.94,1.18,1.14}, 0.f, .39f);
		Add(Spur, {-37,-172,-26}, {-9,171,-15}, {1.04,1.23,1.09}, .09f, .39f);
		Add(Shelf, {-10,194,-28}, {9,153,9}, {.89,.98,.98}, .17f, .41f);
		Add(Spur, {30,104,-15}, {-12,-64,14}, {.59,.61,.66}, .25f, .38f);
		Add(Shelf, {47,-89,-13}, {8,39,-13}, {.51,.47,.43}, .32f, .36f);
		Add(Shelf, {68,31,-8}, {1,112,14}, {.26,.33,.31}, .41f, .31f);
	}
}

void FArenaSeal::Reset()
{
	if (auto* Box = Barrier.Get()) Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (const auto& Piece : Pieces)
		if (auto* Mesh = Piece.Mesh.Get()) Mesh->SetVisibility(false);
	Closing = Opening = 0;
}

float FArenaSeal::FrameEntrance(FVector& Subject, float Trigger, float Approach) const
{
	// Keep the complete barrier clear of the quick slots even if the player
	// runs straight through. Release the camera as the last pieces settle.
	const float Near = Started() ? 1.f : 1-FMath::SmoothStep(Trigger,Approach,float(Subject.Size2D()));
	const float Reveal = FMath::SmoothStep(.61f,Lead,Closing);
	const float Hold = Near*(1-Reveal);
	Subject.X = FMath::Lerp(Subject.X,FMath::Min(Subject.X,-1190.)-170.,Hold);
	Subject.Y *= 1.f-.38f*Hold;
	return FMath::Lerp(.22f*Near,1.f,Reveal);
}

float FArenaSeal::Advance(float DeltaSeconds, bool bDefeated, TFunctionRef<void(FVector, float)> Impact)
{
	auto* Box = Barrier.Get();
	// Only the time beyond the entrance beat belongs to the boss. Once
	// crossed, reversing against the barrier cannot cancel this sequence.
	if (!Box || (!bDefeated && Closing >= Lead) || (bDefeated && Opening >= 1.f)) return DeltaSeconds;
	const bool bRoots = Style == EStyle::Briars;
	if (!bDefeated && Closing == 0.f)
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	const float Before = bDefeated ? Opening : Closing;
	if (bDefeated) Opening += DeltaSeconds;
	else Closing += DeltaSeconds;
	for (const auto& Piece : Pieces)
	{
		auto* Mesh = Piece.Mesh.Get();
		if (!Mesh) continue;
		const float Time = Closing-Piece.Delay;
		const float T = FMath::Clamp(Time/Piece.Travel,0.f,1.f);
		const float Delay = .24f - Piece.Delay*.5f;
		const float Release = FMath::SmoothStep(Delay,Delay+.63f,Opening);
		const float Cue = bDefeated ? Delay : Piece.Delay + (bRoots ? .06f : Piece.Travel);
		if (Before < Cue && (bDefeated ? Opening : Closing) >= Cue)
			Impact(Box->GetComponentLocation()+Piece.Foot, (bRoots ? 157.f : 183.f)*float(Piece.Scale.Z));
		Mesh->SetVisibility(T > 0 && Release < 1);
		if (!Mesh->IsVisible()) continue;
		FVector P = Piece.Foot;
		FRotator Rotation = Piece.Rotation;
		FVector Scale = Piece.Scale;
		if (bRoots)
		{
			// Opposing banks curl inward before the low, central knot surfaces.
			const float Rise = FMath::SmoothStep(0.f,.94f,T)*(1-Release);
			const float Bend = (1-Rise) - .17f*FMath::Sin(UE_PI*Rise);
			P.Y *= 1+.35f*Bend;
			P.Z -= (1-Rise)*151;
			Scale.Z *= .39f+.61f*Rise;
			Rotation.Yaw += FMath::Sign(P.Y)*Bend*43;
			Rotation.Pitch += 17*Bend;
		}
		else
		{
			// Stagger heavy impacts and let the smaller chips settle last.
			const float Bounce = FMath::Max(Time-Piece.Travel,0.f);
			const float Settle = FMath::Sin(FMath::Min(Bounce*6.f,1.f)*UE_PI);
			P.Z += (1-T)*(1480+925*T) + 13*Settle + 29*FMath::Sin(Release*UE_PI) - 218*Release*Release;
			P.Y = FMath::Lerp(P.Y,FMath::Sign(P.Y)*422.,Release);
			Rotation.Roll += 39*(1-T) + 5*Settle + FMath::Sign(P.Y)*51*Release;
			Rotation.Yaw -= 26*(1-T);
		}
		Mesh->SetRelativeTransform(FTransform(Rotation,P,Scale));
	}
	if (bDefeated && Opening >= .61f && Before < .61f)
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return bDefeated ? DeltaSeconds : FMath::Max(0.f,Closing-Lead);
}
