#include "Interaction/WallJibSeat.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Vehicle/TunaSweeperATVRiderAnimInstance.h"

namespace
{
	// The pin is 170 cm from the wall hinge. Its 78.5 cm vertical excursion either side
	// of horizontal places the top of the cushion at 48 and 205 cm above the floor.
	constexpr double ArmLength = 170.0;
	constexpr double HalfRise = 78.5;
	double ArmPitch(float Position)
	{
		const double EndAngle = FMath::RadiansToDegrees(FMath::Asin(HalfRise / ArmLength));
		return FMath::Lerp(-EndAngle, EndAngle, FMath::SmoothStep(0.0f, 1.0f, Position));
	}
}

UWallJibSeatMount::UWallJibSeatMount()
{
	InteractionDisplayNameStringKey = TEXT("ui.interaction.sit");
	InteractionDistance = 145.0f;
	SeatAnimClass = UTunaSweeperLiftChairAnimInstance::StaticClass();
	// The lift-chair pose places the pelvis bone at the character origin.
	RiderRelativeTransform.SetLocation(FVector(0, 0, 9));
}

bool UWallJibSeatMount::CanMount(const ATunaSweeperTopDownCharacter* Character) const
{
	const auto* Seat = Cast<AWallJibSeat>(GetOwner());
	if (!Seat || Seat->RideState != EWallJibSeatState::Parked || !Super::CanMount(Character)) return false;
	const auto* Controller = Cast<APlayerController>(Character->GetController());
	if (!Controller || Controller->GetPawn() != Character || Controller->IsMoveInputIgnored() ||
		!Character->GetCharacterMovement()->IsMovingOnGround()) return false;
	if (const auto* PC = Cast<ATunaSweeperPlayerController>(Controller); PC && PC->IsHopperShotActive()) return false;

	const FVector SeatLocation = GetComponentLocation();
	const double FeetZ = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FMath::Abs(FeetZ - Seat->GetActorLocation().Z) > 45.0) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WallJibBoarding), false, Character);
	Params.AddIgnoredActor(Seat);
	return !GetWorld()->LineTraceTestByChannel(Character->GetActorLocation(), SeatLocation, ECC_Pawn, Params)
		&& Seat->IsRidePathClear(Character, 0.0f, 1.0f);
}

bool UWallJibSeatMount::TryDismount()
{
	auto* Seat = Cast<AWallJibSeat>(GetOwner());
	if (!Seat || !IsDismountHintVisible()) return false;
	Seat->RideState = EWallJibSeatState::Lowering;
	return true;
}

bool UWallJibSeatMount::IsDismountHintVisible() const
{
	const auto* Seat = Cast<AWallJibSeat>(GetOwner());
	return Seat && GetRider() && Seat->RideState == EWallJibSeatState::Raised;
}

bool UWallJibSeatMount::FindDismountLocation(FVector& OutLocation) const
{
	const auto* Seat = Cast<AWallJibSeat>(GetOwner());
	if (!Seat) return false;
	const FVector Origin = Seat->SeatLocationAt(0.0f);
	FVector SideOffset = Seat->GroundExit->GetComponentLocation() - Origin;
	SideOffset.Z = 0;
	return FindDismountNear(Origin, SideOffset, OutLocation);
}

AWallJibSeat::AWallJibSeat()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	WallMountMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Environment/TutorialResearchFacility/Meshes/SM_TRF_CommanderJibWallMount.SM_TRF_CommanderJibWallMount")));
	ArmMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Environment/TutorialResearchFacility/Meshes/SM_TRF_CommanderJibArm.SM_TRF_CommanderJibArm")));
	ChairMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Environment/TutorialResearchFacility/Meshes/SM_TRF_CommanderJibSeat.SM_TRF_CommanderJibSeat")));

	WallMount = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WallMount"));
	SetRootComponent(WallMount);
	WallMount->SetMobility(EComponentMobility::Static);
	WallMount->SetCollisionProfileName(TEXT("BlockAll"));
	ArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmPivot"));
	ArmPivot->SetupAttachment(WallMount);
	ArmPivot->SetRelativeLocation(FVector(40, 0, 108.5));
	JibArm = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JibArm"));
	JibArm->SetupAttachment(ArmPivot);
	SeatPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SeatPivot"));
	SeatPivot->SetupAttachment(ArmPivot);
	SeatPivot->SetRelativeLocation(FVector(ArmLength, 0, 0));
	Chair = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chair"));
	Chair->SetupAttachment(SeatPivot);
	for (UStaticMeshComponent* MovingMesh : {JibArm.Get(), Chair.Get()})
	{
		MovingMesh->SetMobility(EComponentMobility::Movable);
		MovingMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		MovingMesh->SetCanEverAffectNavigation(false);
	}
	SeatSurface = CreateDefaultSubobject<UWallJibSeatMount>(TEXT("SeatSurface"));
	SeatSurface->SetupAttachment(SeatPivot);
	SeatSurface->SetRelativeLocation(FVector(32, 0, 18));
	GroundExit = CreateDefaultSubobject<USceneComponent>(TEXT("GroundExit"));
	GroundExit->SetupAttachment(WallMount);
	const double ParkedReach = FMath::Sqrt(ArmLength * ArmLength - HalfRise * HalfRise);
	GroundExit->SetRelativeLocation(FVector(40 + ParkedReach + 32, 110, 0));
	SetTravelPosition(0.0f);
}

void AWallJibSeat::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	WallMount->SetStaticMesh(WallMountMesh.LoadSynchronous());
	JibArm->SetStaticMesh(ArmMesh.LoadSynchronous());
	Chair->SetStaticMesh(ChairMesh.LoadSynchronous());
	SetTravelPosition(TravelPosition);
}

void AWallJibSeat::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	SeatSurface->OnMounted.AddDynamic(this, &AWallJibSeat::OnBoarded);
	SeatSurface->OnDismounted.AddDynamic(this, &AWallJibSeat::OnReleased);
}

void AWallJibSeat::SetTravelPosition(float Position)
{
	TravelPosition = Position;
	const double Pitch = ArmPitch(Position);
	ArmPivot->SetRelativeRotation(FRotator(Pitch, 0, 0));
	SeatPivot->SetRelativeRotation(FRotator(-Pitch, 0, 0));
}

FVector AWallJibSeat::SeatLocationAt(float Position) const
{
	const FRotator ArmRotation(ArmPitch(Position), 0, 0);
	const FVector LocalEnd = ArmPivot->GetRelativeLocation() + ArmRotation.RotateVector(SeatPivot->GetRelativeLocation());
	return GetActorTransform().TransformPosition(LocalEnd + SeatSurface->GetRelativeLocation());
}

bool AWallJibSeat::IsRidePathClear(const ATunaSweeperTopDownCharacter* Character, float From, float To) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WallJibSwing), false, this);
	Params.AddIgnoredActor(Character);
	// The standing capsule reaches through the floor at boarding height. Sweep the seated
	// body instead, leaving clearance beneath its feet while covering the head and shoulders.
	const FVector BodyOffset = GetActorForwardVector() * 8.0 + FVector::UpVector * 24.0;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Character->GetCapsuleComponent()->GetScaledCapsuleRadius(), 63.0f);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(To - From) * 8.0f));
	FVector Start = SeatLocationAt(From) + BodyOffset;
	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		const FVector End = SeatLocationAt(FMath::Lerp(From, To, float(Step) / Steps)) + BodyOffset;
		if (GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Pawn, Shape, Params)) return false;
		Start = End;
	}
	return true;
}

void AWallJibSeat::OnBoarded(ATunaSweeperTopDownCharacter* Character)
{
	BoardingController = Character->GetController();
	Character->StopJumping();
	Character->ConsumeMovementInputVector();
	RideState = EWallJibSeatState::Raising;
	SetActorTickEnabled(true);
}

void AWallJibSeat::OnReleased(ATunaSweeperTopDownCharacter* Character)
{
	Park();
}

void AWallJibSeat::Park()
{
	BoardingController.Reset();
	RideState = EWallJibSeatState::Parked;
	RetryExitSeconds = 0.0f;
	SetTravelPosition(0.0f);
	SetActorTickEnabled(false);
}

void AWallJibSeat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (RideState == EWallJibSeatState::Parked) return;
	const auto* Character = SeatSurface->GetRider();
	if (!Character || !BoardingController.IsValid() || BoardingController->GetPawn() != Character ||
		Character->IsDead() || Character->GetRootComponent()->GetAttachParent() != SeatSurface)
	{
		SeatSurface->ReleaseRiderForEndPlay();
		Park();
		return;
	}
	if (RideState == EWallJibSeatState::Raised) return;
	const bool bRaising = RideState == EWallJibSeatState::Raising;
	const float Step = FMath::Max(DeltaSeconds, 0.0f) / FMath::Max(TravelSeconds, 0.1f);
	const float Next = FMath::Clamp(TravelPosition + (bRaising ? Step : -Step), 0.0f, 1.0f);
	if (Next != TravelPosition)
	{
		if (!IsRidePathClear(Character, TravelPosition, Next))
		{
			// Return after an interrupted ascent. During descent wait for the way to clear.
			RideState = EWallJibSeatState::Lowering;
			return;
		}
		SetTravelPosition(Next);
	}
	if (bRaising && Next >= 1.0f) RideState = EWallJibSeatState::Raised;
	if (!bRaising && Next <= 0.0f)
	{
		RetryExitSeconds -= DeltaSeconds;
		if (RetryExitSeconds <= 0.0f && !SeatSurface->UTunaSweeperVehicleMountComponent::TryDismount())
			RetryExitSeconds = 0.2f;
	}
}

void AWallJibSeat::EndPlay(const EEndPlayReason::Type Reason)
{
	if (SeatSurface->GetRider()) SeatSurface->ReleaseRiderForEndPlay();
	Super::EndPlay(Reason);
}
