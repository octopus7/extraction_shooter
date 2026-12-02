#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Components/TextBlock.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputKeyEventArgs.h"
#include "Input/HittestGrid.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Interaction/TunaSweeperLootContainerActor.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Kismet/GameplayStatics.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tutorial/VRTutorialDirector.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperHudQuickSlotBarWidget.h"
#include "UI/TunaSweeperItemThumbnailSlotWidget.h"
#include "Layout/WidgetPath.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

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

	bool Approach(UWorld* World, APawn* Pawn, const TCHAR* Role, const FVector& Offset)
	{
		const AActor* Anchor = Tagged(World, Role);
		return Anchor && Pawn->SetActorLocation(Anchor->GetActorLocation() + Offset, false, nullptr, ETeleportType::TeleportPhysics);
	}

	// Route pointer input inside the PIE Slate window, using the same widget path as a player drag.
	bool DragSlot(FAutomationTestBase& Test, UTunaSweeperItemThumbnailSlotWidget* Slot, bool bStart)
	{
		if (!Test.TestNotNull(TEXT("The pointer target has a realized item tile"), Slot)) return false;
		auto& Slate = FSlateApplication::Get();
		const TSharedRef<SWidget> Tile = Slot->TakeWidget();
		const auto* World = Slot->GetWorld();
		auto* Viewport = World ? World->GetGameViewport() : nullptr;
		const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
		if (!Test.TestTrue(TEXT("The item slot belongs to the running game viewport"), Window.IsValid())) return false;
		const FGeometry& Geometry = Slot->GetCachedGeometry();
		const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
		// Hit-test in the game window even when the isolated PIE process is rendering offscreen.
		auto HitWidgets = Window->GetHittestGrid().GetBubblePath(Center, Slate.GetCursorRadius(), false, 0);
		const FWidgetPath Path(HitWidgets);
		if (!Path.IsValid() || !Path.ContainsWidget(&Tile.Get()))
		{
			Test.AddError(FString::Printf(TEXT("Inventory hit test at %s missed %s (leaf %s, window %s)"), *Center.ToString(),
				*Tile->GetTypeAsString(), Path.IsValid() ? *Path.GetLastWidget()->GetTypeAsString() : TEXT("none"), *Window->GetPositionInScreen().ToString()));
			return false;
		}
		// FPointerEvent borrows this set while Slate routes the event.
		static const TSet<FKey> LeftHeld{EKeys::LeftMouseButton}, Released;
		const auto Pointer = [](FVector2D At, FVector2D From, bool bHeld, FKey Effecting)
		{
			return FPointerEvent(FSlateApplication::CursorPointerIndex, At, From, bHeld ? LeftHeld : Released, Effecting, 0, FModifierKeysState());
		};
		if (bStart)
		{
			Slate.RoutePointerMoveEvent(Path, Pointer(Center, Center, false, EKeys::Invalid), false);
			const FReply Down = Slate.RoutePointerDownEvent(Path, Pointer(Center, Center, true, EKeys::LeftMouseButton));
			Slate.RoutePointerMoveEvent(Path, Pointer(Center + FVector2D(Slate.GetDragTriggerDistance() + 12.f, 0), Center, true, EKeys::Invalid), false);
			if (!Slate.IsDragDropping()) Test.AddError(FString::Printf(TEXT("The item did not start dragging (down handled %d, requested drag %d, leaf %s)"),
				Down.IsEventHandled(), Down.GetDetectDragRequest().IsValid(), *Path.GetLastWidget()->GetTypeAsString()));
			return Slate.IsDragDropping();
		}
		Slate.RoutePointerMoveEvent(Path, Pointer(Center, Center, true, EKeys::Invalid), false);
		Slate.RoutePointerUpEvent(Path, Pointer(Center, Center, false, EKeys::LeftMouseButton));
		return !Slate.IsDragDropping();
	}

	bool ShowsRadio(const FText& Pattern, const FText& Shown)
	{
		FString Prefix, Suffix;
		if (!Pattern.ToString().Split(TEXT("{Key}"), &Prefix, &Suffix)) return !Pattern.IsEmpty() && Shown.EqualTo(Pattern);
		const FString Line = Shown.ToString();
		return Line.StartsWith(Prefix) && Line.EndsWith(Suffix) && Line.Len() > Prefix.Len() + Suffix.Len() && !Line.Contains(TEXT("{Key}"));
	}

	int32 SlottedFoodQuantity(UTunaSweeperGameInstance& Game, int32 Index)
	{
		const auto& Slots = Game.GetUsableQuickSlots();
		FTunaSweeperItemInstance Item;
		return Slots.IsValidIndex(Index) && Game.TryGetItemInstance(Slots[Index].ItemUid, Item) && Item.ItemId == 3001 ? Item.Quantity : 0;
	}

	bool CheckLootCarton(FAutomationTestBase& Test, ATunaSweeperLootContainerActor& Carton, APawn& PlayerPawn)
	{
		const auto* Body = Carton.GetBodyMeshComponent();
		if (!Test.TestTrue(TEXT("Armor drops use the ramen carton mesh"), Body && Body->GetStaticMesh() &&
			Body->GetStaticMesh()->GetFName() == TEXT("SM_LC_RamenCarton"))) return false;
		const FBox Box = Body->Bounds.GetBox();
		const FVector Top(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z);
		const FVector Base(Top.X, Top.Y, Box.Min.Z);
		FHitResult Floor;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(TrainingCartonFloor), false, &Carton);
		Query.AddIgnoredActor(&PlayerPawn);
		const bool bOnFloor = Carton.GetWorld()->LineTraceSingleByChannel(Floor, Base + FVector(0, 0, 4), Base - FVector(0, 0, 4), ECC_Visibility, Query);
		return Test.TestTrue(TEXT("Cake-box-sized carton in centimeters"), Box.GetSize().Equals(FVector(34, 25, 18), 1.f)) &&
			Test.TestTrue(TEXT("The carton rests on the room surface"), bOnFloor && FMath::Abs(Floor.ImpactPoint.Z - Base.Z) < 2.f) &&
			Test.TestTrue(TEXT("Open prompt sits at the top of the carton"), Carton.GetInteractableComponent()->GetInteractionLocation().Equals(Top, 2.f)) &&
			Test.TestTrue(TEXT("The sealed carton has no separate visible or colliding lid"), !Carton.GetLidMeshComponent()->GetStaticMesh() &&
				Carton.GetLidMeshComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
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
			UWorld* World=GEditor->PlayWorld;
			auto* PC=World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Pawn=PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			auto* Game=World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			auto* Director = World ? AVRTutorialDirector::Find(World) : nullptr;
			auto* Hud = PC ? PC->GetGameHudWidget() : nullptr;
			if (FPlatformTime::Seconds() - LastChange > 40.)
			{
				Test->AddError(FString::Printf(TEXT("Training timed out after radio %02d (current %s, prompt %d, HUD %d, drag step %d, bag food %d, loaded %d, ammo menu %d)"),
					LastCue, Director ? *Director->GetCurrentRadioKey().ToString() : TEXT("none"), PC ? int32(PC->GetVRTrainingInputPrompt().Kind) : -1,
					Hud ? int32(Hud->GetHudMode()) : -1, DragStep, Game ? Game->CountInventoryItemById(3001) : -1,
					Game ? Game->GetWeaponLoadedAmmoCount(TestWeaponSlot) : -1, Pawn && Pawn->IsAmmoSelectionOpen()));
				return true;
			}
			if (!Game || !Pawn) return false;
			if (LastCue==15 && UGameplayStatics::GetCurrentLevelName(World)==TEXT("BunkerMap")) return true;
			if (!Director) return false;
			const int32 Cue=Director->GetCurrentRadioNumber();
			if (Cue==0) return false;
			auto Key=[PC](FKey K,EInputEvent Event){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released?0.f:1.f,1)); };
			if (PendingKeyRelease.IsValid())
			{
				if (World->GetTimeSeconds() < LastKeyTime + .1f) return false;
				Key(PendingKeyRelease, IE_Released);
				PendingKeyRelease = EKeys::Invalid;
				return false;
			}
			if (Cue == LastCue)
			{
				if (Cue == 4 && !bEnteredFirstFight)
				{
					if (Game->GetWeaponLoadedAmmoCount(TestWeaponSlot) > 0)
					{
						if (!Test->TestTrue(TEXT("The equipped weapon, ammunition and reload were selected with mapped keys"), bSelectedWeapon && bConfirmedAmmo && bSentReload)) return true;
						if (auto* Input = RemappedInput.Get())
						{
							Input->RemoveMappingContext(AlternateMappings.Get());
							Input->AddMappingContext(OriginalMappings.LoadSynchronous(), OriginalPriority);
						}
						bEnteredFirstFight = Approach(World, Pawn, TEXT("FirstEnemy"), FVector(-230, 0, 45));
						return !Test->TestTrue(TEXT("Approach the first encounter"), bEnteredFirstFight);
					}
					const auto& Prompt = PC->GetVRTrainingInputPrompt();
					if (!Hud || Prompt.Keys.IsEmpty() || bSentReload || FScreenshotRequest::IsScreenshotRequested() ||
						World->GetTimeSeconds() < LastKeyTime + .25f) return false;
					const bool bMenuOpen = Pawn->IsAmmoSelectionOpen();
					const TCHAR* Step = nullptr;
					if (Prompt.Kind == EVRTutorialInputKind::SelectWeapon && !bSelectedWeapon) Step = TEXT("SelectWeapon");
					if (Prompt.Kind == EVRTutorialInputKind::AmmoSelect && !bConfirmedAmmo) Step = bMenuOpen ? TEXT("AmmoMenu") : TEXT("AmmoSelect");
					if (Prompt.Kind == EVRTutorialInputKind::Reload) Step = TEXT("Reload");
					if (!Step) return false;
					if (LastKeycapCheck != Step)
					{
						if (!CheckWeaponKeycaps(*PC, *Hud, Prompt, bMenuOpen)) return true;
						LastKeycapCheck = Step;
						if (FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture")))
						{
							const FString Name = FString::Printf(TEXT("TrainingKeycapsSlot%d%s.png"), TestWeaponSlot, Step);
							FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Name, true, false);
							return false;
						}
					}
					if (Prompt.Kind == EVRTutorialInputKind::SelectWeapon)
						bSelectedWeapon = true;
					else if (Prompt.Kind == EVRTutorialInputKind::AmmoSelect)
						bConfirmedAmmo = bMenuOpen;
					else
						bSentReload = true;
					PendingKeyRelease = Prompt.Keys[0];
					LastKeyTime = World->GetTimeSeconds();
					Key(PendingKeyRelease, IE_Pressed);
					return false;
				}
				if (Cue == 7 && !bAssignedFood && Hud && Director->GetCurrentRadioKey() == TEXT("ui.training.food.drag_radio"))
				{
					const auto& Prompt = PC->GetVRTrainingInputPrompt();
					if (Prompt.Kind != EVRTutorialInputKind::DragToQuickSlot) return false;
					if (FScreenshotRequest::IsScreenshotRequested()) return false;
					auto* Source = Hud->FindTrainingSlotWidget(Prompt.Source);
					auto* Target = Hud->FindTrainingSlotWidget(Prompt.Target);
					if (!Source || !Target) return false;
					if (DragStep == 0)
					{
						const auto* Radio = Hud->GetWidgetFromName(TEXT("TrainingRadioRow"));
						if (!Test->TestNotNull(TEXT("The radio stays present during shortcut practice"), Radio)) return true;
						const FSlateRect RadioRect = Radio->GetCachedGeometry().GetRenderBoundingRect();
						Test->TestTrue(TEXT("The radio clears both ends of the inventory drag"),
							RadioRect.IntersectionWith(Source->GetCachedGeometry().GetRenderBoundingRect()).IsEmpty() &&
							RadioRect.IntersectionWith(Target->GetCachedGeometry().GetRenderBoundingRect()).IsEmpty());
					}
					const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture"));
					if (DragStep == 0 && bCapture)
						FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TrainingQuickSlotGuide.png"),true,false);
					if (DragStep == 1 || DragStep == 3)
					{
						Test->AddInfo(DragStep == 1 ? TEXT("Pick up the food from its inventory tile") : TEXT("Pick up the original tile again after the wrong drop"));
						if (!DragSlot(*Test, Source, true)) return true;
					}
					else if (DragStep == 2)
					{
						FTunaSweeperItemSlotReference Wrong = Prompt.Target;
						Wrong.SlotIndex = (Wrong.SlotIndex + 1) % Game->GetUsableQuickSlots().Num();
						if (!Test->TestTrue(TEXT("Releasing on a different slot ends the drag"), DragSlot(*Test, Hud->FindTrainingSlotWidget(Wrong), false))) return true;
						if (!Test->TestTrue(TEXT("Wrong drop preserves the source and both empty quick slots"),
							Game->GetUsableQuickSlots()[Wrong.SlotIndex].IsEmpty() && Game->GetUsableQuickSlots()[Prompt.Target.SlotIndex].IsEmpty()
							&& Game->CountCarriedItemById(3001) == 3)) return true;
					}
					else if (DragStep == 4 && bCapture)
						FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TrainingQuickSlotHeld.png"),true,false);
					else if (DragStep == 5)
					{
						QuickSlotIndex = Prompt.Target.SlotIndex;
						if (!Test->TestTrue(TEXT("Releasing over the highlighted slot registers the food"), DragSlot(*Test, Target, false)
							&& !Game->GetUsableQuickSlots()[QuickSlotIndex].IsEmpty())) return true;
						bAssignedFood = true;
					}
					++DragStep;
				}
				if (Cue == 8 && !bSentUseKey)
				{
					const auto& Prompt = PC->GetVRTrainingInputPrompt();
					if (Prompt.Kind != EVRTutorialInputKind::UseQuickSlot || Prompt.Keys.IsEmpty()) return false;
					if (!bTriedWrongKey)
					{
						WrongKey = Prompt.Keys.Contains(EKeys::Eight) ? EKeys::Seven : EKeys::Eight;
						Key(WrongKey, IE_Pressed);
						bTriedWrongKey = true;
						return false;
					}
					Key(WrongKey, IE_Released);
					if (!Test->TestTrue(TEXT("A different number leaves the assigned slot and prompt untouched"),
						SlottedFoodQuantity(*Game, QuickSlotIndex) == 3)) return true;
					UseKey = Prompt.Keys[0];
					Key(UseKey, IE_Pressed);
					bSentUseKey = true;
				}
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
				if (Cue == 13 && !bCartonPhoto && FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture")) && FPlatformTime::Seconds()-LastChange > .45)
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TrainingRamenCarton.png"), true, false);
					bCartonPhoto = true;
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
			if (!Row || !Row->IsVisible() || !Text || !ShowsRadio(Expected, Text->GetText())) return false;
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
					if (!CheckLootCarton(*Test, **It, *Pawn)) return false;
					const FTransform Closed = It->GetBodyMeshComponent()->GetComponentTransform();
					const bool Ok=Interact(*It,Pawn) && It->IsLidOpen() && !It->IsActorTickEnabled() &&
						It->GetBodyMeshComponent()->GetComponentTransform().Equals(Closed) && Take(*Game,ItemId,Slot);
					Hud->SetHudMode(ETunaSweeperHudMode::None);
					return Ok && !It->IsActorTickEnabled() && It->GetBodyMeshComponent()->GetComponentTransform().Equals(Closed);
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
			{
				const auto* Speaker = Cast<UTextBlock>(Hud->GetWidgetFromName(TEXT("TrainingRadioSpeaker")));
				Test->TestTrue(TEXT("Only the speaker name is shown above the radio"), Speaker && Speaker->GetText().EqualTo(
					Game->ResolveLocalizedText(TEXT("ui.tutorial.speaker_mole"), FText::GetEmpty())));
				const auto& RowGeometry = Row->GetCachedGeometry();
				const auto& HudGeometry = Hud->GetCachedGeometry();
				const FVector2D Left = HudGeometry.AbsoluteToLocal(RowGeometry.LocalToAbsolute({0, RowGeometry.GetLocalSize().Y * .5f}));
				Ok = Test->TestTrue(TEXT("Radio sits inside the left edge at mid-height"),
					Left.X >= 0 && Left.X < .12f * HudGeometry.GetLocalSize().X &&
					FMath::Abs(Left.Y - .5f * HudGeometry.GetLocalSize().Y) < .09f * HudGeometry.GetLocalSize().Y);
				if (FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture")))
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("RadioTraining.png"),true,false);
				break;
			}
			case 3:
				Ok=Interact(Tagged(World,TEXT("WeaponCrate")),Pawn) && Take(*Game,1001,E::Equipment) && Take(*Game,2001,E::Inventory);
				Hud->SetHudMode(ETunaSweeperHudMode::None);
				break;
			case 4:
				LastKeyTime = World->GetTimeSeconds();
				if (FParse::Param(FCommandLine::Get(), TEXT("VRTrainingRemappedWeapon")))
					Ok = SetUpRemappedWeapon(*PC, *Game);
				break;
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
			case 6:
				Ok=Loot(8053,5010,E::Equipment) && Approach(World, Pawn, TEXT("FoodCrate"), FVector(0, -135, 90));
				break;
			case 7:
				Ok=Interact(Tagged(World,TEXT("FoodCrate")),Pawn) && Take(*Game,3001,E::Inventory);
				break;
			case 8:
				Hud->SetHudMode(ETunaSweeperHudMode::None);
				break;
			case 9:
			{
				Key(UseKey, IE_Released);
				if (!Test->TestEqual(TEXT("The prompted number consumes one can"), SlottedFoodQuantity(*Game, QuickSlotIndex), 2)) return true;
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
				Ok=Interact(Tagged(World,TEXT("Door")),Pawn) && Approach(World, Pawn, TEXT("RemotePanel"), FVector(0, -130, -50));
				break;
			case 11:
				Ok=Interact(Tagged(World,TEXT("RemotePanel")),Pawn) && Approach(World, Pawn, TEXT("SecondEnemy"), FVector(0, -235, 16));
				break;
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
		bool bCartonPhoto = false;
		int32 DragStep = 0;
		int32 QuickSlotIndex = INDEX_NONE;
		FKey UseKey, WrongKey;
		bool bAssignedFood = false;
		bool bTriedWrongKey = false;
		bool bSentUseKey = false;
		int32 TestWeaponSlot = 1;
		FString LastKeycapCheck;
		TSoftObjectPtr<UInputMappingContext> OriginalMappings;
		TWeakObjectPtr<UInputMappingContext> AlternateMappings;
		TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> RemappedInput;
		int32 OriginalPriority = 0;

		bool SetUpRemappedWeapon(ATunaSweeperPlayerController& PC, UTunaSweeperGameInstance& Game)
		{
			auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC.GetLocalPlayer());
			auto* Original = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Player.IMC_Player"));
			if (!Test->TestTrue(TEXT("Can replace the active PIE mapping context"), Input && Original && Input->HasMappingContext(Original, OriginalPriority)))
				return false;
			auto* Copy = DuplicateObject(Original, &PC, TEXT("TrainingWeaponTestMappings"));
			bool bMappedWeapon = false, bMappedAmmo = false;
			for (int32 Index = 0; Index < Copy->GetMappings().Num(); ++Index)
			{
				auto& Binding = Copy->GetMapping(Index);
				if (!Binding.Action) continue;
				if (Binding.Action->GetFName() == TEXT("IA_QuickSlot2")) { Binding.Key = EKeys::P; bMappedWeapon = true; }
				if (Binding.Action->GetFName() == TEXT("IA_AmmoSelect")) { Binding.Key = EKeys::G; bMappedAmmo = true; }
			}
			if (!Test->TestTrue(TEXT("Rebind both real input actions in the private PIE context"), bMappedWeapon && bMappedAmmo)) return false;
			using E = ETunaSweeperItemSlotSource;
			if (!Test->TestTrue(TEXT("Move the practice pistol into the second equipment slot"),
				Game.MoveItemBetweenSlots({E::Equipment, 0}, {E::Equipment, 1}))) return false;
			TestWeaponSlot = 2;
			OriginalMappings = Original;
			AlternateMappings = Copy;
			RemappedInput = Input;
			Input->RemoveMappingContext(Original);
			Input->AddMappingContext(Copy, OriginalPriority);
			return true;
		}

		bool CheckWeaponKeycaps(const ATunaSweeperPlayerController& PC, const UTunaSweeperGameHudWidget& Hud,
			const FVRTutorialInputPrompt& Prompt, bool bMenuOpen) const
		{
			const auto* Bar = Hud.GetQuickSlotBarWidget();
			if (!Test->TestTrue(TEXT("The prompt targets the equipped pistol slot"), Bar && Prompt.Target.Source == ETunaSweeperItemSlotSource::Equipment &&
				Prompt.Target.SlotIndex == TestWeaponSlot - 1)) return false;
			const FGeometry& HudGeometry = Hud.GetPaintSpaceGeometry();
			const auto Caps = Bar->GetVisibleWeaponKeycaps(TestWeaponSlot, HudGeometry);
			const auto Other = Bar->GetVisibleWeaponKeycaps(3 - TestWeaponSlot, HudGeometry);
			const FString Prefix = FString::Printf(TEXT("QuickSlot%d"), TestWeaponSlot);
			auto CoversWidget = [&](const FSlateRect& Rect, const FString& WidgetName)
			{
				const auto* Part = Bar->GetWidgetFromName(FName(*WidgetName));
				return Part && !Rect.IsEmpty() && Rect.ContainsPoint(HudGeometry.AbsoluteToLocal(Part->GetPaintSpaceGeometry().GetRenderBoundingRect().GetCenter()));
			};
			auto HasKeyText = [&](const FString& WidgetName, const FKey& Key)
			{
				const auto* TextWidget = Cast<UTextBlock>(Bar->GetWidgetFromName(FName(*WidgetName)));
				return TextWidget && TextWidget->GetText().EqualTo(Hud.GetHudKeyText(Key));
			};
			const auto WeaponKeys = PC.GetQuickSlotKeys(TestWeaponSlot);
			const auto AmmoKeys = PC.GetAmmoSelectKeys();
			if (!Test->TestTrue(TEXT("Both controls have active bindings"), !WeaponKeys.IsEmpty() && !AmmoKeys.IsEmpty())) return false;
			const bool bSelectingWeapon = Prompt.Kind == EVRTutorialInputKind::SelectWeapon;
			const bool bSelectingAmmo = Prompt.Kind == EVRTutorialInputKind::AmmoSelect;
			const bool bValidKey = (!bSelectingWeapon || Prompt.Keys[0] == WeaponKeys[0]) && (!bSelectingAmmo || Prompt.Keys[0] == AmmoKeys[0]);
			bool bOk = Test->TestTrue(TEXT("The white instruction uses the live binding"), bValidKey);
			if (TestWeaponSlot == 2)
				bOk &= Test->TestTrue(TEXT("The alternate slot and ammo keys replaced the original bindings"), WeaponKeys[0] == EKeys::P && AmmoKeys[0] == EKeys::G);
			bOk &= Test->TestTrue(TEXT("The highlighted number is the real bound keycap for this weapon"),
				CoversWidget(Caps.WeaponKey, Prefix + TEXT("NumberBackground")) && HasKeyText(Prefix + TEXT("NumberText"), WeaponKeys[0]));
			bOk &= Test->TestTrue(TEXT("The other weapon's number and ammunition keys are outside the highlight"),
				!Other.WeaponKey.IsEmpty() && Caps.WeaponKey.IntersectionWith(Other.WeaponKey).IsEmpty() && Other.AmmoKey.IsEmpty() && Other.SelectorKey.IsEmpty());
			bOk &= Test->TestTrue(TEXT("The ammo-type label and its physical keycap follow the selected weapon"),
				bSelectingWeapon ? Caps.AmmoKey.IsEmpty() && Caps.AmmoType.IsEmpty() :
				CoversWidget(Caps.AmmoKey, Prefix + TEXT("AmmoKeyBackground")) && !Caps.AmmoType.IsEmpty() && HasKeyText(Prefix + TEXT("AmmoKeyText"), AmmoKeys[0]));
			bOk &= Test->TestTrue(TEXT("Only an open ammo menu contributes its actual confirmation keycap"),
				bMenuOpen ? CoversWidget(Caps.SelectorKey, TEXT("AmmoSelectorKeyBackground")) && HasKeyText(TEXT("AmmoSelectorKeyText"), AmmoKeys[0]) : Caps.SelectorKey.IsEmpty());
			return bOk;
		}

		bool bSelectedWeapon = false;
		bool bConfirmedAmmo = false;
		bool bSentReload = false;
		bool bEnteredFirstFight = false;
		FKey PendingKeyRelease;
		float LastKeyTime = -1.f;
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
