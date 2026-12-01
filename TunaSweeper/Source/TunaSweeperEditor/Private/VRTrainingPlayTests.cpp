#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputKeyEventArgs.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Kismet/GameplayStatics.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tutorial/VRTutorialDirector.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UnrealClient.h"

namespace VRCoursePlayTest
{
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
	AActor* Tagged(UWorld* World, const TCHAR* Role)
	{
		TArray<AActor*> Actors;
		UGameplayStatics::GetAllActorsWithTag(World, FName(FString(TEXT("VRTraining.")) + Role), Actors);
		return Actors.Num() == 1 ? Actors[0] : nullptr;
	}

	bool Interact(AActor* Actor, APawn* Pawn)
	{
		auto* Component = Actor ? Actor->FindComponentByClass<UTunaSweeperInteractableComponent>() : nullptr;
		if (!Component) return false;
		const FVector At = Component->GetComponentLocation();
		Pawn->SetActorLocation(At + FVector(50, 0, 35), false, nullptr, ETeleportType::TeleportPhysics);
		return Component->RequestInteraction(Pawn);
	}

	bool Take(UTunaSweeperGameInstance& Game, int32 ItemId, ETunaSweeperItemSlotSource Dest)
	{
		using E = ETunaSweeperItemSlotSource;
		const TArray<FTunaSweeperInventorySlot>& Slots = Game.GetActiveLootContainerSlots();
		for (int32 I=0; I<Slots.Num(); ++I)
		{
			FTunaSweeperItemInstance Item;
			if (!Game.TryGetItemInstance(Slots[I].ItemUid, Item) || Item.ItemId != ItemId) continue;
			const auto& Targets = Dest == E::Equipment ? Game.GetEquipmentSlots() :
				Dest == E::UsableQuickSlot ? Game.GetUsableQuickSlots() : Game.GetInventorySlots();
			const FTunaSweeperItemSlotReference From{E::LootContainer,I};
			for (int32 J=0; J<Targets.Num(); ++J)
			{
				const FTunaSweeperItemSlotReference To{Dest,J};
				if (Targets[J].IsEmpty() && Game.CanMoveItemBetweenSlots(From, To))
					return Game.MoveItemBetweenSlots(From, To);
			}
		}
		return false;
	}

	class FRunCourse : public IAutomationLatentCommand
	{
	public:
		explicit FRunCourse(FAutomationTestBase* InTest) : Test(InTest) {}
		bool Update() override
		{
			if (FPlatformTime::Seconds() - LastChange > 40.)
			{
				Test->AddError(FString::Printf(TEXT("Training progression timed out after radio %02d"), LastCue));
				return true;
			}
			UWorld* World=GEditor->PlayWorld;
			auto* PC=World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Pawn=PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			auto* Game=World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			if (!Game || !Pawn) return false;
			if (LastCue==15 && UGameplayStatics::GetCurrentLevelName(World)==TEXT("BunkerMap")) return true;
			auto* Director=AVRTutorialDirector::Find(World);
			if (!Director) return false;
			const int32 Cue=FCString::Atoi(*Director->GetCurrentRadioKey().ToString().Right(2));
			if (Cue==0) return false;
			auto* Hud=PC->GetGameHudWidget();
			auto Key=[PC](FKey K,EInputEvent Event){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released?0.f:1.f,1)); };
			if (Cue == LastCue)
			{
				if (Cue==5 && FirstPhotoTarget.IsValid())
				{
					if (FPlatformTime::Seconds()-LastChange < .75) return false;
					if (!bPhotoRequested)
					{
						FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TrainingRabbitEncounter.png"),true,false);
						bPhotoRequested=true;
						return false;
					}
					if (FScreenshotRequest::IsScreenshotRequested()) return false;
					UGameplayStatics::ApplyDamage(FirstPhotoTarget.Get(),10000,PC,Pawn,nullptr);
					FirstPhotoTarget.Reset();
				}
				if (Cue==9)
				{
					Pawn->AddMovementInput(SprintDirection,1);
					Key(SprintKey, IE_Repeat);
				}
				return false;
			}
			if (!Hud) return false;
			auto* Row=Hud->GetWidgetFromName(TEXT("TrainingRadioRow"));
			auto* Bubble=Cast<UUserWidget>(Hud->GetWidgetFromName(TEXT("TrainingRadioBubble")));
			auto* Text=Bubble ? Cast<UTextBlock>(Bubble->GetWidgetFromName(TEXT("BubbleText"))) : nullptr;
			const FText Expected=Game->ResolveLocalizedText(Director->GetCurrentRadioKey(),FText::GetEmpty());
			if (!Row || !Row->IsVisible() || !Text || Expected.IsEmpty() || !Text->GetText().EqualTo(Expected)) return false;
			if (!Test->TestEqual(TEXT("Every radio line arrives in order"), Cue, LastCue+1)) return true;
			LastCue=Cue;
			LastChange=FPlatformTime::Seconds();
			Test->AddInfo(FString::Printf(TEXT("Radio %02d displayed from localization; running player action"),Cue));
			using E=ETunaSweeperItemSlotSource;
			auto Loot=[&](int32 Contents, int32 ItemId, E Slot)
			{
				for (TActorIterator<ATunaSweeperLootContainerActor> It(World); It; ++It)
				{
					if (It->GetContentsId()!=Contents) continue;
					const bool Ok=Interact(*It,Pawn) && Take(*Game,ItemId,Slot);
					Hud->SetHudMode(ETunaSweeperHudMode::None);
					return Ok;
				}
				return false;
			};
			bool Ok=true;
			switch(Cue)
			{
			case 1:
				Ok=!Game->GetEquipmentSlots().ContainsByPredicate([](const auto& S){return !S.IsEmpty();});
				if (FParse::Param(FCommandLine::Get(),TEXT("VRTrainingCapture")))
					Game->SetCurrentTextLanguage(ETunaSweeperItemTextLanguage::Korean,false);
				break;
			case 2:
				if (FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture")))
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("RadioTraining.png"),true,false);
				break;
			case 3:
				Ok=Interact(Tagged(World,TEXT("WeaponCrate")),Pawn) && Take(*Game,1001,E::Equipment) && Take(*Game,2001,E::Inventory);
				Hud->SetHudMode(ETunaSweeperHudMode::None);
				break;
			case 4:
			{
				int32 Count=0;
				Pawn->SelectWeaponSlot(1);
				Ok=Game->SetSelectedAmmoItemForWeaponSlot(1,2001) && Game->TryReloadWeaponSlot(1,2001,Count) && Count>0;
				break;
			}
			case 5: case 12:
			{
				TActorIterator<AVRTutorialRabbitEnemy> It(World);
				Ok=!!It && ((*It)->IsA<ACompactVRTutorialRabbitEnemy>() == (Cue==5));
				if (Ok && Cue==5 && FParse::Param(FCommandLine::Get(),TEXT("VRTrainingCapture")))
				{
					FirstPhotoTarget=*It;
					Pawn->SetActorLocation((*It)->GetActorLocation()+FVector(0,-235,46),false,nullptr,ETeleportType::TeleportPhysics);
					break;
				}
				if (Ok) Ok=UGameplayStatics::ApplyDamage(*It,10000,PC,Pawn,nullptr)>0;
				break;
			}
			case 6: Ok=Loot(8053,5010,E::Equipment); break;
			case 7: Ok=Loot(8055,3001,E::UsableQuickSlot); break;
			case 8: Ok=Pawn->StartItemUseFromSlot({E::UsableQuickSlot,0}); break;
			case 9:
			{
				const AActor* Door=Tagged(World,TEXT("Door"));
				const AActor* Food=Tagged(World,TEXT("FoodCrate"));
				if (!Door || !Food) { Ok=false; break; }
				SprintDirection=(Door->GetActorLocation()-Food->GetActorLocation()).GetSafeNormal2D();
				const FRotator ViewYaw(0,PC->PlayerCameraManager->GetCameraRotation().Yaw,0);
				const FVector Local=ViewYaw.UnrotateVector(SprintDirection);
				SprintKey=FMath::Abs(Local.X)>FMath::Abs(Local.Y) ?
					(Local.X>0 ? EKeys::W : EKeys::S) : (Local.Y>0 ? EKeys::D : EKeys::A);
				Pawn->SetActorLocation(Door->GetActorLocation()-SprintDirection*350.f+
					FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()), false,nullptr,ETeleportType::TeleportPhysics);
				Key(SprintKey,IE_Pressed);
				Key(EKeys::LeftShift,IE_Pressed);
				break;
			}
			case 10:
				Key(EKeys::LeftShift,IE_Released); Key(SprintKey,IE_Released);
				Ok=Interact(Tagged(World,TEXT("Door")),Pawn); break;
			case 11: Ok=Interact(Tagged(World,TEXT("RemotePanel")),Pawn); break;
			case 13: Ok=Loot(8056,5001,E::Inventory); break;
			case 14:
			{
				auto* Hatch=Tagged(World,TEXT("Hatch"));
				Ok=Hatch && Pawn->SetActorLocation(Hatch->GetActorLocation()+FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()),false,nullptr,ETeleportType::TeleportPhysics);
				break;
			}
			}
			return !Test->TestTrue(FString::Printf(TEXT("Gameplay action for cue %02d"),Cue),Ok);
		}
	private:
		FAutomationTestBase* Test;
		double LastChange=FPlatformTime::Seconds();
		int32 LastCue=0;
		FVector SprintDirection=FVector::ZeroVector;
		FKey SprintKey;
		TWeakObjectPtr<AVRTutorialRabbitEnemy> FirstPhotoTarget;
		bool bPhotoRequested=false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVRTrainingRadioPlayTest,"TunaSweeper.Tutorial.VRTraining.FullCoursePIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVRTrainingRadioPlayTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir()/TEXT("Maps/TutorialResearchFacilityMap.umap"),false,true)) return false;
	const FString TestSaves = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense") /
		(TEXT("VRTraining_") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(TestSaves)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings=NewObject<ULevelEditorPlaySettings>();
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(VRCoursePlayTest::FRunCourse(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(VRCoursePlayTest::FRestoreSaveDirectory());
	return true;
}
#endif
