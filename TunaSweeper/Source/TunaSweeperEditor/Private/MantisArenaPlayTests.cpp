#if WITH_DEV_AUTOMATION_TESTS

#include "ArenaCapture.h"
#include "ArenaPassageTest.h"
#include "BossTest/MantisArena.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/HUD.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "TunaSweeperCollisionChannels.h"
#include "Weapon/TunaSweeperWeapon.h"

namespace MantisTests
{
	using EPhase = AMantisBoss::EPhase;

	enum class EStep
	{
		Entry, Passage, Threshold, Approach, Roar, Front, Portrait, Armor, Windup, Rush, Clash, Covered, Blocked,
		Flank, Volley, Pearl, Bubbles, Burst, Dodge, DirectHit, FarmingDash, SecondLure, OtherPillar, Collapse, SeaGate, ApproachChest, Reward, Return, Respawn
	};

	class FPlay final : public IAutomationLatentCommand
	{
	public:
		explicit FPlay(FAutomationTestBase* InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds()-Start > 75.)
			{
				Test->AddError(FString::Printf(TEXT("Mantis PIE timed out at step %d"), int32(Step)));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			if (!World || World->GetTimeSeconds() < NextTime) return false;
			auto* Mode = World->GetAuthGameMode<AMantisArenaMode>();
			auto* PC = World->GetFirstPlayerController();
			auto* Player = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			auto* GI = World->GetGameInstance<UTunaSweeperGameInstance>();
			if (!Test->TestTrue(TEXT("Isolated mantis encounter and player"),
				Mode && IsValid(Mode->Boss) && Player && GI && GI->IsCombatTestSession())) return true;
			ArenaCapture::ApplyViewOverrides(*PC);
			auto* Boss = Mode->Boss.Get();
			auto Visible = [&](FName Name)
			{
				for (auto* Component : TInlineComponentArray<UPrimitiveComponent*>(Boss))
					if (Component->GetFName()==Name) return Component->IsVisible();
				return false;
			};
			const auto Health = [Player]() { return Player->GetVitalsComponent()->GetVitalsState().Health; };
			const auto Key = [PC](FKey Button, EInputEvent Event)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Button, Event, Event == IE_Released ? 0.f : 1.f, 1));
			};
			const auto Face = [Player](FVector Target)
			{
				Player->SetActorRotation((Target-Player->GetActorLocation()).GetSafeNormal2D().Rotation());
				Player->SetAimWorldPoint(Target);
			};
			const auto Capture = [](const TCHAR* File)
			{
				if (FApp::CanEverRender()) ArenaCapture::Save(TEXT("Mantis"), File);
			};
			const auto CheckKit = [&]()
			{
				FTunaSweeperItemInstance Gun;
				FTunaSweeperItemDefinition Def;
				Test->TestTrue(TEXT("Assault rifle and full magazine"), Player->GetEquippedWeapon() &&
					GI->TryGetEquipmentWeaponSlotItem(1,Gun,Def) && Gun.ItemId == 1002 &&
					Gun.LoadedAmmoCount == 30 && Gun.LoadedAmmoItemId == 2002);
				TArray<FTunaSweeperItemStack> Items;
				GI->GetPlayerInventoryItems(Items);
				int32 Rounds = 0;
				for (const auto& Item : Items)
				{
					if (Item.ItemId == INDEX_NONE) continue;
					Test->TestEqual(TEXT("Only rifle rounds in the pack"), Item.ItemId, 2002);
					Rounds += Item.Quantity;
				}
				Test->TestEqual(TEXT("Reserve rounds"), Rounds, 170);
			};
			// Advance only the encounter. Input, projectiles, camera, HUD and all
			// collision queries run in the actual PIE world on its normal clock.
			const auto Until = [&](EPhase Next)
			{
				for (int32 i = 0; i < 175 && Boss->GetPhase() != Next; ++i) Boss->Tick(.05f);
				return Test->TestTrue(FString::Printf(TEXT("Reached phase %d"), int32(Next)), Boss->GetPhase() == Next);
			};
			const auto Lure = [&](const FVector& Pillar)
			{
				Player->SetActorLocation(Pillar + (Pillar-Boss->GetActorLocation()).GetSafeNormal2D()*265);
				Face(Boss->GetActorLocation());
			};
			const auto AimFromSide = [&](double Sign)
			{
				const FVector Pearl = Boss->GetPearlLocation();
				Player->SetActorLocation(FVector(Pearl.X-490, Pearl.Y-395*Sign, 100));
				Face(Pearl);
			};
			const auto Trace = [&](FVector Target)
			{
				const FVector From = Player->GetActorLocation() + FVector(0,0,15);
				FHitResult Hit;
				World->LineTraceSingleByChannel(Hit, From, Target, TunaSweeperCollisionChannels::Projectile,
					FCollisionQueryParams(NAME_None, false, Player));
				return Hit;
			};
			const auto Portrait = [&](const FVector& Eye, const FVector& Look, float FieldOfView)
			{
				const FTransform Frame = Boss->GetActorTransform();
				const FVector Position = Frame.TransformPosition(Eye);
				CloseUp = World->SpawnActor<ACameraActor>(Position, (Frame.TransformPosition(Look)-Position).Rotation());
				CloseUp->GetCameraComponent()->SetConstraintAspectRatio(false);
				CloseUp->GetCameraComponent()->SetFieldOfView(FieldOfView);
				PC->SetViewTarget(CloseUp.Get());
			};
			float Delay = .55f;
			switch (Step)
			{
			case EStep::Entry:
			{
				CheckKit();
				Capture(TEXT("Entry.png"));
				Test->TestTrue(TEXT("Cove entry dims the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),.18f));
				Test->TestFalse(TEXT("Safe beside the ladder"), Boss->IsAwake());
				Test->TestEqual(TEXT("Starts with full armor health"), Boss->GetHealthFraction(), 1.f);
				Test->TestTrue(TEXT("Starts at sea cave landing"), Player->GetActorLocation().X < -3500);
				TArray<AActor*> Ladders;
				UGameplayStatics::GetAllActorsWithTag(World, TEXT("TideLadder"), Ladders);
				if (Test->TestEqual(TEXT("One ladder on the dry landing"), Ladders.Num(), 1))
				{
					Test->TestTrue(TEXT("Spawn beside the ladder"),
						FVector::Dist2D(Player->GetActorLocation(), Ladders[0]->GetActorLocation()) < 450.);
				}
				TArray<AActor*> Crabs;
				UGameplayStatics::GetAllActorsWithTag(World,TEXT("TideCrab"),Crabs);
				for (AActor* Crab : Crabs)
				{
					auto* Shell = Crab->FindComponentByClass<UPoseableMeshComponent>();
					if (!Test->TestNotNull(TEXT("Crab uses an animated shell"), Shell)) continue;
					Test->TestTrue(TEXT("Shore life is decorative"),!Shell->IsCollisionEnabled());
					if (Crab->GetActorLocation().X < -3200.)
						LandingCrabs.Add(Shell,Shell->GetComponentLocation());
				}
				Test->TestTrue(TEXT("Local shore life beside the ladder"), LandingCrabs.Num() >= 2);
				TArray<AActor*> Pillars;
				UGameplayStatics::GetAllActorsWithTag(World, TEXT("MirePillar"), Pillars);
				if (!Test->TestEqual(TEXT("Two sea stacks"), Pillars.Num(), 2)) return true;
				for (auto* Stack : Pillars)
				{
					const FVector Point = Stack->GetActorLocation();
					(Point.Y < 0. ? Left : Right) = FVector(Point.X, Point.Y, 100);
				}
				const auto* Capsule = Player->GetCapsuleComponent();
				const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
				const FVector Path[] = {{-3660,640,114},{-3200,635,114},{-2640,419,114},
					{-2120,170,114},{-1670,0,114},{-960,0,114}};
				for (int32 i = 1; i < UE_ARRAY_COUNT(Path); ++i)
				{
					FHitResult Hit;
					Test->TestFalse(TEXT("Full capsule fits through curving approach"), World->SweepSingleByChannel(
						Hit, Path[i-1], Path[i], FQuat::Identity, ECC_Pawn, Shape, FCollisionQueryParams(NAME_None,false,Player)));
				}
				Boss->SetActorTickEnabled(false);
				PC->SetIgnoreLookInput(true);
				Player->SetActorLocation(FVector(-2120,170,100));
				Boss->Tick(7.f);
				Test->TestFalse(TEXT("Passage remains safe"), Boss->IsAwake());
				break;
			}
			case EStep::Passage:
				Capture(TEXT("Passage.png"));
				Player->SetActorLocation(FVector(-1240,0,100));
				Face(Boss->GetActorLocation());
				Boss->Tick(1.f);
				Test->TestFalse(TEXT("Looking into the cove is safe"), Boss->IsAwake());
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, false);
				Delay = 1.55f;
				break;
			case EStep::Threshold:
			{
				int32 Moved = 0;
				for (const auto& Entry : LandingCrabs)
				{
					if (auto* Shell = Entry.Key.Get())
					{
						const FVector Here = Shell->GetComponentLocation();
						Test->TestTrue(TEXT("Walking crab stays on the rock"),FMath::Abs(Here.Z)<1.);
						if (FVector::Dist2D(Entry.Value,Here)>3.) ++Moved;
						Test->TestTrue(TEXT("Contact shade follows the walking shell"),
							Shell->GetAttachChildren().ContainsByPredicate([Here](const USceneComponent* Component)
							{
								return Component && FVector::Dist(Here,Component->GetComponentLocation())<3.;
							}));
					}
				}
				Test->TestTrue(TEXT("Crabs sidestep on their own"),Moved>=2);
				Capture(TEXT("Threshold.png"));
				Player->SetActorLocation(FVector(-1110,0,100));
				Boss->Tick(.64f);
				Test->TestFalse(TEXT("Rockfall precedes the first steps"),Boss->IsAwake());
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, true);
				Boss->Tick(.99f);
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, true);
				Test->TestTrue(TEXT("The mantis walks from the far bank without attacking"),
					Boss->GetPhase() == EPhase::Rise && Boss->GetActorLocation().X > 820. &&
					Boss->GetActorLocation().X < 1050. && Boss->GetActorLocation().Z == 0. && Health() == 100.f);
				Delay = .62f;
				break;
			}
			case EStep::Approach:
				Capture(TEXT("Approach.png"));
				Test->TestTrue(TEXT("Cove seal restores the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),1.f));
				Player->SetActorLocation(FVector(-830,0,100));
				Face(Boss->GetActorLocation());
				Boss->Tick(.89f);
				Test->TestTrue(TEXT("Boss reaches its dry fighting position"),
					Boss->GetPhase() == EPhase::Roar && FMath::IsNearlyEqual(Boss->GetActorLocation().X,470.,1.));
				ArenaTests::StartRoar(*Test, *Mode, .08f);
				Delay = .13f;
				break;
			case EStep::Roar:
				Capture(TEXT("Roar.png"));
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, true);
				ArenaTests::FinishRoar(*Test, *Mode);
				Test->TestTrue(TEXT("Tracking starts after a harmless roar"),
					Boss->GetPhase() == EPhase::Track && Health() == 100.f);
				Delay = 1.6f;
				break;
			case EStep::Front:
				Capture(TEXT("Mantis.png"));
				Portrait(FVector(1160,786,918), FVector(0,-48,189), 49.f);
				break;
			case EStep::Portrait:
				Capture(TEXT("Portrait.png"));
				PC->SetViewTarget(Mode->ArenaCamera);
				CloseUp->Destroy();
				Key(EKeys::RightMouseButton, IE_Pressed);
				Key(EKeys::LeftMouseButton, IE_Pressed);
				Delay = .28f;
				break;
			case EStep::Armor:
				Key(EKeys::LeftMouseButton, IE_Released);
				Test->TestTrue(TEXT("Rifle fires through player input"), GI->GetWeaponLoadedAmmoCount(1) < 30);
				Test->TestTrue(TEXT("Body has projectile collision"),
					Trace(Boss->GetActorLocation()+FVector(0,0,125)).GetActor() == Boss);
				Lure(Right);
				if (!Until(EPhase::Windup)) return true;
				Boss->Tick(.76f);
				HealthBefore = Health();
				Delay = .82f;
				break;
			case EStep::Windup:
				Capture(TEXT("Warning.png"));
				Test->TestTrue(TEXT("The charge displaces sand without painting a lane"),
					Visible(TEXT("GroundMotion")) && !Visible(TEXT("ChargeLane")));
				Test->TestEqual(TEXT("Closed armor rejects rifle shots"), Boss->GetHealthFraction(), 1.f);
				if (!Until(EPhase::Dash)) return true;
				Boss->Tick(.13f);
				Delay = .25f;
				break;
			case EStep::Rush:
				Capture(TEXT("Rush.png"));
				if (!Until(EPhase::Clash)) return true;
				Boss->Tick(.115f);
				Delay = .23f;
				break;
			case EStep::Clash:
				Capture(TEXT("Impact.png"));
				Test->TestFalse(TEXT("Protected while opening"), Boss->IsExposed());
				Test->TestEqual(TEXT("Cover absorbs the punch"), Health(), HealthBefore);
				if (!Until(EPhase::Exposed)) return true;
				Boss->Tick(.24f);
				Face(Boss->GetPearlLocation());
				break;
			case EStep::Covered:
			{
				Capture(TEXT("Exposed.png"));
				if (FApp::CanEverRender())
					Test->TestTrue(TEXT("Pearl and player share a close firing view"),
						ArenaCapture::InFiringView(*PC,Player->GetActorLocation(),Boss->GetPearlLocation()));
				const FHitResult Hit = Trace(Boss->GetPearlLocation());
				Test->TestTrue(TEXT("Pillar is real ballistic cover"), Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MirePillar")));
				Magazine = GI->GetWeaponLoadedAmmoCount(1);
				Key(EKeys::LeftMouseButton, IE_Pressed);
				Delay = .25f;
				break;
			}
			case EStep::Blocked:
				Key(EKeys::LeftMouseButton, IE_Released);
				Test->TestTrue(TEXT("Fired from cover"), GI->GetWeaponLoadedAmmoCount(1) < Magazine);
				break;
			case EStep::Flank:
				Test->TestEqual(TEXT("Can't shoot through the sea stack"), Boss->GetHealthFraction(), 1.f);
				AimFromSide(1.);
				Magazine = GI->GetWeaponLoadedAmmoCount(1);
				Key(EKeys::LeftMouseButton, IE_Pressed);
				Delay = .48f;
				break;
			case EStep::Volley:
				Capture(TEXT("Shot.png"));
				Key(EKeys::LeftMouseButton, IE_Released);
				Key(EKeys::RightMouseButton, IE_Released);
				Test->TestTrue(TEXT("Fired from the flank"), GI->GetWeaponLoadedAmmoCount(1) < Magazine);
				Portrait(FVector(1270,537,1000), FVector(194,-50,177), 54.f);
				Delay = .8f;
				break;
			case EStep::Pearl:
				Capture(TEXT("Pearl.png"));
				PC->SetViewTarget(Mode->ArenaCamera);
				CloseUp->Destroy();
				Test->TestTrue(TEXT("Live rifle projectile hit exposed pearl"), Boss->GetHealthFraction() < 1.f);
				if (!Until(EPhase::Drum)) return true;
				Test->TestFalse(TEXT("Shell closes after the firing window"), Boss->IsExposed());
				Player->SetActorLocation(FVector(-680,-107,100));
				Face(Boss->GetActorLocation());
				Boss->Tick(.36f);
				Player->SetActorLocation(FVector(-735,236,100));
				HealthBefore = Health();
				Boss->Tick(.66f);
				break;
			case EStep::Bubbles:
				Capture(TEXT("Bubbles.png"));
				Test->TestTrue(TEXT("Bubbles cast shadows instead of target discs"),Visible(TEXT("GroundMotion")) &&
					!Visible(TEXT("Ring0")) && !Visible(TEXT("Ring1")) && !Visible(TEXT("Ring2")));
				Boss->Tick(.25f);
				Test->TestEqual(TEXT("Moving away avoids the first burst"), Health(), HealthBefore);
				Test->TestTrue(TEXT("Evading a burst gives no player hit cue"),
					PC->GetHUD() && !PC->GetHUD()->PostRenderedActors.Contains(Player));
				Boss->Tick(.62f);
				Test->TestTrue(TEXT("Staying at the second location hurts"), Health() < HealthBefore);
				Test->TestTrue(TEXT("Bubble damage gives a player hit cue on the arena HUD"),
					PC->GetHUD() && PC->GetHUD()->bShowOverlays && PC->GetHUD()->PostRenderedActors.Contains(Player));
				Delay = .22f;
				break;
			case EStep::Burst:
				Capture(TEXT("Burst.png"));
				Player->SetActorLocation(FVector(-840,0,100));
				HealthBefore = Health();
				if (!Until(EPhase::Windup)) return true;
				Test->TestEqual(TEXT("Third bubble stays at its original location"), Health(), HealthBefore);
				Boss->Tick(.55f);
				Player->SetActorLocation(FVector(-800,456,100));
				break;
			case EStep::Dodge:
				Capture(TEXT("Dodge.png"));
				if (!Until(EPhase::Clash)) return true;
				Test->TestEqual(TEXT("Moving after lock evades the whole dash"), Health(), HealthBefore);
				Boss->Tick(.52f);
				Test->TestTrue(TEXT("A missed punch cannot expose the pearl"), Boss->GetPhase() == EPhase::Recoil);
				Player->SetActorLocation(FVector(-1190,0,100));
				Player->SetActorLocation(FVector(-1700,0,100),true);
				Boss->Tick(.1f);
				Test->TestTrue(TEXT("Backtracking cannot reset shell damage"),
					Player->GetActorLocation().X > -1455 && Boss->IsAwake() && Boss->GetHealthFraction() < 1.f);
				Test->TestTrue(TEXT("Farming on the next isolated attempt"),GI->SetActiveSaveSlotDifficultyStage(1,false));
				Mode->ReturnToHub();
				break;
			case EStep::DirectHit:
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, false);
				Test->TestEqual(TEXT("Restart restores shell health"), Boss->GetHealthFraction(), 1.f);
				Boss->SetActorTickEnabled(false);
				PC->SetIgnoreLookInput(true);
				Player->SetActorLocation(FVector(-810,0,100));
				// Keep enough health to measure four consecutive hits on any difficulty.
				Player->GetVitalsComponent()->SetMaxVitals(300.f, 100.f, 100.f, true);
				HealthBefore = Health();
				if (!Until(EPhase::Windup)) return true;
				Test->TestTrue(TEXT("Farming retains the charge lane"),Visible(TEXT("ChargeLane")) && !Visible(TEXT("GroundMotion")));
				Boss->Tick(.65f);
				Delay = .56f;
				break;
			case EStep::FarmingDash:
				Capture(TEXT("FarmingDash.png"));
				Boss->Tick(1.41f);
				Test->TestTrue(TEXT("An unprotected hit registers even across a long frame"), Health() < HealthBefore);
				if (!Until(EPhase::Drum)) return true;
				for (int32 i = 0; i < 3; ++i)
				{
					HealthBefore = Health();
					if (i==0)
					{
						Boss->Tick(.61f);
						Test->TestTrue(TEXT("Farming retains bubble guides"),Visible(TEXT("Ring0")));
					}
					Boss->Tick(i == 0 ? .66f : .57f);
					Test->TestTrue(TEXT("Each drum beat causes its own detonation"), Health() < HealthBefore);
				}
				Test->TestTrue(TEXT("Retry on normal"),GI->SetActiveSaveSlotDifficultyStage(2,false));
				Mode->ReturnToHub();
				break;
			case EStep::SecondLure:
				Boss->SetActorTickEnabled(false);
				PC->SetIgnoreLookInput(true);
				Lure(Left);
				if (!Until(EPhase::Exposed)) return true;
				AimFromSide(-1.);
				Delay = 1.4f;
				break;
			case EStep::OtherPillar:
			{
				Capture(TEXT("Left.png"));
				const FHitResult Hit = Trace(Boss->GetPearlLocation());
				if (!Test->TestTrue(TEXT("Left pillar also exposes a shootable pearl"), Hit.GetActor() == Boss)) return true;
				const FVector Direction = (Boss->GetPearlLocation()-Player->GetActorLocation()).GetSafeNormal();
				UGameplayStatics::ApplyPointDamage(Boss, 1200.f, Direction, Hit, PC, Player, nullptr);
				Test->TestTrue(TEXT("Finishing blow defeats the boss"), Boss->IsDefeated());
				Test->TestEqual(TEXT("Defeat empties health"), Boss->GetHealthFraction(), 0.f);
				Boss->Tick(1.07f);
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, false);
				Test->TestTrue(TEXT("Defeated mantis settles on the bedrock"),
					!Boss->IsHidden() && FMath::IsNearlyZero(Boss->GetActorLocation().Z));
				Delay = .24f;
				break;
			}
			case EStep::Collapse:
				Capture(TEXT("Collapse.png"));
				// The final pose must stop the actor's own tick, not just rely
				// on the test having disabled automatic advancement at entry.
				Boss->SetActorTickEnabled(true);
				Boss->Tick(.63f);
				ArenaTests::CheckRemains(*Test, *Boss);
				Player->SetActorLocation(FVector(1070,-76,100));
				Delay = 2.1f;
				break;
			case EStep::SeaGate:
				Capture(TEXT("SeaGate.png"));
				Test->TestTrue(TEXT("Cove victory dims the sight"), FMath::IsNearlyEqual(Mode->GetArenaLaserIntensity(),.18f));
				ArenaTests::CheckRemains(*Test, *Boss);
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, false);
				ArenaTests::CheckDrop(*Test,*PC,*Mode->Bounty);
				break;
			case EStep::ApproachChest:
				ArenaTests::Approach(*Test,*PC,*Mode->Bounty);
				Delay = 1.15f;
				break;
			case EStep::Reward:
				Capture(TEXT("Reward.png"));
				ArenaTests::CheckOpen(*Test,*PC,*Mode->Bounty);
				ArenaTests::CheckRemains(*Test,*Boss);
				Key(EKeys::Home, IE_Pressed);
				break;
			case EStep::Return:
				Test->TestTrue(TEXT("The previous coffer is gone"),Mode->Bounty->IsHidden() && !Mode->Bounty->IsOpen());
				Key(EKeys::Home, IE_Released);
				Test->TestTrue(TEXT("Home returns to the landing"), Player->GetActorLocation().X < -3500);
				Test->TestFalse(TEXT("Home resets the boss"), Boss->IsAwake());
				CheckKit();
				Player->SetActorLocation(FVector(-1110,0,100));
				Boss->Tick(.83f);
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, true);
				UGameplayStatics::ApplyDamage(Player, 10000.f, nullptr, Boss, nullptr);
				Test->TestTrue(TEXT("Simulated death"), Player->IsDead());
				break;
			case EStep::Respawn:
				ArenaTests::CheckPassage(*Test, Player->GetCapsuleComponent(), 266.f, false);
				Test->TestTrue(TEXT("Death respawns a healthy player at the landing"),
					!Player->IsDead() && Health() > 0 && Player->GetActorLocation().X < -3500);
				Test->TestTrue(TEXT("Fresh encounter after death"), !Boss->IsAwake() && Boss->GetHealthFraction() == 1.f);
				CheckKit();
				return true;
			}
			NextTime = World->GetTimeSeconds() + Delay;
			Step = EStep(int32(Step)+1);
			return false;
		}

	private:
		FAutomationTestBase* Test;
		EStep Step = EStep::Entry;
		double Start = FPlatformTime::Seconds();
		double NextTime = 1.5;
		FVector Left = FVector::ZeroVector;
		FVector Right = FVector::ZeroVector;
		TWeakObjectPtr<ACameraActor> CloseUp;
		TMap<TWeakObjectPtr<UPoseableMeshComponent>, FVector> LandingCrabs;
		float HealthBefore = 0.f;
		int32 Magazine = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMantisArenaPlay, "TunaSweeper.MantisArena.Play",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMantisArenaPlay::RunTest(const FString& Parameters)
{
	if (!GEditor || GEditor->PlayWorld ||
		!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/MantisBossTest.umap"), false, true)) return false;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(MantisTests::FPlay(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
