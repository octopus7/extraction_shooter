#if WITH_DEV_AUTOMATION_TESTS
#include "Interaction/WallJibSeat.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Subsystem/TunaSweeperInteractionSubsystem.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperVehicleDismountWidget.h"
#include "Vehicle/TunaSweeperATVRiderAnimInstance.h"

namespace WallJibSeatTest
{
	enum class EStep { Approach, PressF, Sitting, CheckEarlyX, Raised, Lowering, OnFoot, Walk, Cleanup };

	class FRide : public IAutomationLatentCommand
	{
	public:
		explicit FRide(FAutomationTestBase* InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() - Started > 50.0)
			{
				Test->AddError(FString::Printf(TEXT("Wall jib ride timed out at step %d"), int32(Step)));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Player = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			if (!Player || !Game) return false;
			if (!Seat.IsValid())
			{
				for (TActorIterator<AWallJibSeat> It(World); It; ++It) { Seat = *It; break; }
				if (!Test->TestNotNull(TEXT("Gameplay map contains the wall jib"), Seat.Get())) return true;
			}
			const float Now = World->GetTimeSeconds();
			const auto Key = [PC](const FKey& K, EInputEvent Event)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, Event, Event == IE_Released ? 0.f : 1.f, 1));
			};
			auto* Mount = Seat->SeatSurface.Get();
			auto* Mesh = Player->GetMesh();
			auto* Movement = Player->GetCharacterMovement();
			const auto* Capsule = Player->GetCapsuleComponent();
			switch (Step)
			{
			case EStep::Approach:
				if (Now < 0.4f) return false;
				Test->TestTrue(TEXT("Wall bracket, separate arm, and chair have saved meshes"),
					Seat->WallMount->GetStaticMesh() && Seat->JibArm->GetStaticMesh() && Seat->Chair->GetStaticMesh());
				Test->TestTrue(TEXT("Chair parks at normal boarding height"),
					FMath::IsNearlyEqual(Mount->GetComponentLocation().Z - Seat->GetActorLocation().Z, 48.0, 0.5));
				Player->SetActorLocation(Seat->GroundExit->GetComponentLocation() + FVector::UpVector *
					(Capsule->GetScaledCapsuleHalfHeight() + 3.0), false, nullptr, ETeleportType::TeleportPhysics);
				break;
			case EStep::PressF:
			{
				auto* Interactions = World->GetSubsystem<UTunaSweeperInteractionSubsystem>();
				// At PIE startup the HUD finishes closing inventory panels on its own Slate ticks.
				// The normal mount interaction correctly stays unavailable until that transition ends.
				if (Interactions->GetFocusedInteractable() != Mount)
				{
					auto* Hud = PC->GetGameHudWidget();
					if (FParse::Param(FCommandLine::Get(), TEXT("nullrhi")) && Hud && PC->IsInventoryUiOpen() &&
						Hud->GetHudMode() == ETunaSweeperHudMode::None)
					{
						// NullRHI does not paint the PIE viewport. Advance the real HUD's transition.
						Hud->TakeWidget()->Tick(Hud->GetCachedGeometry(), FPlatformTime::Seconds(), World->GetDeltaSeconds());
					}
					if (Now - Since < 6.0f) return false;
					Test->AddError(FString::Printf(TEXT("No walk-up F focus after 6 s: distance=%.1f cm grounded=%d inventory=%d movementIgnored=%d canMount=%d focus=%s"),
						FVector::Dist2D(Player->GetActorLocation(), Mount->GetComponentLocation()), Movement->IsMovingOnGround(),
						PC->IsInventoryUiOpen(), PC->IsMoveInputIgnored(), Mount->CanMount(Player), *GetNameSafe(Interactions->GetFocusedInteractable())));
					return true;
				}
				const FText SitLabel = Game->ResolveLocalizedText(TEXT("ui.interaction.sit"), FText::GetEmpty());
				Test->TestTrue(TEXT("Boarding marker resolves the localized sit label"),
					!SitLabel.IsEmpty() && Mount->GetInteractionDisplayName().EqualTo(SitLabel));
				OriginalAnim = Mesh->GetAnimClass();
				OriginalView = PC->GetViewTarget();
				OriginalCollision = Capsule->GetCollisionEnabled();
				OriginalMode = Movement->MovementMode;
				Magazine = Game->GetWeaponLoadedAmmoCount(1);
				Key(EKeys::F, IE_Pressed);
				break;
			}
			case EStep::Sitting:
				if (Now - Since < 0.09f) return false;
				Key(EKeys::F, IE_Released);
				if (!Test->TestTrue(TEXT("F boards the real controlled character and starts the arm"),
					Mount->GetRider() == Player && Seat->RideState == EWallJibSeatState::Raising)) return true;
				Test->TestTrue(TEXT("Existing lift posture drives the original skeletal mesh"),
					Mesh->GetAnimClass() == UTunaSweeperLiftChairAnimInstance::StaticClass() &&
					FVector::Dist(Mesh->GetSocketLocation(TEXT("pelvis")), Mount->GetComponentLocation()) < 15.0);
				Test->TestTrue(TEXT("Character movement is disabled and the seat stays upright"),
					Movement->MovementMode == MOVE_None && Mount->GetUpVector().Equals(FVector::UpVector, 0.001));
				CheckHud(World, Game, false);
				Key(EKeys::X, IE_Pressed);
				Key(EKeys::W, IE_Pressed);
				Key(EKeys::LeftMouseButton, IE_Pressed);
				Key(EKeys::Tab, IE_Pressed);
				break;
			case EStep::CheckEarlyX:
				if (Now - Since < 0.12f) return false;
				Key(EKeys::X, IE_Released);
				Key(EKeys::Tab, IE_Released);
				Test->TestTrue(TEXT("An early X leaves the rider on the ascending arm"),
					Seat->RideState == EWallJibSeatState::Raising && Mount->GetRider() == Player);
				Test->TestFalse(TEXT("The inventory key is suppressed"), PC->IsInventoryUiOpen());
				break;
			case EStep::Raised:
				if (Seat->RideState != EWallJibSeatState::Raised || !Mount->IsDismountHintVisible()) return false;
				Test->TestTrue(TEXT("Top cushion reaches 205 cm, facing the screen with the player attached"),
					FMath::IsNearlyEqual(Mount->GetComponentLocation().Z - Seat->GetActorLocation().Z, 205.0, 0.5) &&
					Player->GetRootComponent()->GetAttachParent() == Mount &&
					Player->GetActorForwardVector().Equals(Seat->GetActorForwardVector(), 0.001));
				Test->TestEqual(TEXT("Firing during travel consumes no ammunition"), Game->GetWeaponLoadedAmmoCount(1), Magazine);
				Test->TestTrue(TEXT("The current camera remains on its original view target"), PC->GetViewTarget() == OriginalView.Get());
				CheckHud(World, Game, true);
				Key(EKeys::W, IE_Released);
				Key(EKeys::LeftMouseButton, IE_Released);
				Key(EKeys::X, IE_Pressed);
				break;
			case EStep::Lowering:
				if (Now - Since < 0.15f) return false;
				Key(EKeys::X, IE_Released);
				if (!Test->TestTrue(TEXT("The mapped X starts the reverse swing with the original player still seated"),
					Seat->RideState == EWallJibSeatState::Lowering && Mount->GetRider() == Player)) return true;
				Test->TestFalse(TEXT("Repeated dismount input during descent is ignored"), Player->TryDismountVehicle());
				CheckHud(World, Game, false);
				break;
			case EStep::OnFoot:
				if (Seat->RideState != EWallJibSeatState::Parked) return false;
				Test->TestTrue(TEXT("The door-side landing is grounded and clear of the seat"),
					!Player->IsMountedInVehicle() && !Player->GetAttachParentActor() &&
					FMath::Abs(Player->GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight() - Seat->GetActorLocation().Z) < 10 &&
					FVector::Dist2D(Player->GetActorLocation(), Mount->GetComponentLocation()) > Capsule->GetScaledCapsuleRadius());
				Test->TestTrue(TEXT("Dismount restores collision, locomotion, animation and camera"),
					Capsule->GetCollisionEnabled() == OriginalCollision && Movement->MovementMode == OriginalMode &&
					Mesh->GetAnimClass() == OriginalAnim.Get() && PC->GetViewTarget() == OriginalView.Get());
				OnFoot = Player->GetActorLocation();
				Key(EKeys::W, IE_Pressed);
				Key(EKeys::RightMouseButton, IE_Pressed);
				break;
			case EStep::Walk:
				if (Now - Since < 0.24f) return false;
				Key(EKeys::W, IE_Released);
				Key(EKeys::RightMouseButton, IE_Released);
				Test->TestTrue(TEXT("Fresh movement and aim inputs work after dismount"),
					FVector::Dist2D(Player->GetActorLocation(), OnFoot) > 3.0 && Player->IsAiming());
				Player->SetActorLocation(OnFoot, false, nullptr, ETeleportType::TeleportPhysics);
				break;
			case EStep::Cleanup:
				if (Now - Since < 0.15f) return false;
				if (!Test->TestTrue(TEXT("The parked seat accepts a second boarding"), Mount->RequestInteraction(Player))) return true;
				Seat->Destroy();
				Test->TestTrue(TEXT("Destroying an occupied chair releases movement, collision, pose and possession"),
					!Player->IsMountedInVehicle() && !Player->GetAttachParentActor() && PC->GetPawn() == Player &&
					Movement->MovementMode == OriginalMode && Capsule->GetCollisionEnabled() == OriginalCollision &&
					Mesh->GetAnimClass() == OriginalAnim.Get());
				return true;
			}
			Step = EStep(int32(Step) + 1);
			Since = Now;
			return false;
		}

	private:
		void CheckHud(UWorld* World, UTunaSweeperGameInstance* Game, bool bExpectHint)
		{
			TArray<UUserWidget*> Widgets;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UTunaSweeperVehicleDismountWidget::StaticClass(), false);
			auto* Hud = Widgets.FindByPredicate([](const UUserWidget* Widget) { return Widget && Widget->IsInViewport(); });
			if (!Test->TestTrue(TEXT("The rider uses the existing vehicle HUD"), Hud != nullptr)) return;
			auto* Panel = (*Hud)->GetWidgetFromName(TEXT("DismountPanel"));
			auto* Durability = (*Hud)->GetWidgetFromName(TEXT("DurabilityFrame"));
			auto* Label = Cast<UTextBlock>((*Hud)->GetWidgetFromName(TEXT("DismountText")));
			auto* Keycap = Cast<UTextBlock>((*Hud)->GetWidgetFromName(TEXT("DismountKeyText")));
			Test->TestTrue(TEXT("Only the upper endpoint shows the dismount panel"),
				Panel && Panel->IsVisible() == bExpectHint && Durability && !Durability->IsVisible());
			Test->TestTrue(TEXT("Vehicle HUD resolves the localized exit action and X keycap"), Label && Keycap &&
				Label->GetText().EqualTo(Game->ResolveLocalizedText(TEXT("ui.vehicle.dismount"), FText::GetEmpty())) &&
				Keycap->GetText().EqualTo(Game->ResolveLocalizedText(TEXT("ui.key.x"), FText::GetEmpty())));
		}

		FAutomationTestBase* Test;
		EStep Step = EStep::Approach;
		double Started = FPlatformTime::Seconds();
		float Since = 0.0f;
		int32 Magazine = 0;
		TWeakObjectPtr<AWallJibSeat> Seat;
		TWeakObjectPtr<AActor> OriginalView;
		TWeakObjectPtr<UClass> OriginalAnim;
		ECollisionEnabled::Type OriginalCollision = ECollisionEnabled::NoCollision;
		TEnumAsByte<EMovementMode> OriginalMode = MOVE_None;
		FVector OnFoot = FVector::ZeroVector;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWallJibSeatTest, "TunaSweeper.Tutorial.WallJibSeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWallJibSeatTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/TutorialResearchFacilityMap.umap"), false, true)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(WallJibSeatTest::FRide(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
