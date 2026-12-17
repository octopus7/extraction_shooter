#include "Player/TunaSweeperPlayerController.h"

#include "AI/Hopper/HopperArmModule.h"
#include "AI/Hopper/HopperEnemyCharacter.h"
#include "AI/Hopper/HopperPresentationComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Retreat/RetreatBuilder.h"
#include "Retreat/RetreatSubsystem.h"
#include "Scenario/TrailerGameMode.h"
#include "UI/TunaSweeperGameHudWidget.h"

namespace
{
	constexpr float StickNeutral = .12f;
	constexpr float ReturnBlend = .45f;
	float EjectionBlendIn(const UHopperPresentationComponent* Presentation)
	{
		const float ReadyTime = Presentation->GetEjectionPullStartTime();
		return ReadyTime > 0.f ? ReadyTime : .48f;
	}
}

void ATunaSweeperPlayerController::ProcessPlayerInput(float DeltaTime, bool bGamePaused)
{
	if (GetWorld() && GetWorld()->GetAuthGameMode<ATrailerGameMode>()) return;
	RefreshVRTrainingInput();
	Super::ProcessPlayerInput(DeltaTime, bGamePaused);
	if (VRTrainingPrompt.IsCombatPractice()) RefreshVRTrainingInput();
}

bool ATunaSweeperPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (GetWorld() && GetWorld()->GetAuthGameMode<ATrailerGameMode>()) return true;
	if (auto* Retreat = UWorld::GetSubsystem<URetreatSubsystem>(GetWorld()))
	{
		if (auto* Builder = Retreat->GetBuilder(); IsValid(Builder) && Builder->HandleKey(this, Params)) return true;
	}
	const FKey& Key = Params.Key;
	const bool bWasHeld = PhysicalKeysDown.Contains(Key);
	const bool bAnalog = Key.IsAnalog();
	// Mouse deltas and wheel pulses have no held state. Gamepad axes return to neutral.
	if (!bAnalog || Key.IsGamepadKey())
	{
		const bool bReleased = bAnalog ? FMath::Abs(Params.AmountDepressed) <= StickNeutral : Params.Event == IE_Released;
		const bool bPressed = bAnalog || Params.Event == IE_Pressed || Params.Event == IE_DoubleClick || Params.Event == IE_Repeat;
		const bool bAwaitingRelease = HopperKeysAwaitingRelease.Contains(Key);
		if (bReleased)
		{
			PhysicalKeysDown.Remove(Key);
			HopperKeysAwaitingRelease.Remove(Key);
		}
		else if (bPressed)
		{
			// A fresh OS press after a focus loss may be the first event after an unobserved release.
			if (!IsHopperShotActive() && !bAnalog && Params.Event == IE_Pressed && !PhysicalKeysDown.Contains(Key))
				HopperKeysAwaitingRelease.Remove(Key);
			PhysicalKeysDown.Add(Key);
			if (IsHopperShotActive()) HopperKeysAwaitingRelease.Add(Key);
		}
		if (bAwaitingRelease && (bReleased || HopperKeysAwaitingRelease.Contains(Key))) return true;
	}
	return IsHopperShotActive() || FilterVRTrainingKey(Params, bWasHeld) || Super::InputKey(Params);
}

void ATunaSweeperPlayerController::FlushPressedKeys()
{
	if (auto* Retreat = UWorld::GetSubsystem<URetreatSubsystem>(GetWorld()))
	{
		if (auto* Builder = Retreat->GetBuilder(); IsValid(Builder)) Builder->ResetInput();
	}
	PhysicalKeysDown.Reset();
	VRTrainingKeysAwaitingRelease.Reset();
	Super::FlushPressedKeys();
}

bool ATunaSweeperPlayerController::IsViewingHopper(const AActor* Actor) const
{
	return IsHopperShotActive() && Actor && HopperSubject.Get() == Actor;
}

bool ATunaSweeperPlayerController::StartHopperShot(ATunaSweeperHopperEnemyCharacter* Hopper, bool bEjection, float Duration)
{
	auto* PlayerPawn = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	if (!IsLocalPlayerController() || !PlayerCameraManager || !PlayerPawn || PlayerPawn->IsDead() || !IsValid(Hopper)
		|| !Hopper->GetPresentation()->GetBodyRoot() || !Hopper->GetPresentation()->GetPilotMesh()
		|| IsDialogueSequenceActive() || IsInventoryUiOpen() || IsPauseMenuOpen() || IsHousingModeOpen()) return false;
	if (IsHopperShotActive() && (!IsViewingHopper(Hopper) || !bEjection || bHopperEjection)) return false;

	const bool bFirstShot = !IsHopperShotActive();
	InterruptedBoardingView.Reset();
	if (!bFirstShot && !bHopperReturning)
	{
		InterruptedBoardingView = HopperCamera->GetActorTransform();
		InterruptedBoardingFOV = HopperCamera->GetCameraComponent()->FieldOfView;
	}
	if (bFirstShot)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.ObjectFlags = RF_Transient;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HopperCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Spawn);
		if (!HopperCamera) return false;
		HopperCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		HopperCamera->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
		HopperCamera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = .1f;
		HopperReturnView = GetViewTarget();
		HopperSubject = Hopper;
		HopperCameraSide = FVector::DotProduct(PlayerCameraManager->GetCameraLocation() - Hopper->GetActorLocation(),
			Hopper->GetActorRightVector()) >= 0.f ? 1.f : -1.f;
		HopperKeysAwaitingRelease.Append(PhysicalKeysDown);
		if (GameHudWidget)
		{
			HopperPreviousHudVisibility = GameHudWidget->GetVisibility();
			GameHudWidget->SetVisibility(ESlateVisibility::Hidden);
		}
		bHopperPreviousCursor = bShowMouseCursor;
		bShowMouseCursor = false;
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
		StopMovement();
		CancelPawnGameplayActions();
		PlayerPawn->StopJumping();
		PlayerPawn->ConsumeMovementInputVector();
		Super::FlushPressedKeys();
	}
	bHopperEjection = bEjection;
	bHopperReturning = false;
	HopperShotTime = 0.f;
	// Measure the flight hold from actual launch, including a late physics release on a long frame.
	HopperShotDuration = bEjection ? Duration - Hopper->GetPresentation()->GetEjectionLaunchTime() : Duration;
	FrameHopperShot();
	SetViewTargetWithBlend(HopperCamera, bEjection ? EjectionBlendIn(Hopper->GetPresentation()) : 0.f, VTBlend_Cubic, 0.f, true);
	return true;
}

void ATunaSweeperPlayerController::FrameHopperShot()
{
	const auto* Hopper = HopperSubject.Get();
	const auto* Stage = Hopper->GetPresentation();
	const FVector Ground = Stage->GetBodyRoot()->GetComponentLocation();
	const FVector Forward = Stage->GetBodyRoot()->GetForwardVector().GetSafeNormal2D();
	const FVector Side = Stage->GetBodyRoot()->GetRightVector().GetSafeNormal2D() * HopperCameraSide;
	const FVector Pilot = Stage->GetPilotMesh()->GetComponentLocation();
	FVector Aim;
	FVector Offset;
	float FieldOfView;
	if (bHopperEjection)
	{
		const float TripTime = Stage->GetEjectionPullTriggerTime();
		const FVector Right = Stage->GetBodyRoot()->GetRightVector().GetSafeNormal2D();
		const FVector EjectionSide = TripTime > 0.f ? -Right : Side;
		const float FlightTime = HopperShotTime - Stage->GetEjectionLaunchTime();
		const float Follow = FMath::SmoothStep(0.f, TripTime > 0.f ? .42f : .22f, FlightTime);
		Aim = FMath::Lerp(Ground + Forward * 23.f + FVector::UpVector * 158.f, Pilot + FVector::UpVector * 32.f, Follow);
		Offset = Forward * 302.f + EjectionSide * 239.f + FVector::UpVector * FMath::Lerp(159.f, 125.f, Follow);
		FieldOfView = FMath::Lerp(52.f, 56.f, Follow);
		if (TripTime > 0.f)
		{
			// See the head turn first, then hold on the glove side of the seat through contact.
			const float ReactionStart = Stage->GetEjectionPullStartTime();
			const float TimeToTrip = TripTime - ReactionStart;
			const float Reach = FMath::SmoothStep(TimeToTrip * .26f, TimeToTrip * .64f, HopperShotTime - ReactionStart);
			const float Reveal = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((HopperShotTime - TripTime) / .30f, 0.f, 1.f), 2.f);
			const FVector CloseAim = Pilot + Forward - Right * 5.f + FVector::UpVector * FMath::Lerp(39.f, 33.f, Reach);
			const FVector CloseEye = Pilot + Forward * FMath::Lerp(96.f, 60.f, Reach)
				- Right * FMath::Lerp(155.f, 102.f, Reach) + FVector::UpVector * FMath::Lerp(94.f, 70.f, Reach);
			Aim = FMath::Lerp(CloseAim, Aim, Reveal);
			Offset = FMath::Lerp(CloseEye - CloseAim, Offset, Reveal);
			FieldOfView = FMath::Lerp(FMath::Lerp(48.f, 44.f, Reach), FieldOfView, Reveal);
		}
	}
	else
	{
		// Frame the open treads perpendicular to the climb, then settle on the cockpit as the rabbit turns.
		const float SeatedTime = Stage->GetBoardingClimbEndTime(Hopper->BoardingSeconds);
		const float ClimbStart = SeatedTime - Hopper->BoardingSeconds;
		const float LadderView = ClimbStart > 0.f ? FMath::SmoothStep(.35f, ClimbStart, HopperShotTime) : 0.f;
		const float CloseIn = FMath::SmoothStep(SeatedTime - Hopper->BoardingSeconds * .34f, SeatedTime + .36f, HopperShotTime);
		const FVector ApproachAim = Forward * FMath::Lerp(75.f, 88.f, LadderView) + FVector::UpVector * FMath::Lerp(120.f, 83.f, LadderView);
		const FVector ApproachOffset = Forward * FMath::Lerp(388.f, 184.f, LadderView) + Side * FMath::Lerp(390.f, 285.f, LadderView)
			+ FVector::UpVector * FMath::Lerp(245.f, 108.f, LadderView);
		Aim = Ground + FMath::Lerp(ApproachAim, Forward * 17.f + FVector::UpVector * 156.f, CloseIn);
		Offset = FMath::Lerp(ApproachOffset, Forward * 290.f + Side * 245.f + FVector::UpVector * 165.f, CloseIn);
		FieldOfView = FMath::Lerp(FMath::Lerp(54.f, 48.f, LadderView), 50.f, CloseIn);
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HopperCameraClearance), false, Hopper);
	Params.AddIgnoredActor(GetPawn());
	Params.AddIgnoredActor(Hopper->GetArmModule(true));
	Params.AddIgnoredActor(Hopper->GetArmModule(false));
	FHitResult Hit;
	const bool bObstructed = GetWorld()->SweepSingleByChannel(Hit, Aim, Aim + Offset, FQuat::Identity, ECC_Camera,
		FCollisionShape::MakeSphere(10.f), Params);
	const FVector Eye = bObstructed ? Hit.Location : Aim + Offset;
	FTransform Pose((Aim - Eye).Rotation(), Eye);
	if (InterruptedBoardingView.IsSet())
	{
		const float Alpha = FMath::SmoothStep(0.f, EjectionBlendIn(Stage), HopperShotTime);
		FTransform Blended;
		Blended.Blend(InterruptedBoardingView.GetValue(), Pose, Alpha);
		Pose = Blended;
		FieldOfView = FMath::Lerp(InterruptedBoardingFOV, FieldOfView, Alpha);
		if (Alpha >= 1.f) InterruptedBoardingView.Reset();
	}
	HopperCamera->SetActorTransform(Pose);
	HopperCamera->GetCameraComponent()->SetFieldOfView(FieldOfView);
}

void ATunaSweeperPlayerController::UpdateHopperShot(float DeltaSeconds)
{
	AActor* ReturnTarget = HopperReturnView.IsValid() ? HopperReturnView.Get() : GetPawn();
	const auto* PlayerPawn = Cast<ATunaSweeperTopDownCharacter>(GetPawn());
	if (!PlayerCameraManager || !PlayerPawn || PlayerPawn->IsDead() || IsDialogueSequenceActive())
	{
		EndHopperShot(true);
		return;
	}
	if (bHopperReturning)
	{
		if (!PlayerCameraManager->PendingViewTarget.Target || GetViewTarget() != ReturnTarget) EndHopperShot(false);
		return;
	}
	// A different system has taken control of the player's view.
	if (GetViewTarget() != HopperCamera)
	{
		EndHopperShot(false);
		return;
	}
	HopperShotTime += DeltaSeconds;
	const float LaunchTime = bHopperEjection && HopperSubject.IsValid() ? HopperSubject->GetPresentation()->GetEjectionLaunchTime() : 0.f;
	if (HopperSubject.IsValid() && HopperShotTime < LaunchTime + HopperShotDuration)
	{
		FrameHopperShot();
		return;
	}
	bHopperReturning = true;
	SetViewTargetWithBlend(ReturnTarget, ReturnBlend, VTBlend_Cubic, 0.f, true);
}

void ATunaSweeperPlayerController::EndHopperShot(bool bRestoreView)
{
	if (!IsHopperShotActive()) return;
	if (bRestoreView && PlayerCameraManager && (GetViewTarget() == HopperCamera ||
		(bHopperReturning && PlayerCameraManager->ViewTarget.Target == HopperCamera && GetViewTarget() == HopperReturnView.Get())))
		SetViewTarget(HopperReturnView.IsValid() ? HopperReturnView.Get() : GetPawn());
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	if (GameHudWidget && GameHudWidget->GetVisibility() == ESlateVisibility::Hidden)
		GameHudWidget->SetVisibility(HopperPreviousHudVisibility);
	if (!bShowMouseCursor) bShowMouseCursor = bHopperPreviousCursor;
	HopperCamera->Destroy();
	HopperCamera = nullptr;
	HopperSubject.Reset();
	HopperReturnView.Reset();
	bHopperReturning = false;
}
