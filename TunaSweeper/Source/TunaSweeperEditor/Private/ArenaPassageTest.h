#pragma once

#include "BossTest/BossBounty.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

namespace ArenaTests
{
	// Both entrances pause here. Only the mantis carries the unused portion of
	// the approach frame into this phase. Sample both sides of the 380 ms cue.
	template<typename TMode>
	void StartRoar(FAutomationTestBase& Test, TMode& Mode, float CarriedTime)
	{
		auto* Boss = Mode.Boss.Get();
		Test.TestTrue(TEXT("Arrival leads to a roar before combat"), Boss->IsRoaring());
		Boss->Tick(.33f-CarriedTime);
		Mode.Tick(1.f/60.f);
		Test.TestTrue(TEXT("Roar builds before the shockwave"), Boss->IsRoaring() && FMath::IsNearlyZero(Mode.GetRoarShake()));
		Boss->Tick(.08f);
		Mode.Tick(1.f/60.f);
		Test.TestTrue(TEXT("The roar sends a shockwave through the camera"), Mode.GetRoarShake() > .5f);
		Boss->Tick(.13f);
	}

	template<typename TMode>
	void FinishRoar(FAutomationTestBase& Test, TMode& Mode)
	{
		auto* Boss = Mode.Boss.Get();
		Boss->Tick(.95f);
		Mode.Tick(.95f);
		Test.TestTrue(TEXT("The roar holds until the end of the entrance"), Boss->IsRoaring() && !Boss->IsExposed());
		Boss->Tick(.04f);
		Mode.Tick(.04f);
		Test.TestTrue(TEXT("Roar finishes and shake subsides before attacking"),
			!Boss->IsRoaring() && Boss->IsAwake() && Mode.GetRoarShake() < .1f);
	}

	template<typename TBoss>
	void CheckRemains(FAutomationTestBase& Test, TBoss& Boss)
	{
		Test.TestTrue(TEXT("Defeat persists with no active attack or weak point"),
			Boss.IsDefeated() && !Boss.IsExposed() && !Boss.IsRoaring() && Boss.GetHealthFraction()==0.f);
		Test.TestTrue(TEXT("Defeat freezes the visible boss"), !Boss.IsHidden() && !Boss.IsActorTickEnabled());
		TInlineComponentArray<UProceduralMeshComponent*> Pieces(&Boss);
		Test.TestTrue(TEXT("The body is still above the arena floor"), Pieces.ContainsByPredicate(
			[](UProceduralMeshComponent* Mesh)
			{
				const auto* Section = Mesh->GetProcMeshSection(0);
				return Mesh->IsVisible() && Section && Section->bSectionVisible && !Section->ProcVertexBuffer.IsEmpty()
					&& Mesh->Bounds.GetBox().Max.Z > 35.;
			}));
	}

	inline void PressInteract(FAutomationTestBase& Test, APlayerController& PC)
	{
		auto* Input = Cast<UEnhancedPlayerInput>(PC.PlayerInput);
		auto* Action = LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Interact.IA_Interact"));
		if (Test.TestTrue(TEXT("Player can use the normal interact action"), Input && Action))
			Input->InjectInputForAction(Action,FInputActionValue(true));
	}

	inline void CheckDrop(FAutomationTestBase& Test, APlayerController& PC, ABossBounty& Chest)
	{
		// The boss animation has been advanced manually. Advance the chest
		// from the same instant and exercise the two ends of its input range.
		Chest.Tick(3.f);
		Test.TestTrue(TEXT("A visible closed coffer lands beyond the fight"), Chest.IsReady() && !Chest.IsHidden() &&
			FVector::Dist2D(Chest.GetActorLocation(),PC.GetPawn()->GetActorLocation()) > 350. &&
			FVector::Dist(Chest.LandingPoint(),Chest.GetActorLocation()) < 1.);
		PressInteract(Test,PC);
	}

	inline void Approach(FAutomationTestBase& Test, APlayerController& PC, ABossBounty& Chest)
	{
		Test.TestTrue(TEXT("Interaction at a distance leaves the lid shut"), Chest.IsReady());
		PC.GetPawn()->SetActorLocation(Chest.LandingPoint()+FVector(-150,-40,96));
		PressInteract(Test,PC);
	}

	inline void CheckOpen(FAutomationTestBase& Test, APlayerController& PC, ABossBounty& Chest)
	{
		Chest.Tick(.9f);
		const auto* Controller = Cast<ATunaSweeperPlayerController>(&PC);
		Test.TestTrue(TEXT("Reward opens without inventory UI"), Chest.IsOpen() && !Chest.IsReady() &&
			Controller && !Controller->IsInventoryUiOpen());
		TInlineComponentArray<UStaticMeshComponent*> Parts(&Chest);
		Test.TestTrue(TEXT("Coffer and lid are loaded"), Parts.Num()==2 && Parts[0]->GetStaticMesh() && Parts[1]->GetStaticMesh());
		const FVector Pin(63,0,84);
		Test.TestTrue(TEXT("Lid opens past vertical around a fixed hinge"), Parts.ContainsByPredicate(
			[Pin](UStaticMeshComponent* Part)
			{
				const auto Local = Part->GetRelativeTransform();
				return (Local.GetUnitAxis(EAxis::X) | FVector::UpVector) < -.93 &&
					Local.TransformPosition(Pin).Equals(Pin,.05);
			}));
	}

	// Probe the centre and both edges using the real character shape. A sealed
	// passage needs a visible obstruction as well as an unbroken collision plane.
	inline void CheckPassage(FAutomationTestBase& Test, UCapsuleComponent* Capsule, float Width, bool bClosed)
	{
		const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
		const float Edge = Width - Capsule->GetScaledCapsuleRadius() - 4.f;
		for (float Y : {-Edge, 0.f, Edge})
		{
			FHitResult Hit;
			const bool bHit = Capsule->GetWorld()->SweepSingleByChannel(Hit,
				// The outer cave wall turns inward beyond the stones. Follow the
				// centreline through that bend, test the full width at the gate.
				FVector(-1220,Y,114),FVector(Y == 0.f ? -1640 : -1510,Y,114),FQuat::Identity,Capsule->GetCollisionObjectType(),
				Shape,FCollisionQueryParams(NAME_None,false,Capsule->GetOwner()),
				FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
			if (!bClosed)
			{
				Test.TestFalse(FString::Printf(TEXT("Passage open at Y %.0f (hit %s at %.0f)"),
					Y,*GetNameSafe(Hit.GetActor()),Hit.Location.X), bHit);
				continue;
			}
			if (!Test.TestTrue(TEXT("Return path blocked by seal, clear of the trigger"),
				bHit && Hit.GetComponent() && Hit.GetComponent()->GetFName()==TEXT("ArenaSeal") && !Hit.bStartPenetrating))
				continue;
			TInlineComponentArray<UStaticMeshComponent*> Pieces(Hit.GetActor());
			Test.TestTrue(TEXT("The gate has surfaced inside the passage"), Pieces.ContainsByPredicate(
				[](const UStaticMeshComponent* Piece)
				{
					return Piece->GetStaticMesh() && Piece->IsVisible() &&
						Piece->Bounds.GetBox().Min.Z < 35 && Piece->Bounds.GetBox().Max.Z > 60;
				}));
		}
	}
}
