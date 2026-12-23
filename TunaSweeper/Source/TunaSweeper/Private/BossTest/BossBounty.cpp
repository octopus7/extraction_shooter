#include "BossTest/BossBounty.h"

#include "BossTest/TentacleArena.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Subsystem/TunaSweeperToastSubsystem.h"
#include "BountyGlints.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "MireWake.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Sound/SoundBase.h"
#include "TunaSweeperCollisionChannels.h"

namespace BossBounty
{
	constexpr float Flight = .96f;
	const FVector Pin(63,0,84);
}

ABossBounty::ABossBounty()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Base")));
	Case = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Coffer"));
	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
	for (auto* Mesh : {Case.Get(), Lid.Get()})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
	}
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("CofferBounds"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->SetGenerateOverlapEvents(false);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
	Blocker->SetCollisionResponseToChannel(TunaSweeperCollisionChannels::Projectile,ECR_Block);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->CanCharacterStepUpOn = ECB_No;
	Blocker->InitBoxExtent(FVector(66,104,72));
	Blocker->SetRelativeLocation(FVector(0,0,71));
	SetActorHiddenInGame(true);
}

void ABossBounty::BeginPlay()
{
	Super::BeginPlay();
	Case->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Environment/BossBounty/SM_BountyCoffer.SM_BountyCoffer")));
	Lid->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Environment/BossBounty/SM_BountyLid.SM_BountyLid")));
	LandSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Environment/BossBounty/SW_BountyLand.SW_BountyLand"));
	OpenSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Environment/BossBounty/SW_BountyOpen.SW_BountyOpen"));
	Glints = MakeShared<FBountyGlints>();
	Glints->Initialize(this);

	if (GetWorld()->GetAuthGameMode<ATideCaveGameMode>())
	{
		auto* Claim = NewObject<UTunaSweeperInteractableComponent>(this, TEXT("Figurine"));
		Claim->SetupAttachment(RootComponent);
		Claim->SetRelativeLocation(FVector(0, 0, 135));
		Claim->SetInteractionTypeDisplayNameAndStringKey(ETunaSweeperInteractionType::TideCaveBounty,
			FText::GetEmpty(), TEXT("ui.tide_cave.claim"));
		Claim->RegisterComponent();
		return;
	}

	// Test arenas have no inventory reward or marker.
	auto* Controls = NewObject<UEnhancedInputComponent>(this, TEXT("BountyInput"));
	Controls->RegisterComponent();
	InputComponent = Controls;
	if (UInputAction* Interact = LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Interact.IA_Interact")))
		Controls->BindAction(Interact, ETriggerEvent::Started, this, &ABossBounty::TryOpen);
}

void ABossBounty::ResetDrop()
{
	DisableInput(GetWorld()->GetFirstPlayerController());
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lid->SetRelativeTransform(FTransform::Identity);
	OpeningTime = -1.f;
	bActive = false;
}

void ABossBounty::Drop(FVector Body, bool bSwamp)
{
	if (bActive) return;
	bActive = true;
	bInSwamp = bSwamp;
	// Clear the tentacle spread and the rocks. In the cove use the patch
	// of dry shelf opposite the collapsed fist, away from the fanned tail.
	Landing = bSwamp ? FVector(718,422,1) : FVector(552,Body.Y > 0 ? -495 : 495,0);
	Time = -BossBounty::Flight - (bSwamp ? 1.68f : 1.54f);
	SetActorLocation(Landing);
	SetActorTickEnabled(true);
}

bool ABossBounty::InReach(const APawn* Pawn) const
{
	if (!Pawn) return false;
	const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const FVector ToEdge = Local - Local.BoundToBox(FVector(-68,-102,0),FVector(68,102,145));
	return ToEdge.SizeSquared() <= FMath::Square(124.);
}

void ABossBounty::TryOpen()
{
	const auto* PC = Cast<ATunaSweeperPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!IsReady() || !PC || PC->IsInventoryUiOpen() || !InReach(PC->GetPawn())) return;
	Open();
}

bool ABossBounty::ClaimFigurine(APawn* Pawn)
{
	const auto* Arena = GetWorld()->GetAuthGameMode<ATideCaveGameMode>();
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Pawn);
	if (!IsReady() || !Arena || Arena->Bounty != this || !IsValid(Arena->Boss) || !Arena->Boss->IsDefeated() ||
		!Game || Game->IsCombatTestSession() || !IsValid(Character) || Character->IsDead() ||
		!Character->IsLocallyControlled() || !InReach(Character)) return false;

	constexpr int32 OctopusFigurine = 6036;
	auto* Toast = Game->GetSubsystem<UTunaSweeperToastSubsystem>();
	// Reserve this opening before the inventory delegates run. A full bag leaves it claimable.
	OpeningTime = 0.f;
	if (!Game->AddItemToFirstAvailableInventorySlot(OctopusFigurine, 1))
	{
		OpeningTime = -1.f;
		if (Toast) Toast->ShowLocalizedToast(TEXT("ui.tide_cave.full"), FText::GetEmpty());
		return false;
	}
	Open();
	if (Toast) Toast->ShowItemRewardToast(OctopusFigurine, 1);
	return true;
}

void ABossBounty::Open()
{
	OpeningTime = 0.f;
	if (auto* Arena = GetWorld()->GetAuthGameMode<ATentacleArenaMode>()) Arena->PlayReward();
	UGameplayStatics::PlaySoundAtLocation(this,OpenSound,Landing,.72f);
}

void ABossBounty::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive) return;
	const float Before = Time;
	Time += DeltaSeconds;
	if (Time < -BossBounty::Flight) return;
	if (IsHidden()) SetActorHiddenInGame(false);
	const float Fall = FMath::Clamp(-Time / BossBounty::Flight,0.f,1.f);
	const float Land = FMath::Clamp(Time,0.f,.37f);
	// Accelerate during the drop, rebound once on the feet, then rock to rest.
	const float Height = 1090.f*Fall*(2.f-Fall) + 35.f*FMath::Sin(UE_PI*Land/.37f)*(1.f-Land/.37f);
	const float Rock = FMath::Sin(2.f*UE_PI*Land/.37f)*(1.f-Land/.37f);
	SetActorLocationAndRotation(Landing + FVector(0,0,Height),
		FRotator(11*Fall-6*Rock, 36*Fall, -13*Fall+5*Rock));
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (Before < 0.f && Time >= 0.f)
	{
		UGameplayStatics::PlaySoundAtLocation(this,LandSound,Landing,.82f);
		if (bInSwamp)
		{
			if (auto* Arena = GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Arena && Arena->Wake)
				Arena->Wake->Splash(Landing,239.f);
		}
	}
	if (Before < .37f && Time >= .37f && InputComponent) EnableInput(PC);
	if (Time >= .37f && Blocker->GetCollisionEnabled() == ECollisionEnabled::NoCollision && PC && PC->GetPawn())
	{
		// Never enable a blocker inside a character who ran under the drop.
		const FVector Offset = (PC->GetPawn()->GetActorLocation()-Landing).GetAbs();
		if (Offset.X > 114 || Offset.Y > 152)
			Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	if (OpeningTime >= 0.f)
	{
		OpeningTime += DeltaSeconds;
		// The catch clicks free first. Both meshes share the base pivot,
		// so rotate and translate the lid about its actual pair of hinges.
		const float Lift = FMath::SmoothStep(.10f,.54f,OpeningTime);
		const float Stop = FMath::SmoothStep(.54f,.72f,OpeningTime);
		const FQuat Q(FVector::RightVector,FMath::DegreesToRadians(109.f*Lift-4.f*Stop));
		Lid->SetRelativeTransform(FTransform(Q,BossBounty::Pin-Q.RotateVector(BossBounty::Pin)));
	}
	Glints->Tick(Time,OpeningTime);
}

void ABossBounty::Frame(const FVector& Player, FVector& Focus, float& Distance, FRotator& View) const
{
	if (!bActive) return;
	// Hold the finishing blow first. Frame both the runner and the far side
	// during the fall, then ease down to the hinge as the player arrives.
	const float Range = FVector::Dist2D(Player,Landing);
	const float Pan = FMath::SmoothStep(-1.86f,-.24f,Time);
	const float Approach = (1.f-FMath::SmoothStep(194.f,850.f,Range))*FMath::SmoothStep(.46f,1.4f,Time);
	const float Close = OpeningTime < 0.f ? 0.f : FMath::SmoothStep(0.f,.68f,OpeningTime);
	const float FrameWeight = 1.f-FMath::SmoothStep(2070.f,2900.f,Range);
	const float Zoom = FMath::Max(Approach,Close);
	const FVector Aim = FMath::Lerp(Player+FVector(55,0,-21),
		FMath::Lerp(Player,Landing+FVector(0,0,135),.5+.13*Zoom),FrameWeight);
	const float TwoShot = FMath::Max(1350.f,834.f+Range*1.18f);
	const float Dolly = FMath::Lerp(1390.f,FMath::Lerp(TwoShot,812.f-113.f*Close,Approach),FrameWeight);
	// Make the airborne part of the descent readable above the carcass,
	// with a little extra headroom until the chest has settled.
	const float Sky = FrameWeight * FMath::SmoothStep(-1.5f,-.76f,Time) * (1.f-FMath::SmoothStep(0.f,.78f,Time));
	Focus = FMath::Lerp(Focus,Aim+FVector(71,0,112)*Sky,Pan);
	Distance = FMath::Lerp(Distance,Dolly+77.f*Sky,Pan);
	View.Pitch = FMath::Lerp(View.Pitch,-56.-6.*FMath::SmoothStep(-.95f,-.24f,Time)*(1-Zoom),Pan);
	if (Time >= 0.f && Time < .33f)
		View.Pitch += .64f*FMath::Sin(65*Time)*FMath::Square(1.f-Time/.33f);
}
