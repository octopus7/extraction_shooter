#include "TunaSweeperTopDownCharacterShared.h"
#include "Subsystem/TunaSweeperFactionSubsystem.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "Weapon/TunaSweeperTopAttackRocket.h"

bool ATunaSweeperTopDownCharacter::IsRocketTargetLocked() const
{
	return bRocketAiming && RocketLockElapsed >= FMath::Max(0.01f, RocketLockSeconds) &&
		ATunaSweeperTopAttackRocket::IsValidTarget(this, RocketAimTarget.Get());
}

float ATunaSweeperTopDownCharacter::GetRocketLockProgress() const
{
	return FMath::Clamp(RocketLockElapsed / FMath::Max(0.01f, RocketLockSeconds), 0.0f, 1.0f);
}

bool ATunaSweeperTopDownCharacter::UpdateRocketAim(float DeltaSeconds)
{
	if (!bRocketAiming) return false;
	UTunaSweeperGameInstance* Game = GetGameInstance<UTunaSweeperGameInstance>();
	FGuid CurrentUid;
	auto* Player = Cast<ATunaSweeperPlayerController>(GetController());
	if (bIsDead || bIsRolling || !Player || !Game ||
		!Game->TryGetSlotItemUid(PendingItemUseSlotReference, CurrentUid) || CurrentUid != PendingItemUseUid ||
		!Game->CanUseItemInSlot(PendingItemUseSlotReference, this))
	{
		CancelItemUse();
		return false;
	}

	if (IsGameplayActionInputLocked())
	{
		// U starts aiming before the inventory finishes sliding out. Keep fire blocked
		// and defer target acquisition until the last panel is gone.
		const auto* Hud = Player->GetGameHudWidget();
		if (Hud && Hud->GetHudMode() == ETunaSweeperHudMode::None && Hud->IsInventoryUiOpen()) return false;
		CancelItemUse();
		return false;
	}
	Player->TryGetCursorWorldPointOnPlane(GetActorLocation().Z, RocketAimLocation);
	FHitResult CursorHit;
	Player->GetHitResultUnderCursor(ECC_Visibility, false, CursorHit);
	if (CursorHit.bBlockingHit) RocketAimLocation = CursorHit.ImpactPoint;

	float MouseX = 0.0f, MouseY = 0.0f;
	FVector RayOrigin, RayDirection;
	AActor* Candidate = nullptr;
	if (Player->GetMousePosition(MouseX, MouseY) && Player->DeprojectMousePositionToWorld(RayOrigin, RayDirection))
	{
		TArray<AActor*> Enemies;
		if (const auto* Factions = GetWorld()->GetSubsystem<UTunaSweeperFactionSubsystem>())
			Factions->GetActorsWithAttitude(this, ETunaSweeperFactionAttitude::Hostile, Enemies);
		float BestDistance = FMath::Square(FMath::Max(1.0f, RocketLockRadiusPixels));
		for (AActor* Enemy : Enemies)
		{
			if (!ATunaSweeperTopAttackRocket::IsValidTarget(this, Enemy) ||
				FVector::DistSquared(GetActorLocation(), Enemy->GetActorLocation()) > FMath::Square(RocketLockRange)) continue;
			FVector Center, Extent;
			Enemy->GetActorBounds(true, Center, Extent);
			FVector2D Screen;
			if (!Player->ProjectWorldLocationToScreen(Center, Screen)) continue;
			const float Distance = CursorHit.GetActor() == Enemy ? 0.0f : FVector2D::DistSquared(Screen, FVector2D(MouseX, MouseY));
			if (Distance > BestDistance) continue;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(RocketAimSight), false, this);
			FHitResult SightHit;
			if (GetWorld()->LineTraceSingleByChannel(SightHit, RayOrigin, Center, ECC_Visibility, Params) && SightHit.GetActor() != Enemy) continue;
			BestDistance = Distance;
			Candidate = Enemy;
		}
	}
	if (Candidate != RocketAimTarget.Get())
	{
		RocketAimTarget = Candidate;
		RocketLockElapsed = 0.0f;
	}
	if (Candidate)
		RocketLockElapsed = FMath::Min(RocketLockElapsed + FMath::Max(0.0f, DeltaSeconds), FMath::Max(0.01f, RocketLockSeconds));
	else
		RocketLockElapsed = 0.0f;
	return true;
}

void ATunaSweeperTopDownCharacter::FireAimedRocket()
{
	// Revalidate the slot and cursor at the click, including input state changes since the last tick.
	if (!UpdateRocketAim(0.0f)) return;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	AActor* LockedTarget = IsRocketTargetLocked() ? RocketAimTarget.Get() : nullptr;
	if (Game && Game->TryLaunchRocketFromSlot(PendingItemUseSlotReference, PendingItemUseUid, this, LockedTarget, RocketAimLocation))
		CancelItemUse();
}
