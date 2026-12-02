#if WITH_DEV_AUTOMATION_TESTS

#include "AI/VRTutorialRabbitEnemy.h"
#include "Blueprint/UserWidget.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Interaction/TunaSweeperDoorActor.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Interaction/TunaSweeperSlidingDoorActor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tutorial/VRTutorialDirector.h"
#include "Tutorial/VRTutorialDoorPanel.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "UI/TunaSweeperGameHudWidget.h"

namespace VRTrainingBypass
{
	enum class EStop { Walk, ManualDoor, Panel, PartialHold, LeaveHatch, FinishHold };

	struct FStop
	{
		FVector2D Position;
		EStop Action = EStop::Walk;
	};

	// Follow the facility spine. The side lanes pass the live robots, and the detour
	// around the Systems room door leaf reaches the switchboard from inside the room.
	const FStop FacilityRoute[] = {
		{{-400, -1400}}, {{-200, -1525}}, {{160, -1525}}, {{300, -1400}}, {{600, -1400}},
		{{600, -670}, EStop::ManualDoor}, {{600, 0}}, {{200, 0}}, {{200, 465}}, {{10, 465}},
		// Step east of the server rack before turning north around the open door leaf.
		{{-65, 372}, EStop::Panel}, {{28, 372}}, {{28, 480}}, {{200, 480}}, {{200, 0}}, {{-600, 0}},
		{{-600, 510}}, {{-717, 690}}, {{-717, 1160}}, {{-600, 1400}}, {{400, 1400}}, {{400, 3020}}
	};

	template <typename T>
	T* FindTagged(UWorld* World, const FName Tag)
	{
		T* Found = nullptr;
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (!It->ActorHasTag(Tag)) continue;
			if (Found) return nullptr;
			Found = *It;
		}
		return Found;
	}

	void SendKey(ATunaSweeperPlayerController& PC, FKey Key, EInputEvent Event)
	{
		PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.f : 1.f, 1));
	}

	FKey GetUnrelatedKey(ATunaSweeperPlayerController& PC, const TArray<FKey>& InteractionKeys)
	{
		const auto* Local = PC.GetLocalPlayer();
		const auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		const auto* Inventory = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Inventory.IA_Inventory"));
		if (Input && Inventory)
		{
			for (FKey Key : Input->QueryKeysMappedToAction(Inventory))
				if (Key.IsValid() && !InteractionKeys.Contains(Key)) return Key;
		}
		return InteractionKeys.Contains(EKeys::Y) ? EKeys::J : EKeys::Y;
	}

	bool DisplaysRadio(ATunaSweeperPlayerController& PC, int32 Cue)
	{
		auto* Hud = PC.GetGameHudWidget();
		auto* Row = Hud ? Hud->GetWidgetFromName(TEXT("TrainingRadioRow")) : nullptr;
		auto* Bubble = Hud ? Cast<UUserWidget>(Hud->GetWidgetFromName(TEXT("TrainingRadioBubble"))) : nullptr;
		auto* Text = Bubble ? Cast<UTextBlock>(Bubble->GetWidgetFromName(TEXT("BubbleText"))) : nullptr;
		const FName Key(*FString::Printf(TEXT("ui.training.radio.%02d"), Cue));
		const FText Expected = PC.GetGameInstance<UTunaSweeperGameInstance>()->ResolveLocalizedText(Key, FText::GetEmpty());
		return Row && Row->IsVisible() && Text && !Expected.IsEmpty() && Text->GetText().EqualTo(Expected);
	}

	class FWalkCourse : public IAutomationLatentCommand
	{
	public:
		explicit FWalkCourse(FAutomationTestBase* InTest) : Test(InTest) {}

		bool Update() override
		{
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Pawn = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			if (FPlatformTime::Seconds() - LastProgress > (Route.IsEmpty() || bAwaitingReturn ? 90. : 35.))
			{
				if (Pawn && Route.IsValidIndex(StopIndex)) ReportObstruction(*Pawn, Route[StopIndex].Position);
				return Fail(TEXT("Timed out waiting for the next walking or interaction checkpoint"));
			}
			if (!World) return false;
			auto* Game = World->GetGameInstance<UTunaSweeperGameInstance>();
			const FString Level = UGameplayStatics::GetCurrentLevelName(World);
			if (Level == TEXT("BunkerMap"))
			{
				if (!bAwaitingReturn) return Fail(TEXT("Returned to base before completing the hatch hold"));
				if (!Game || !Pawn) return false;
				Test->TestFalse(TEXT("Arrival at base restores the permanent inventory session"), Game->IsCombatTestSession());
				return true;
			}
			if (bAwaitingReturn || !PC || !Pawn || !Game) return false;
			if (Level != TEXT("TutorialResearchFacilityMap")) return Fail(FString::Printf(TEXT("Unexpected PIE map %s"), *Level));
			auto* Director = AVRTutorialDirector::Find(World);
			if (!Director) return false;
			const int32 Cue = Director->GetCurrentRadioNumber();
			Position = FVector2D(Pawn->GetActorLocation());
			if (Route.IsEmpty())
			{
				if (Cue == 0) return false;
				if (!Initialize(World, *Game, *Pawn)) return true;
			}
			if (!ObserveTraining(*World, *Game, *Pawn, PC->GetVRTrainingInputPrompt(), Cue)) return true;

			const FStop& Stop = Route[StopIndex];
			if (Stop.Action == EStop::FinishHold && ObserveFinalHold(*World, *Pawn, Cue)) return true;
			if (bAwaitingReturn) return false;
			if (Cue == 15) return Fail(TEXT("Extraction committed during an incomplete or interrupted hold"));
			if (Stop.Action == EStop::PartialHold && Hatch->GetCurrentHoldSeconds() >= .6f)
			{
				Advance();
				return false;
			}
			if (!WalkTo(*Pawn, Stop.Position)) return false;
			switch (Stop.Action)
			{
			case EStop::Walk:
				Advance();
				break;
			case EStop::ManualDoor:
			case EStop::Panel:
				return CheckGateInput(*PC, Stop.Action == EStop::Panel, Cue);
			case EStop::LeaveHatch:
				if (FVector2D::Distance(Position, FVector2D(Hatch->GetActorLocation())) > Hatch->GetExtractionRadius() &&
					Hatch->GetCurrentHoldSeconds() == 0.f)
				{
					Test->AddInfo(TEXT("Walking out of the hatch canceled the partial hold"));
					Advance();
				}
				break;
			default:
				break; // Hold position while the hatch ticks.
			}
			return false;
		}

	private:
		bool Initialize(UWorld* World, UTunaSweeperGameInstance& Game, ATunaSweeperTopDownCharacter& Pawn)
		{
			Door = FindTagged<ATunaSweeperDoorActor>(World, TEXT("VRTraining.Door"));
			Panel = FindTagged<AVRTutorialDoorPanel>(World, TEXT("VRTraining.RemotePanel"));
			PoweredDoor = FindTagged<ATunaSweeperSlidingDoorActor>(World, TEXT("VRTraining.RemoteDoor"));
			Hatch = FindTagged<ATunaSweeperExtractionPointActor>(World, TEXT("VRTraining.Hatch"));
			if (!Test->TestTrue(TEXT("The facility has one manual door, remote panel, powered gate and hatch"),
				Door.IsValid() && Panel.IsValid() && PoweredDoor.IsValid() && Hatch.IsValid())) return false;
			if (!Test->TestTrue(TEXT("PIE started an isolated training session"), Game.IsCombatTestSession()) ||
				!Test->TestNotNull(TEXT("The player has a vitals component"), Pawn.GetVitalsComponent()) ||
				!Test->TestEqual(TEXT("The training hatch requires four seconds"), Hatch->GetExtractionHoldSeconds(), 4.f)) return false;
			const auto& Vitals = Pawn.GetVitalsComponent()->GetVitalsState();
			if (!Test->TestTrue(TEXT("The player starts training with sixty percent food"),
				Vitals.MaxFood > 0.f && FMath::IsNearlyEqual(Vitals.Food, .6f * Vitals.MaxFood, 1.f))) return false;
			Route.Append(FacilityRoute, UE_ARRAY_COUNT(FacilityRoute));
			const FVector2D Center(Hatch->GetActorLocation());
			const float Radius = Hatch->GetExtractionRadius();
			Route.Add({Center - FVector2D(0, Radius - 60.f), EStop::PartialHold});
			Route.Add({Center - FVector2D(0, Radius + 95.f), EStop::LeaveHatch});
			Route.Add({Center, EStop::FinishHold});
			LastProgress = FPlatformTime::Seconds();
			return true;
		}

		bool ObserveTraining(UWorld& World, UTunaSweeperGameInstance& Game, ATunaSweeperTopDownCharacter& Pawn,
			const FVRTutorialInputPrompt& Prompt, int32 Cue)
		{
			const auto Occupied = [](const FTunaSweeperInventorySlot& Slot) { return !Slot.IsEmpty(); };
			if (Pawn.IsDead() || Pawn.IsSprinting() || Game.HasActiveLootContainer() ||
				Game.GetEquipmentSlots().ContainsByPredicate(Occupied) || Game.GetInventorySlots().ContainsByPredicate(Occupied) ||
				Game.GetUsableQuickSlots().ContainsByPredicate(Occupied) || Game.GetAuxiliaryBagSlots().ContainsByPredicate(Occupied))
			{
				Fail(TEXT("The walking player died, sprinted, opened loot, or acquired an item"));
				return false;
			}
			if (Cue == 4 || Cue == 6 || Cue == 8 || Cue == 13 || (Cue > 0 && Cue < LastRadio))
			{
				Fail(FString::Printf(TEXT("Unexpected reload, loot, quick-slot or stale radio %02d on the bypass route"), Cue));
				return false;
			}
			if (Cue > 0) LastRadio = Cue;
			bHeardExit |= Cue == 14;
			if ((Prompt.Kind == EVRTutorialInputKind::Sprint && Prompt.bRequired) ||
				(Prompt.Kind != EVRTutorialInputKind::None && Prompt.Kind != EVRTutorialInputKind::Interact &&
					Prompt.Kind != EVRTutorialInputKind::Sprint))
			{
				Fail(TEXT("Walking without a weapon or food activated a mandatory sprint, combat or item input"));
				return false;
			}
			for (TActorIterator<AVRTutorialRabbitEnemy> It(&World); It; ++It)
			{
				const bool bCompact = It->IsA<ACompactVRTutorialRabbitEnemy>();
				const int32 Index = bCompact ? 0 : 1;
				const FName ExpectedTag = bCompact ? TEXT("VRTraining.FirstEnemy.Live") : TEXT("VRTraining.SecondEnemy.Live");
				if (!It->ActorHasTag(ExpectedTag) || It->IsDead() || SeenRabbits[Index].IsStale() ||
					(SeenRabbits[Index].IsValid() && SeenRabbits[Index].Get() != *It))
				{
					Fail(FString::Printf(TEXT("Encounter %d produced an unexpected, dead or duplicate robot"), Index + 1));
					return false;
				}
				if (!SeenRabbits[Index].IsValid())
				{
					SeenRabbits[Index] = *It;
					Test->AddInfo(FString::Printf(TEXT("Encounter %d spawned while walking unarmed"), Index + 1));
				}
			}
			return true;
		}

		void ReportObstruction(const ATunaSweeperTopDownCharacter& Pawn, const FVector2D& Target) const
		{
			const auto* Capsule = Pawn.GetCapsuleComponent();
			const FVector Start = Capsule->GetComponentLocation();
			const FVector Offset(Target - FVector2D(Pawn.GetActorLocation()), 0.);
			FHitResult Hit;
			FString Obstruction = TEXT("clear");
			if (Pawn.GetWorld()->SweepSingleByChannel(Hit, Start, Start + Offset.GetClampedToMaxSize(150.),
				Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(-.5f),
				FCollisionQueryParams(SCENE_QUERY_STAT(VRTrainingWalkProbe), false, &Pawn),
				FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())))
			{
				Obstruction = FString::Printf(TEXT("%s/%s at %s, normal %s, %.1f cm"),
					Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("unknown"),
					*GetNameSafe(Hit.GetComponent()), *Hit.ImpactPoint.ToCompactString(), *Hit.ImpactNormal.ToCompactString(), Hit.Distance);
			}
			Test->AddInfo(FString::Printf(TEXT("Walking capsule %s, velocity %s, movement %s, toward-target sweep %s"),
				*Pawn.GetActorLocation().ToCompactString(), *Pawn.GetVelocity().ToCompactString(),
				*Pawn.GetCharacterMovement()->GetMovementName(), *Obstruction));
			for (const auto& Seen : SeenRabbits)
				if (const auto* Robot = Seen.Get())
					Test->AddInfo(FString::Printf(TEXT("%s at %s, %.1f cm from player"), *Robot->GetName(),
						*Robot->GetActorLocation().ToCompactString(), FVector::Dist2D(Pawn.GetActorLocation(), Robot->GetActorLocation())));
		}

		bool WalkTo(ATunaSweeperTopDownCharacter& Pawn, const FVector2D& Target)
		{
			const FVector2D Offset = Target - Position;
			const double Distance = Offset.Size();
			if (Distance < BestDistance - 5.)
			{
				BestDistance = Distance;
				LastProgress = FPlatformTime::Seconds();
			}
			if (Distance <= 18.) return true;
			Pawn.AddMovementInput(FVector(Offset / Distance, 0.), FMath::Clamp(Distance / 75., .28, 1.));
			return false;
		}

		enum class EKeyPhase { Ready, WrongPressed, WrongReleased, CorrectPressed, CorrectReleased, ManualDoorClosedAgain };

		bool CheckGateInput(ATunaSweeperPlayerController& PC, bool bPanel, int32 Cue)
		{
			const AActor* Target = bPanel ? static_cast<AActor*>(Panel.Get()) : static_cast<AActor*>(Door.Get());
			const auto& Prompt = PC.GetVRTrainingInputPrompt();
			const bool bTargetHint = Prompt.Kind == EVRTutorialInputKind::Interact &&
				Prompt.Interactable.IsValid() && Prompt.Interactable->GetOwner() == Target;
			const bool bOpened = bPanel ? PoweredDoor->GetDoorState() != ETunaSweeperSlidingDoorState::Closed : Door->IsOpen();
			const double GameTime = PC.GetWorld()->GetTimeSeconds();
			if (KeyPhase != EKeyPhase::Ready && GameTime - KeyEventTime < .08) return false;
			if (KeyPhase <= EKeyPhase::WrongReleased && bOpened) return Fail(TEXT("The gate opened without its mapped interaction key"));
			switch (KeyPhase)
			{
			case EKeyPhase::Ready:
				if (Cue != (bPanel ? 11 : 10) || !bTargetHint || Prompt.Keys.IsEmpty() || !DisplaysRadio(PC, Cue)) return false;
				if (!Prompt.bRequired) return Fail(TEXT("The nearby closed gate did not require its indicated key"));
				if (!bPanel && !SeenRabbits[0].IsValid()) return Fail(TEXT("Reached the manual door without the first encounter"));
				if (SeenRabbits[1].IsValid()) return Fail(TEXT("The second encounter started on the near side of the powered gate"));
				ExpectedKeys = Prompt.Keys;
				CorrectKey = ExpectedKeys[0];
				WrongKey = GetUnrelatedKey(PC, ExpectedKeys);
				if (ExpectedKeys.Contains(WrongKey) || !CorrectKey.IsValid()) return Fail(TEXT("Unable to select distinct interaction and unrelated keys"));
				SendKey(PC, WrongKey, IE_Pressed);
				KeyPhase = EKeyPhase::WrongPressed;
				break;
			case EKeyPhase::WrongPressed:
				SendKey(PC, WrongKey, IE_Released);
				KeyPhase = EKeyPhase::WrongReleased;
				break;
			case EKeyPhase::WrongReleased:
				if (!bTargetHint || !Prompt.bRequired || ExpectedKeys != Prompt.Keys || PC.IsInventoryUiOpen() || Cue != (bPanel ? 11 : 10))
					return Fail(TEXT("An unrelated key opened the inventory or changed the gate's input hint"));
				SendKey(PC, CorrectKey, IE_Pressed);
				KeyPhase = EKeyPhase::CorrectPressed;
				break;
			case EKeyPhase::CorrectPressed:
				SendKey(PC, CorrectKey, IE_Released);
				KeyPhase = EKeyPhase::CorrectReleased;
				break;
			case EKeyPhase::CorrectReleased:
				if (!bOpened || bTargetHint) return false;
				Test->AddInfo(FString::Printf(TEXT("%s ignored %s, opened with %s and cleared its input hint"),
					bPanel ? TEXT("Powered gate at the remote panel") : TEXT("Manual door"),
					*WrongKey.ToString(), *CorrectKey.ToString()));
				if (!bPanel)
				{
					Door->ToggleDoor();
					KeyPhase = EKeyPhase::ManualDoorClosedAgain;
					break;
				}
				KeyPhase = EKeyPhase::Ready;
				Advance();
				break;
			case EKeyPhase::ManualDoorClosedAgain:
				if (GameTime - KeyEventTime < .5) return false;
				if (bOpened || bTargetHint || Cue == 10)
					return Fail(TEXT("Closing the manual door reactivated the completed door lesson"));
				Test->AddInfo(TEXT("Closing the manual door kept its radio and required input cleared"));
				Door->ToggleDoor();
				KeyPhase = EKeyPhase::Ready;
				Advance();
				break;
			}
			KeyEventTime = GameTime;
			return false;
		}

		bool ObserveFinalHold(UWorld& World, ATunaSweeperTopDownCharacter& Pawn, int32 Cue)
		{
			const float Hold = Hatch->GetCurrentHoldSeconds();
			const double Now = World.GetTimeSeconds();
			if (!SeenRabbits[0].IsValid() || !SeenRabbits[1].IsValid() || !bHeardExit)
				return Fail(TEXT("The exit must offer hatch guidance while both bypassed robots remain alive"));
			if (Cue == 15)
			{
				const double Duration = Now - FinalHoldStart;
				const double Tolerance = FMath::Max(.12, 2. * World.GetDeltaSeconds());
				if (!bHitDuringHold || !FMath::IsNearlyEqual(Duration, 4., Tolerance))
					return Fail(FString::Printf(TEXT("Final radio arrived after %.3f seconds of the new hold"), Duration));
				if (!World.IsPaused() || !Pawn.IsDamageInvulnerable()) return Fail(TEXT("The completed hatch did not protect the final radio"));
				Test->AddInfo(FString::Printf(TEXT("The hatch completed after %.3f seconds with both robots alive"), Duration));
				bAwaitingReturn = true;
				LastProgress = FPlatformTime::Seconds();
				return false;
			}
			if (Hold < PreviousHold) return Fail(TEXT("The uninterrupted hatch countdown reset before completion"));
			if (Hold > 0.f && PreviousHold == 0.f) FinalHoldStart = Now - Hold;
			PreviousHold = Hold;
			if (!bHitDuringHold && Hold >= 1.f)
			{
				const float Health = Pawn.GetVitalsComponent()->GetVitalsState().Health;
				if (Pawn.TakeDamage(1.f, FDamageEvent(), nullptr, nullptr) <= 0.f || Pawn.GetVitalsComponent()->GetVitalsState().Health >= Health)
					return Fail(TEXT("A one-point damage event did not reach the player during the hold"));
				bHitDuringHold = true;
			}
			return false;
		}

		void Advance()
		{
			++StopIndex;
			BestDistance = TNumericLimits<double>::Max();
			LastProgress = FPlatformTime::Seconds();
		}

		bool Fail(const FString& Why) const
		{
			const FString Target = Route.IsValidIndex(StopIndex) ? Route[StopIndex].Position.ToString() : TEXT("PIE startup");
			Test->AddError(FString::Printf(TEXT("%s (checkpoint %d at %s, player %s, last radio %02d, input phase %d)"),
				*Why, StopIndex, *Target, *Position.ToString(), LastRadio, static_cast<int32>(KeyPhase)));
			return true; // Finish the latent command so PIE and the save override get cleaned up.
		}

		FAutomationTestBase* Test;
		TArray<FStop> Route;
		TWeakObjectPtr<ATunaSweeperDoorActor> Door;
		TWeakObjectPtr<AVRTutorialDoorPanel> Panel;
		TWeakObjectPtr<ATunaSweeperSlidingDoorActor> PoweredDoor;
		TWeakObjectPtr<ATunaSweeperExtractionPointActor> Hatch;
		TWeakObjectPtr<AVRTutorialRabbitEnemy> SeenRabbits[2];
		FVector2D Position = FVector2D::ZeroVector;
		int32 StopIndex = 0;
		int32 LastRadio = 0;
		double LastProgress = FPlatformTime::Seconds();
		double BestDistance = TNumericLimits<double>::Max();
		EKeyPhase KeyPhase = EKeyPhase::Ready;
		TArray<FKey> ExpectedKeys;
		FKey WrongKey, CorrectKey;
		double KeyEventTime = 0.;
		double FinalHoldStart = 0.;
		float PreviousHold = 0.f;
		bool bHitDuringHold = false;
		bool bHeardExit = false;
		bool bAwaitingReturn = false;
	};

	class FRestoreSaveDirectory : public IAutomationLatentCommand
	{
	public:
		bool Update() override
		{
			if (GEditor->PlayWorld) return false;
			TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(FString());
			return true;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRTrainingUnarmedWalkTest, "TunaSweeper.Tutorial.VRTraining.UnarmedWalkPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVRTrainingUnarmedWalkTest::RunTest(const FString&)
{
	const FString Map = FPaths::ProjectContentDir() / TEXT("Maps/TutorialResearchFacilityMap.umap");
	if (!TestTrue(TEXT("Load the authored training map"), FEditorFileUtils::LoadMap(Map, false, true))) return false;
	const FString TestSaves = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense") /
		(TEXT("VRTrainingWalk_") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
	if (!TestTrue(TEXT("Use a unique training save directory"), TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(TestSaves))) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(VRTrainingBypass::FWalkCourse(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(VRTrainingBypass::FRestoreSaveDirectory());
	return true;
}

#endif
