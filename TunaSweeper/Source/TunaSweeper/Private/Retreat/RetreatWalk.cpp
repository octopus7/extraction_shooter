#include "Retreat/RetreatBuilder.h"

#include "Camera/CameraActor.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/TunaSweeperPlayerController.h"

namespace
{
	// A valid capsule by itself can still strand someone in a sealed room or on an isolated deck.
	bool HasExit(const FRetreatPlan& Plan, FIntPoint Cell, double Feet)
	{
		using namespace RetreatLayout;
		const auto Reachable = [Cell](auto HasTile, auto IsExit)
		{
			TArray<FIntPoint> Frontier{Cell};
			TSet<FIntPoint> Visited{Cell};
			while (!Frontier.IsEmpty())
			{
				const auto Current = Frontier.Pop(EAllowShrinking::No);
				if (IsExit(Current)) return true;
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const auto Next = Current + Direction(Side);
					if (HasTile(Next) && !Visited.Contains(Next))
					{
						Visited.Add(Next);
						Frontier.Add(Next);
					}
				}
			}
			return false;
		};

		if (Feet > Deck + 6 && Plan.Stairs.IsEmpty()) return false;
		if (Feet >= UpperDeck - 6)
		{
			const auto Pads = Landings(Plan);
			if (!Pads.Contains(Cell) && !Plan.UpperFloors.Contains(Cell)) return false;
			if (!Reachable([&](FIntPoint C) { return Plan.UpperFloors.Contains(C) || Pads.Contains(C); },
			               [&](FIntPoint C) { return Pads.Contains(C); }))
				return false;
		}
		TSet<FIntPoint> Doors;
		for (const auto& Entry : Plan.Openings)
		{
			if (!Entry.bDoor) continue;
			const FWall Wall{Entry.Side, Entry.Line, 0, 0};
			const auto Key = Wall.Key(Entry.Along);
			Doors.Add(FIntPoint(Key.X, Key.Y));
		}
		return !Doors.IsEmpty() &&
		       Reachable([&](FIntPoint C) { return Plan.Inside(C); }, [&](FIntPoint C) { return Doors.Contains(C); });
	}
}

void ARetreatBuilder::ResumeEditing()
{
	auto* PC = Controller.Get();
	auto* Character = Player.Get();
	PC->FlushPressedKeys();
	Buttons.Reset();
	bWalking = false;
	PreviousView = PC->GetViewTarget();
	ReturnPosition = Character->GetActorLocation();
	PreviousInterior.Invalidate();
	for (const auto& Plan : Buildings())
		if (Plan.Inside(Plan.CellAt(ReturnPosition)))
		{
			PreviousInterior = Plan.Id;
			break;
		}

	// Keep possession and inventory intact. No gravity, collision, equipped weapon or outfit in the build view.
	auto* Move = Character->GetCharacterMovement();
	MovementMode = Move->MovementMode;
	CustomMovement = Move->CustomMovementMode;
	Character->ConsumeMovementInputVector();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	Character->SetActorEnableCollision(false);
	Character->SetHousingModeVisualHidden(true);
	Character->SetActorHiddenInGame(true);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	UpdateCamera(0);
	PC->SetViewTarget(Camera.Get());
	RefreshStory();
}

bool ARetreatBuilder::FindReturnSpot(FVector& OutPosition) const
{
	const auto* Character = Player.Get();
	const auto* Capsule = Character->GetCapsuleComponent();
	const auto* Move = Character->GetCharacterMovement();
	const FCollisionShape Shape = Capsule->GetCollisionShape();
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatWalk), false, Character);
	const double HalfHeight = Shape.GetCapsuleHalfHeight();
	auto Try = [&](FVector At, bool bOriginal)
	{
		for (const auto& Plan : Buildings())
		{
			const FIntPoint Cell = Plan.CellAt(At);
			if (!Plan.Inside(Cell)) continue;
			if (!bOriginal || Plan.Id != PreviousInterior || !HasExit(Plan, Cell, At.Z - HalfHeight - Plan.Origin.Z))
				return false;
		}
		FHitResult Floor;
		const FVector Start = At + FVector::UpVector * (bOriginal ? 6. : 0.);
		if (!GetWorld()->SweepSingleByChannel(Floor, Start, At - FVector::UpVector * 120., FQuat::Identity, Channel,
		                                      Shape, Query, Responses) ||
		    Floor.bStartPenetrating || !Move->IsWalkable(Floor))
			return false;
		const FVector Spot = Floor.Location + FVector::UpVector * 2.2;
		if (GetWorld()->OverlapBlockingTestByChannel(Spot, FQuat::Identity, Channel, Shape, Query, Responses))
			return false;
		OutPosition = Spot;
		return true;
	};
	if (Try(ReturnPosition, true)) return true;

	// A replaced floor, deleted stair or new wall may have consumed the old spot.
	// Search outwards at ground level, accepting only the lawn and exterior decking.
	FVector Base = ReturnPosition;
	Base.Z = RetreatLayout::Deck + HalfHeight + 26.;
	for (int32 Ring = 0; Ring <= 80; ++Ring)
	{
		const int32 Count = FMath::Max(1, Ring * 7);
		for (int32 I = 0; I < Count; ++I)
		{
			const double Angle = 2. * UE_PI * I / Count;
			const FVector At = Base + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * (Ring * 45.);
			if (InBounds(At, FQuat::Identity, Shape.GetCapsuleRadius()) && Try(At, false)) return true;
		}
	}
	return false;
}

bool ARetreatBuilder::RestorePlayer(bool bTeardown)
{
	auto* PC = Controller.Get();
	auto* Character = Player.Get();
	FVector Spot = ReturnPosition;
	ResetInput();
	if (Character && !FindReturnSpot(Spot) && !bTeardown)
	{
		Notice = TEXT("no_return");
		NoticeUntil = GetWorld()->GetTimeSeconds() + 2.5;
		return false;
	}

	bWalking = true;
	Buttons.Reset();
	if (Character)
	{
		Character->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		Character->SetActorEnableCollision(true);
		Character->SetActorHiddenInGame(false);
		Character->SetHousingModeVisualHidden(false);
		if (!Character->IsDead())
			Character->GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(MovementMode),
			                                                   CustomMovement);
	}
	if (PC)
	{
		PC->FlushPressedKeys();
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		if (PC->GetViewTarget() == Camera.Get())
			PC->SetViewTarget(PreviousView.IsValid() && PC->GetPawn() == Character ? PreviousView.Get()
			                                                                       : PC->GetPawn());
	}
	RefreshStory();
	return true;
}
