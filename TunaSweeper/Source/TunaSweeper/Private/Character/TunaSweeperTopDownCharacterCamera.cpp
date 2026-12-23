#include "TunaSweeperTopDownCharacterShared.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "LoopRailTrain.h"
#include "AI/Hopper/HopperEnemyCharacter.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "SceneView.h"
#include "Settings/TunaSweeperGameUserSettings.h"

namespace CursorCamera
{
	// Ratio is measured from the player to the viewport edge in the cursor direction.
	float ReducedLead(float Ratio)
	{
		constexpr float DeadZone = .20f;
		constexpr float SoftWidth = .30f;
		const float Distance = FMath::Clamp(Ratio - DeadZone, 0.f, 1.f - DeadZone);
		// Ramp the slope from zero to one, then continue linearly without a speed jump.
		const float Travel = Distance < SoftWidth
			? Distance * Distance / (2.f * SoftWidth)
			: Distance - SoftWidth * .5f;
		return Travel;
	}

	FVector Damp(const FVector& From, const FVector& To, float Dt)
	{
		return FMath::Lerp(From, To, 1.f - FMath::Exp(-4.f * FMath::Max(0.f, Dt)));
	}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCursorCameraComfortTest, "TunaSweeper.Player.Camera.MotionSicknessPrevention",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCursorCameraComfortTest::RunTest(const FString& Parameters)
{
	using namespace CursorCamera;
	TestEqual(TEXT("Small movements stay still"), ReducedLead(.2f), 0.f);
	TestTrue(TEXT("Soft start"), ReducedLead(.21f) > 0.f && ReducedLead(.21f) < .001f);
	TestTrue(TEXT("Smooth transition to linear travel"), FMath::IsNearlyEqual(ReducedLead(.5f), .15f));
	TestTrue(TEXT("Reduced travel at edge"), FMath::IsNearlyEqual(ReducedLead(1.f), .65f));
	const FVector Target(100, 50, 0);
	const FVector Step = Damp(FVector::ZeroVector, Target, 1.f / 60.f);
	TestTrue(TEXT("No snap"), Step.Size() > 0 && Step.Size() < Target.Size() * .1);
	TestTrue(TEXT("Frame rate independent"), Damp(Step, Target, 1.f / 60.f).Equals(
		Damp(FVector::ZeroVector, Target, 1.f / 30.f), .0001));
	return true;
}
#endif

void ATunaSweeperTopDownCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (bIsDead || !VitalsComponent || !Cast<APlayerController>(GetController()) || !IsLocallyControlled())
	{
		LowHealthCameraWeight = 0.f;
		return;
	}

	const FTunaSweeperVitalsState& Vitals = VitalsComponent->GetVitalsState();
	if (Vitals.Health <= 0.f || Vitals.MaxHealth <= 0.f)
	{
		LowHealthCameraWeight = 0.f;
		return;
	}

	const float Target = 1.f - FMath::SmoothStep(.05f, .30f, Vitals.Health / Vitals.MaxHealth);
	LowHealthCameraWeight = FMath::FInterpTo(LowHealthCameraWeight, Target, DeltaTime, 4.f);
	if (LowHealthCameraWeight > 0.f)
	{
		OutResult.PostProcessSettings.WeightedBlendables.Array.Emplace(LowHealthCameraWeight, this);
	}
}

void ATunaSweeperTopDownCharacter::OverrideBlendableSettings(FSceneView& View, float Weight) const
{
	// Blend over the current map's grading without persisting any overrides on the camera.
	auto& Settings = View.FinalPostProcessSettings;
	Settings.VignetteIntensity = FMath::Lerp(Settings.VignetteIntensity, FMath::Max(Settings.VignetteIntensity, .82f), Weight);
	Settings.ColorSaturation.W *= 1.f - .18f * Weight;
}

void ATunaSweeperTopDownCharacter::SetAimWorldPoint(const FVector& WorldPoint)
{
	AimWorldPoint = WorldPoint;
	bHasAimWorldPoint = true;
	AimIntentActor.Reset();
	AimIntentComponent.Reset();
	AimIntentWorldPoint = WorldPoint;
	bHasAimIntent = false;

	const FVector ToAimPoint = FVector(WorldPoint.X - GetActorLocation().X, WorldPoint.Y - GetActorLocation().Y, 0.0f);
	const FVector NewAimDirection = ToAimPoint.GetSafeNormal();
	if (!NewAimDirection.IsNearlyZero())
	{
		AimDirection = NewAimDirection;
	}
}

void ATunaSweeperTopDownCharacter::SetAimWorldHit(const FVector& WorldPoint, const FHitResult& AimHit)
{
	SetAimWorldPoint(WorldPoint);

	AActor* HitActor = AimHit.GetActor();
	UPrimitiveComponent* HitComponent = AimHit.GetComponent();
	if (!HitActor || !HitComponent)
	{
		return;
	}

	const auto* Hopper = Cast<ATunaSweeperHopperEnemyCharacter>(HitActor);
	const auto* Enemy = Cast<ATunaSweeperEnemyCharacter>(HitActor);
	if ((Hopper && !Hopper->IsDead() && Hopper->GetMechHealth() > 0 && HitComponent->ComponentHasTag(TEXT("HopperMechHitBox"))) ||
		ACompactVRTutorialRabbitEnemy::IsChassisCursorHit(HitActor, HitComponent) ||
		(Enemy && !Enemy->IsDead() && Enemy->UsesElevatedCursorAim()))
	{
		SetAimWorldPoint(AimHit.ImpactPoint);
	}
	AimIntentActor = HitActor;
	AimIntentComponent = HitComponent;
	AimIntentWorldPoint = AimHit.ImpactPoint;
	bHasAimIntent = true;
}

FVector2D ATunaSweeperTopDownCharacter::GetWeaponRecoilCrosshairScreenOffset() const
{
	return WeaponRecoilOffsetDegrees * FMath::Max(0.0f, WeaponRecoilScreenPixelsPerDegree);
}

float ATunaSweeperTopDownCharacter::GetWeaponAimPlaneZ() const
{
	return EquippedWeapon ? EquippedWeapon->GetMuzzleWorldLocation().Z : GetActorLocation().Z;
}

void ATunaSweeperTopDownCharacter::CyclePlayerCameraMode()
{
	switch (CurrentCameraMode)
	{
	case ETunaSweeperPlayerCameraMode::Default:
		CurrentCameraMode = ETunaSweeperPlayerCameraMode::TopDown;
		break;
	case ETunaSweeperPlayerCameraMode::TopDown:
		CurrentCameraMode = ETunaSweeperPlayerCameraMode::LowFront;
		break;
	case ETunaSweeperPlayerCameraMode::LowFront:
	default:
		CurrentCameraMode = ETunaSweeperPlayerCameraMode::Default;
		break;
	}
}

float ATunaSweeperTopDownCharacter::ResolveCameraCursorLeadRatio() const
{
	if (bExternalAimControl) return 0.f;
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController)
	{
		return 0.0f;
	}

	int32 ViewportSizeX = 0;
	int32 ViewportSizeY = 0;
	PlayerController->GetViewportSize(ViewportSizeX, ViewportSizeY);
	if (ViewportSizeX <= 0 || ViewportSizeY <= 0)
	{
		return 0.0f;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!PlayerController->GetMousePosition(MouseX, MouseY))
	{
		return 0.0f;
	}

	const FVector2D ClampedMousePosition(
		FMath::Clamp(MouseX, 0.0f, static_cast<float>(ViewportSizeX)),
		FMath::Clamp(MouseY, 0.0f, static_cast<float>(ViewportSizeY)));
	FVector2D CharacterScreenPosition(
		static_cast<float>(ViewportSizeX) * 0.5f,
		static_cast<float>(ViewportSizeY) * 0.5f);
	PlayerController->ProjectWorldLocationToScreen(GetActorLocation(), CharacterScreenPosition, true);

	const FVector2D CursorDelta = ClampedMousePosition - CharacterScreenPosition;
	const float CursorDistance = CursorDelta.Size();
	if (CursorDistance <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	const FVector2D CursorDirection = CursorDelta / CursorDistance;
	float DistanceToViewportEdge = TNumericLimits<float>::Max();
	auto ConsiderEdgeDistance = [&DistanceToViewportEdge](float CandidateDistance)
	{
		if (CandidateDistance > KINDA_SMALL_NUMBER)
		{
			DistanceToViewportEdge = FMath::Min(DistanceToViewportEdge, CandidateDistance);
		}
	};

	if (CursorDirection.X > KINDA_SMALL_NUMBER)
	{
		ConsiderEdgeDistance((static_cast<float>(ViewportSizeX) - CharacterScreenPosition.X) / CursorDirection.X);
	}
	else if (CursorDirection.X < -KINDA_SMALL_NUMBER)
	{
		ConsiderEdgeDistance((0.0f - CharacterScreenPosition.X) / CursorDirection.X);
	}

	if (CursorDirection.Y > KINDA_SMALL_NUMBER)
	{
		ConsiderEdgeDistance((static_cast<float>(ViewportSizeY) - CharacterScreenPosition.Y) / CursorDirection.Y);
	}
	else if (CursorDirection.Y < -KINDA_SMALL_NUMBER)
	{
		ConsiderEdgeDistance((0.0f - CharacterScreenPosition.Y) / CursorDirection.Y);
	}

	if (DistanceToViewportEdge == TNumericLimits<float>::Max() || DistanceToViewportEdge <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	return FMath::Clamp(CursorDistance / DistanceToViewportEdge, 0.0f, 1.0f);
}

void ATunaSweeperTopDownCharacter::UpdateAimingVisuals(float DeltaSeconds)
{
	const FTunaSweeperPlayerCameraModeSettings CameraModeSettings = ResolveCurrentCameraModeSettings();
	// The train keeps moving while gameplay input is locked by inventory or dialogue.
	if (CameraBoom)
	{
		float TargetTrainDistanceMultiplier = 1.0f;
		if (Cast<APlayerController>(GetController()) && IsLocallyControlled())
		{
			const UPrimitiveComponent* MovementBase = Cast<UPrimitiveComponent>(GetMovementBaseObject());
			const ALoopRailTrain* RiddenTrain = MovementBase ? Cast<ALoopRailTrain>(MovementBase->GetOwner()) : nullptr;
			if (RiddenTrain && !RiddenTrain->IsDwelling() && FMath::Abs(RiddenTrain->GetSpeed()) > 1.0f)
			{
				TargetTrainDistanceMultiplier = FMath::Max(1.0f, MovingTrainCameraDistanceMultiplier);
			}
		}
		CurrentTrainCameraDistanceMultiplier = FMath::FInterpTo(
			CurrentTrainCameraDistanceMultiplier,
			TargetTrainDistanceMultiplier,
			DeltaSeconds,
			FMath::Max(0.01f, TrainCameraInterpSpeed));
		CurrentCameraArmLength = FMath::FInterpTo(
			CurrentCameraArmLength,
			CameraModeSettings.TargetArmLength * CurrentTrainCameraDistanceMultiplier,
			DeltaSeconds,
			CameraInterpSpeed);
		CameraBoom->TargetArmLength = CurrentCameraArmLength;
	}

	if (IsGameplayActionInputLocked())
	{
		return;
	}

	float HitReactionRollDegrees = 0.0f;
	float HitReactionFOVDegrees = 0.0f;
	const FVector HitReactionOffset = UpdateDamageCameraReaction(DeltaSeconds, HitReactionRollDegrees, HitReactionFOVDegrees);

	if (!bIsRolling && !AimDirection.IsNearlyZero())
	{
		const FRotator CurrentRotation = GetActorRotation();
		const FRotator TargetRotation(0.0f, AimDirection.Rotation().Yaw, 0.0f);
		SetActorRotation(FMath::RInterpTo(CurrentRotation, TargetRotation, DeltaSeconds, 18.0f));
	}

	if (TopDownCamera)
	{
		const float TargetFOV = CameraModeSettings.DefaultFOV;
		CurrentCameraBaseFOV = FMath::FInterpTo(CurrentCameraBaseFOV, TargetFOV, DeltaSeconds, CameraInterpSpeed);
		TopDownCamera->SetFieldOfView(CurrentCameraBaseFOV + HitReactionFOVDegrees);

		const FRotator TargetCameraRotation = DefaultCameraRelativeRotation + FRotator(0.0f, 0.0f, HitReactionRollDegrees);
		TopDownCamera->SetRelativeRotation(TargetCameraRotation);
	}

	if (CameraBoom)
	{
		CurrentCameraBoomRotation = FMath::RInterpTo(
			CurrentCameraBoomRotation,
			CameraModeSettings.BoomRotation,
			DeltaSeconds,
			CameraInterpSpeed);

		CurrentCameraModeOffset = FMath::VInterpTo(
			CurrentCameraModeOffset,
			CameraModeSettings.TargetOffset,
			DeltaSeconds,
			CameraInterpSpeed);

		const auto* Settings = UTunaSweeperGameUserSettings::Get();
		const bool bReduceMotion = Settings && Settings->IsMotionSicknessPreventionEnabled();
		FVector AimTargetOffset = FVector::ZeroVector;
		if (bHasAimWorldPoint)
		{
			const FVector AimLeadDirection = AimDirection.GetSafeNormal2D();
			if (!AimLeadDirection.IsNearlyZero())
			{
				const float LeadRatio = ResolveCameraCursorLeadRatio();
				AimTargetOffset =
					AimLeadDirection *
					FMath::Max(0.0f, AimCameraLeadDistance) *
					(bReduceMotion ? CursorCamera::ReducedLead(LeadRatio) : LeadRatio);
			}
		}
		CurrentCameraAimOffset = bReduceMotion
			? CursorCamera::Damp(CurrentCameraAimOffset, AimTargetOffset, DeltaSeconds)
			: FMath::VInterpTo(CurrentCameraAimOffset, AimTargetOffset, DeltaSeconds, CameraInterpSpeed);
		CameraBoom->TargetOffset = CurrentCameraModeOffset + CurrentCameraAimOffset + HitReactionOffset;
		if (IsLocallyControlled())
		{
			if (const auto* Water = GetWorld()->GetSubsystem<UForestWaterContactSubsystem>())
			{
				const UCapsuleComponent* Capsule = GetCapsuleComponent();
				const FVector Top = Capsule->GetComponentLocation() + FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight();
				CameraBoom->TargetOffset.Z += Water->TidalCameraLift(Top);
			}
		}
		CameraBoom->SetRelativeRotation(ResolveTerrainCameraRotation(DeltaSeconds));
	}

	UpdateEquippedWeaponLaserSightBeam();
}

FRotator ATunaSweeperTopDownCharacter::ResolveTerrainCameraRotation(float DeltaSeconds)
{
	// Always probe the requested view. Feeding the raised view back into the probe
	// would alternately hide and reveal the pawn while standing still.
	FRotator View = CurrentCameraBoomRotation;
	const float RequestedPitch = -View.Pitch;
	constexpr float MaxPitch = 84.f;
	if (!IsLocallyControlled() || !Cast<APlayerController>(GetController()) || RequestedPitch >= MaxPitch)
	{
		TerrainCameraPitch = TerrainCameraHoldTime = 0.f;
		return View;
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Start = Capsule->GetComponentLocation() - FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() - Radius);
	const FVector Pivot = CameraBoom->GetComponentLocation() + CameraBoom->TargetOffset;
	const FCollisionShape Probe = FCollisionShape::MakeSphere(Radius * 0.8f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(TerrainCamera), true, this);
	const ECollisionChannel Channel = CameraBoom->ProbeChannel;
	// Collect touches so a vertical trunk or fence can't terminate the sweep
	// before it reaches the bank. Only solid, upward-facing surfaces count.
	FCollisionResponseParams Responses(ECR_Ignore);
	Responses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Overlap);
	TArray<FHitResult> Hits;
	auto HitsSlope = [&](const FVector& From, const FVector& To)
	{
		GetWorld()->SweepMultiByChannel(Hits, From, To, FQuat::Identity, Channel, Probe, Query, Responses);
		for (const FHitResult& Hit : Hits)
		{
			const UPrimitiveComponent* Surface = Hit.GetComponent();
			if (!Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.03f && Surface
				&& Surface->GetCollisionResponseToChannel(Channel) == ECR_Block
				&& Surface->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			{
				return true;
			}
		}
		return false;
	};

	// Sweep out from the lower capsule. A ray starting inside a single-sided
	// hillside can otherwise miss its surface entirely.
	const FVector Lead = (GetVelocity() * 0.12f).GetClampedToMaxSize(80.f);
	const bool bLookAhead = Lead.SizeSquared() > 25.f;
	auto Blocked = [&](float Pitch)
	{
		const FRotator Rotation(-Pitch, View.Yaw, View.Roll);
		const FVector Eye = Pivot - Rotation.Vector() * CameraBoom->TargetArmLength + Rotation.RotateVector(CameraBoom->SocketOffset);
		return HitsSlope(Start, Eye) || (bLookAhead && HitsSlope(Start + Lead, Eye + Lead));
	};

	float Target = RequestedPitch;
	if (Blocked(RequestedPitch) && !Blocked(MaxPitch))
	{
		float Low = RequestedPitch;
		float High = MaxPitch;
		for (int32 Step = 0; Step < 5; ++Step)
		{
			const float Mid = 0.5f * (Low + High);
			if (Blocked(Mid)) Low = Mid;
			else High = Mid;
		}
		Target = FMath::Min(MaxPitch, High + 2.f);
	}

	// Keep a pitch floor separate from mode interpolation. A steeper camera
	// selection immediately takes precedence over a previous terrain correction.
	if (Target == RequestedPitch && TerrainCameraPitch <= RequestedPitch + 0.05f)
	{
		TerrainCameraPitch = TerrainCameraHoldTime = 0.f;
		return View;
	}
	TerrainCameraPitch = FMath::Max(TerrainCameraPitch, RequestedPitch);
	if (Target >= TerrainCameraPitch)
	{
		TerrainCameraHoldTime = 0.12f;
		TerrainCameraPitch = FMath::FInterpTo(TerrainCameraPitch, Target, DeltaSeconds, 18.f);
	}
	else if (TerrainCameraHoldTime > 0.f)
	{
		TerrainCameraHoldTime -= DeltaSeconds;
	}
	else
	{
		TerrainCameraPitch = FMath::FInterpTo(TerrainCameraPitch, Target, DeltaSeconds, 6.f);
	}
	View.Pitch = -TerrainCameraPitch;
	return View;
}

FTunaSweeperPlayerCameraModeSettings ATunaSweeperTopDownCharacter::ResolveCurrentCameraModeSettings() const
{
	switch (CurrentCameraMode)
	{
	case ETunaSweeperPlayerCameraMode::TopDown:
		return TopDownCameraModeSettings;
	case ETunaSweeperPlayerCameraMode::LowFront:
		return LowFrontCameraModeSettings;
	case ETunaSweeperPlayerCameraMode::Default:
	default:
		break;
	}

	FTunaSweeperPlayerCameraModeSettings DefaultSettings;
	DefaultSettings.TargetArmLength = DefaultCameraArmLength;
	DefaultSettings.BoomRotation = DefaultCameraBoomRotation;
	DefaultSettings.TargetOffset = DefaultCameraTargetOffset;
	DefaultSettings.DefaultFOV = DefaultCameraFOV;
	DefaultSettings.AimFOV = AimCameraFOV;
	return DefaultSettings;
}

void ATunaSweeperTopDownCharacter::TriggerDamageCameraReaction(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AActor* DamageCauser)
{
	if (DamageAmount <= 0.0f || (!CameraBoom && !TopDownCamera))
	{
		return;
	}

	ActiveCameraHitReaction = ResolveDamageCameraReactionSettings(DamageEvent, DamageCauser);
	if (const ATunaSweeperProjectile* ProjectileCauser = Cast<ATunaSweeperProjectile>(DamageCauser))
	{
		const float ProjectileReactionScale = ProjectileCauser->GetCameraHitReactionScale();
		ActiveCameraHitReaction.LocationAmplitude *= ProjectileReactionScale;
		ActiveCameraHitReaction.RollAmplitudeDegrees *= ProjectileReactionScale;
		ActiveCameraHitReaction.FOVAmplitudeDegrees *= ProjectileReactionScale;
	}
	if (ActiveCameraHitReaction.Duration <= 0.0f ||
		(ActiveCameraHitReaction.LocationAmplitude <= 0.0f && ActiveCameraHitReaction.RollAmplitudeDegrees <= 0.0f))
	{
		return;
	}

	const float DamageReference = FMath::Max(0.01f, ActiveCameraHitReaction.DamageScaleReference);
	const float MinDamageScale = FMath::Min(ActiveCameraHitReaction.MinDamageScale, ActiveCameraHitReaction.MaxDamageScale);
	const float MaxDamageScale = FMath::Max(ActiveCameraHitReaction.MinDamageScale, ActiveCameraHitReaction.MaxDamageScale);
	CameraHitReactionScale = FMath::Clamp(
		DamageAmount / DamageReference,
		MinDamageScale,
		MaxDamageScale);
	CameraHitReactionDirection = ResolveDamageCameraReactionDirection(DamageCauser);
	CameraHitReactionElapsed = 0.0f;
	CameraHitReactionPhase = 0.0f;
	bCameraHitReactionActive = true;
}

void ATunaSweeperTopDownCharacter::TriggerDebuffCameraReaction(
	FName DebuffId,
	const FTunaSweeperDebuffCameraReactionSettings& ReactionSettings)
{
	(void)DebuffId;

	if (!CameraBoom && !TopDownCamera)
	{
		return;
	}

	FTunaSweeperDebuffCameraReactionSettings NormalizedSettings = ReactionSettings;
	NormalizedSettings.Normalize();
	if (NormalizedSettings.DurationSeconds <= 0.0f ||
		(NormalizedSettings.LocationAmplitude <= 0.0f &&
		 NormalizedSettings.RollAmplitudeDegrees <= 0.0f &&
		 NormalizedSettings.FOVAmplitudeDegrees <= 0.0f))
	{
		return;
	}

	ActiveCameraHitReaction.Duration = NormalizedSettings.DurationSeconds;
	ActiveCameraHitReaction.LocationAmplitude = NormalizedSettings.LocationAmplitude;
	ActiveCameraHitReaction.RollAmplitudeDegrees = NormalizedSettings.RollAmplitudeDegrees;
	ActiveCameraHitReaction.FOVAmplitudeDegrees = NormalizedSettings.FOVAmplitudeDegrees;
	ActiveCameraHitReaction.Frequency = NormalizedSettings.Frequency;
	ActiveCameraHitReaction.DamageScaleReference = 1.0f;
	ActiveCameraHitReaction.MinDamageScale = 1.0f;
	ActiveCameraHitReaction.MaxDamageScale = 1.0f;
	CameraHitReactionScale = 1.0f;

	const float ReactionAngleRadians = FMath::FRandRange(0.0f, 2.0f * UE_PI);
	CameraHitReactionDirection = FVector(FMath::Cos(ReactionAngleRadians), FMath::Sin(ReactionAngleRadians), 0.0f);
	CameraHitReactionElapsed = 0.0f;
	CameraHitReactionPhase = FMath::FRandRange(0.0f, 2.0f * UE_PI);
	bCameraHitReactionActive = true;
}

ETunaSweeperHitReactionType ATunaSweeperTopDownCharacter::ResolveDamageCameraReactionType(
	FDamageEvent const& DamageEvent,
	AActor* DamageCauser) const
{
	(void)DamageEvent;

	if (Cast<ATunaSweeperProjectile>(DamageCauser))
	{
		return ETunaSweeperHitReactionType::Projectile;
	}

	return ETunaSweeperHitReactionType::Default;
}

FTunaSweeperCameraHitReactionSettings ATunaSweeperTopDownCharacter::ResolveDamageCameraReactionSettings(
	FDamageEvent const& DamageEvent,
	AActor* DamageCauser) const
{
	const ETunaSweeperHitReactionType ReactionType = ResolveDamageCameraReactionType(DamageEvent, DamageCauser);
	if (const FTunaSweeperCameraHitReactionSettings* OverrideSettings = CameraHitReactionOverrides.Find(ReactionType))
	{
		return *OverrideSettings;
	}

	return DefaultCameraHitReaction;
}

FVector ATunaSweeperTopDownCharacter::ResolveDamageCameraReactionDirection(AActor* DamageCauser) const
{
	FVector ReactionDirection = DamageCauser
		? GetActorLocation() - DamageCauser->GetActorLocation()
		: -GetActorForwardVector();
	ReactionDirection.Z = 0.0f;

	if (!ReactionDirection.Normalize())
	{
		ReactionDirection = -GetActorForwardVector();
		ReactionDirection.Z = 0.0f;
		ReactionDirection.Normalize();
	}

	return ReactionDirection.IsNearlyZero() ? FVector::ForwardVector : ReactionDirection;
}

FVector ATunaSweeperTopDownCharacter::UpdateDamageCameraReaction(
	float DeltaSeconds,
	float& OutRollDegrees,
	float& OutFOVDegrees)
{
	OutRollDegrees = 0.0f;
	OutFOVDegrees = 0.0f;
	if (!bCameraHitReactionActive)
	{
		return FVector::ZeroVector;
	}

	const float Duration = FMath::Max(0.01f, ActiveCameraHitReaction.Duration);
	CameraHitReactionElapsed += FMath::Max(0.0f, DeltaSeconds);

	const float NormalizedTime = FMath::Clamp(CameraHitReactionElapsed / Duration, 0.0f, 1.0f);
	if (NormalizedTime >= 1.0f)
	{
		bCameraHitReactionActive = false;
		return FVector::ZeroVector;
	}

	const float Decay = FMath::Square(1.0f - NormalizedTime);
	const float BaseRadians = (CameraHitReactionElapsed * ActiveCameraHitReaction.Frequency * 2.0f * PI) + CameraHitReactionPhase;
	const float ForwardOscillation = FMath::Sin(BaseRadians);
	const float SideOscillation = FMath::Cos(BaseRadians * 1.37f);
	const FVector PlanarDirection = CameraHitReactionDirection.GetSafeNormal2D();
	FVector SideDirection = FVector::CrossProduct(FVector::UpVector, PlanarDirection).GetSafeNormal();
	if (SideDirection.IsNearlyZero())
	{
		SideDirection = FVector::RightVector;
	}

	const float ScaledDecay = CameraHitReactionScale * Decay;
	OutRollDegrees = ActiveCameraHitReaction.RollAmplitudeDegrees * ScaledDecay * ForwardOscillation;
	OutFOVDegrees = ActiveCameraHitReaction.FOVAmplitudeDegrees * ScaledDecay;
	return (PlanarDirection * ForwardOscillation + SideDirection * 0.45f * SideOscillation) *
		ActiveCameraHitReaction.LocationAmplitude *
		ScaledDecay;
}

