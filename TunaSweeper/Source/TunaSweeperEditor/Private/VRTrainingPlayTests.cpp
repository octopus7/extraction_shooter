#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "AI/TunaSweeperEnemyAIController.h"
#include "AI/VRTutorialRabbitEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextBlock.h"
#include "Components/StaticMeshComponent.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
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
#include "TunaSweeperCollisionChannels.h"
#include "Tutorial/VRTutorialDirector.h"
#include "Tutorial/VRTutorialInputPrompt.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UI/TunaSweeperHudQuickSlotBarWidget.h"
#include "UI/TunaSweeperItemThumbnailSlotWidget.h"
#include "Layout/WidgetPath.h"
#include "UnrealClient.h"
#include "Weapon/TunaSweeperProjectile.h"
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
		if (Actor->ActorHasTag(TEXT("VRTraining.FoodCrate")) || Actor->ActorHasTag(TEXT("VRTraining.WeaponCrate")))
		{
			auto* Crate = Cast<ATunaSweeperLootContainerActor>(Actor);
			if (!Crate || Crate->GetLidMeshComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
				return false;
			// Approach from the floor and sweep the real capsule into the authored mesh.
			const FVector Center = Actor->GetActorLocation() + FVector(0, 0, Pawn->GetSimpleCollisionHalfHeight() + 2);
			// The food crate borders a wall on its negative Y side.
			const FVector ApproachOffset = Actor->ActorHasTag(TEXT("VRTraining.FoodCrate"))
				? FVector(-135, 0, 0) : FVector(0, -135, 0);
			Pawn->SetActorLocation(Center + ApproachOffset, false, nullptr, ETeleportType::TeleportPhysics);
			FHitResult Hit;
			Pawn->SetActorLocation(Center, true, &Hit);
			if (!Hit.IsValidBlockingHit() || Hit.GetComponent() != Crate->GetBodyMeshComponent() ||
				Hit.GetComponent()->CanCharacterStepUp(Pawn))
			{
				UE_LOG(LogTemp, Error, TEXT("Training crate %s sweep hit %s at %s, expected %s at %s, origin %s"),
					*Actor->GetName(), *GetPathNameSafe(Hit.GetComponent()), *Pawn->GetActorLocation().ToString(),
					*GetNameSafe(Crate->GetBodyMeshComponent()->GetStaticMesh()), *Crate->GetBodyMeshComponent()->Bounds.Origin.ToString(), *Center.ToString());
				return false;
			}
			return Component->RequestInteraction(Pawn);
		}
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

	const FName HipRadio(TEXT("ui.training.combat.hip_radio"));
	const FName AimRadio(TEXT("ui.training.combat.aim_radio"));

	FKey CourseActionKey(const ATunaSweeperPlayerController& PC, const TCHAR* AssetPath, const FKey& Preferred = EKeys::Invalid)
	{
		const auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC.GetLocalPlayer());
		const auto* Action = LoadObject<UInputAction>(nullptr, AssetPath);
		if (!Input || !Action) return EKeys::Invalid;
		const auto Keys = Input->QueryKeysMappedToAction(Action);
		if (Preferred.IsValid() && Keys.Contains(Preferred)) return Preferred;
		return Keys.IsEmpty() ? EKeys::Invalid : Keys[0];
	}

	FText FormatCombatRadio(const FText& Pattern, const UTunaSweeperGameHudWidget& Hud, const FKey& Fire, const FKey& Aim)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("FireKey"), Hud.GetHudKeyText(Fire));
		Args.Add(TEXT("AimKey"), Hud.GetHudKeyText(Aim));
		return FText::Format(Pattern, Args);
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
			Test.TestTrue(TEXT("The pawn can pass through the carton without stepping up"),
				Body->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap && !Body->CanCharacterStepUp(&PlayerPawn)) &&
			Test.TestTrue(TEXT("The carton rests on the room surface"), bOnFloor && FMath::Abs(Floor.ImpactPoint.Z - Base.Z) < 2.f) &&
			Test.TestTrue(TEXT("Open prompt sits at the top of the carton"), Carton.GetInteractableComponent()->GetInteractionLocation().Equals(Top, 2.f)) &&
			Test.TestTrue(TEXT("The sealed carton has no separate visible or colliding lid"), !Carton.GetLidMeshComponent()->GetStaticMesh() &&
				Carton.GetLidMeshComponent()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}

	bool Take(UTunaSweeperGameInstance& Game, int32 ItemId, ETunaSweeperItemSlotSource Dest, int32 FirstSlot = 0)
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
			for (int32 J=FirstSlot; J<Targets.Num(); ++J)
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
			if (LastCue==15 && UGameplayStatics::GetCurrentLevelName(World)==TEXT("BunkerMap"))
			{
				FTunaSweeperItemInstance Gun;
				FTunaSweeperItemDefinition Definition;
				Test->TestTrue(TEXT("Returning to base retains the extracted gun, rounds and backpack armor"),
					Game->TryGetEquipmentWeaponSlotItem(TestWeaponSlot, Gun, Definition) &&
					Gun.Uid == ExtractedGun && Gun.LoadedAmmoCount == ExtractedRounds &&
					Game->CountInventoryItemById(5001) > 0);
				return true;
			}
			if (!Director) return false;
			if (MovieDoorCue != 0)
			{
				if (World->GetTimeSeconds() < MovieDoorTravelTime) return false;
				const int32 OpenedDoor = MovieDoorCue;
				MovieDoorCue = 0;
				return !Test->TestTrue(TEXT("Leave after the opening door is visible"), ApproachBeyondDoor(World, Pawn, OpenedDoor));
			}
			if (ShootingCue != 0)
				return ShootLiveRabbit(*PC, *Pawn, *Game, *Director);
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
						if (!Test->TestTrue(TEXT("Confirming ammunition loaded the first weapon without a reload or weapon key"), bConfirmedAmmo && Pawn->GetSelectedWeaponSlotNumber() == TestWeaponSlot)) return true;
						if (auto* Input = RemappedInput.Get())
						{
							Input->RemoveMappingContext(AlternateMappings.Get());
							Input->AddMappingContext(OriginalMappings.LoadSynchronous(), OriginalPriority);
						}
						bEnteredFirstFight = Approach(World, Pawn, TEXT("FirstEnemy"), FVector(-230, 0, 45));
						return !Test->TestTrue(TEXT("Approach the first encounter"), bEnteredFirstFight);
					}
					const auto& Prompt = PC->GetVRTrainingInputPrompt();
					if (!Hud || Prompt.Keys.IsEmpty() || bConfirmedAmmo || FScreenshotRequest::IsScreenshotRequested() ||
						World->GetTimeSeconds() < LastKeyTime + .25f) return false;
					const bool bMenuOpen = Pawn->IsAmmoSelectionOpen();
					const TCHAR* Step = nullptr;
					if (Prompt.Kind == EVRTutorialInputKind::AmmoSelect && !bConfirmedAmmo) Step = bMenuOpen ? TEXT("AmmoMenu") : TEXT("AmmoSelect");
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
					bConfirmedAmmo = bMenuOpen;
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
				if (Cue == 5 && FightStage != EFightStage::Complete)
					return CheckFirstFight(*PC, *Pawn, *Game, *Director, *Hud);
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
			const FName RadioKey = Director->GetCurrentRadioKey();
			FText Expected=Game->ResolveLocalizedText(RadioKey,FText::GetEmpty());
			if (RadioKey == HipRadio || RadioKey == AimRadio)
				Expected = FormatCombatRadio(Expected, *Hud, CourseActionKey(*PC, TEXT("/Game/Input/IA_Fire.IA_Fire")), CourseActionKey(*PC, TEXT("/Game/Input/IA_Aim.IA_Aim")));
			if (!Row || !Row->IsVisible() || !Text || !ShowsRadio(Expected, Text->GetText())) return false;
			if (bCourseMovie && Cue >= 9 && Cue <= 11)
			{
				if (MovieReadingCue != Cue)
				{
					MovieReadingCue = Cue;
					MovieReadUntil = World->GetTimeSeconds() + 2.6;
					if (Cue == 10)
					{
						Key(EKeys::LeftShift, IE_Released);
						Key(SprintKey, IE_Released);
					}
				}
				if (World->GetTimeSeconds() < MovieReadUntil) return false;
			}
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
				TestWeaponSlot = FParse::Param(FCommandLine::Get(), TEXT("VRTrainingRemappedWeapon")) ? 2 : 1;
				Ok=Interact(Tagged(World,TEXT("WeaponCrate")),Pawn) && Take(*Game,1001,E::Equipment, TestWeaponSlot - 1) && Take(*Game,2001,E::Inventory);
				Hud->SetHudMode(ETunaSweeperHudMode::None);
				break;
			case 4:
				LastKeyTime = World->GetTimeSeconds();
				if (FParse::Param(FCommandLine::Get(), TEXT("VRTrainingRemappedWeapon")))
					Ok = SetUpRemappedWeapon(*PC);
				Ok &= Test->TestTrue(TEXT("First weapon pickup selects its destination and still needs an ammunition choice"),
					Pawn->GetSelectedWeaponSlotNumber() == TestWeaponSlot && Game->GetWeaponSelectedAmmoItemId(TestWeaponSlot) == INDEX_NONE &&
					Game->GetWeaponLoadedAmmoCount(TestWeaponSlot) == 0);
				break;
			case 5: case 12:
			{
				TActorIterator<AVRTutorialRabbitEnemy> It(World);
				Ok=!!It && ((*It)->IsA<ACompactVRTutorialRabbitEnemy>() == (Cue==5));
				if (Ok && Cue==5)
				{
					FirstRabbit=*It;
					Pawn->SetActorLocation((*It)->GetActorLocation()+FVector(0,-235,46),false,nullptr,ETeleportType::TeleportPhysics);
					break;
				}
				if (Ok) BeginLiveShots(**It, *Game, Cue);
				break;
			}
			case 6:
				if (!Test->TestTrue(TEXT("Both training shots and the rabbit's resumed attack were observed"), FightStage == EFightStage::Complete))
					return true;
				Ok=Loot(8053,5010,E::Equipment) && Approach(World, Pawn, TEXT("FoodCrate"), FVector(-135, 0, 90));
				break;
			case 7:
				Ok=Test->TestTrue(TEXT("Approach and open food crate"), Interact(Tagged(World,TEXT("FoodCrate")),Pawn)) &&
					Test->TestTrue(TEXT("Take food from crate"), Take(*Game,3001,E::Inventory));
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
				[[fallthrough]];
			case 11:
				Ok = Interact(Tagged(World, Cue == 10 ? TEXT("Door") : TEXT("RemotePanel")), Pawn);
				if (Ok && bCourseMovie)
				{
					MovieDoorCue = Cue;
					MovieDoorTravelTime = World->GetTimeSeconds() + 1.2;
				}
				else if (Ok) Ok = ApproachBeyondDoor(World, Pawn, Cue);
				break;
			case 13: Ok=Loot(8056,5001,E::Inventory); break;
			case 14:
			{
				ExtractedGun = Game->GetEquipmentSlots()[TestWeaponSlot - 1].ItemUid;
				ExtractedRounds = Game->GetWeaponLoadedAmmoCount(TestWeaponSlot);
				auto* Hatch=Tagged(World,TEXT("Hatch"));
				Ok=Hatch && Pawn->SetActorLocation(Hatch->GetActorLocation()+FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()),false,nullptr,ETeleportType::TeleportPhysics);
				break;
			}
			}
			return !Test->TestTrue(FString::Printf(TEXT("Gameplay action for cue %02d"),Cue),Ok);
		}
	private:
		FAutomationTestBase* Test;
		const bool bCourseMovie = FParse::Param(FCommandLine::Get(), TEXT("VRCourseMovie"));
		int32 MovieReadingCue = 0, MovieDoorCue = 0;
		double MovieReadUntil = 0., MovieDoorTravelTime = 0.;
		static bool ApproachBeyondDoor(UWorld* World, APawn* Pawn, int32 DoorCue)
		{
			return DoorCue == 10 ? Approach(World, Pawn, TEXT("RemotePanel"), FVector(0, -130, -50))
				: Approach(World, Pawn, TEXT("SecondEnemy"), FVector(0, -235, 16));
		}
		double LastChange=FPlatformTime::Seconds();
		int32 LastCue=0;
		FVector SprintDirection=FVector::ZeroVector;
		FKey SprintKey;
		enum class EFightStage { Encounter, Join, Frozen, HipShot, WaitAfterHip, RejectSecondHipShot, HoldAim, AimedShot, Resume, Complete };
		EFightStage FightStage = EFightStage::Encounter;
		TWeakObjectPtr<AVRTutorialRabbitEnemy> FirstRabbit;
		FKey FireKey, AimKey, MoveKey, AmmoMenuKey;
		FVector StartingPlayerPosition = FVector::ZeroVector, StartingRabbitPosition = FVector::ZeroVector;
		FTransform FrozenRabbitPose;
		FVector FrozenPlayerPosition = FVector::ZeroVector;
		float FrozenPlayerHealth = 0.f, RabbitHealthBeforeShots = 0.f;
		int32 LoadedBeforeShots = 0;
		double FightStageTime = 0.;
		bool bFightScreenshotRequested = false;
		TWeakObjectPtr<AVRTutorialRabbitEnemy> ShootingRabbit;
		int32 ShootingCue = 0, LiveRoundsAtStart = 0, ProjectilesFired = 0;
		double LastLiveShotTime = 0.;
		double MovieDeathTime = -1.;

		void BeginLiveShots(AVRTutorialRabbitEnemy& Rabbit, UTunaSweeperGameInstance& Game, int32 Cue)
		{
			ShootingRabbit = &Rabbit;
			ShootingCue = Cue;
			LiveRoundsAtStart = Game.GetWeaponLoadedAmmoCount(TestWeaponSlot);
			ProjectilesFired = 0;
			LastLiveShotTime = Rabbit.GetWorld()->GetTimeSeconds();
			MovieDeathTime = -1.;
		}

		bool ShootLiveRabbit(ATunaSweeperPlayerController& PC, ATunaSweeperTopDownCharacter& Pawn,
			UTunaSweeperGameInstance& Game, const AVRTutorialDirector& Director)
		{
			UWorld* World = Pawn.GetWorld();
			const double Now = World->GetTimeSeconds();
			const int32 Loaded = Game.GetWeaponLoadedAmmoCount(TestWeaponSlot);
			auto* Rabbit = ShootingRabbit.Get();
			if (MovieDeathTime >= 0.)
			{
				if (Now - MovieDeathTime >= 1.2) ShootingCue = 0;
				return false;
			}
			if (!Director.IsEncounterActive(ShootingCue))
			{
				bool bObservedDeath = Rabbit && Rabbit->IsDead() && Rabbit->GetHealth() <= 0.f;
				// Some chassis spawn their death loot and are destroyed in the same frame as the impact.
				for (TActorIterator<ATunaSweeperLootContainerActor> It(World); !bObservedDeath && It; ++It)
					bObservedDeath = It->GetContentsId() == (ShootingCue == 5 ? 8053 : 8056);
				if (!Test->TestTrue(FString::Printf(TEXT("Encounter %02d ended in a real projectile kill (%d rounds)"), ShootingCue, ProjectilesFired),
					bObservedDeath && ProjectilesFired > 0 && LiveRoundsAtStart - Loaded == ProjectilesFired)) return true;
				if (bCourseMovie) MovieDeathTime = Now;
				else ShootingCue = 0;
				return false;
			}
			if (Now - LastLiveShotTime < .45) return false;
			if (!Test->TestTrue(FString::Printf(TEXT("Encounter %02d has a live target and a loaded pistol (rounds %d, enemy HP %.1f)"),
				ShootingCue, Loaded, Rabbit ? Rabbit->GetHealth() : 0.f), Rabbit && Loaded > 0 && Pawn.GetSelectedWeaponSlotNumber() == TestWeaponSlot)) return true;
			FHitResult AimHit;
			if (!Test->TestTrue(TEXT("The in-game camera ray hits the live rabbit capsule"), PC.PlayerCameraManager &&
				Rabbit->GetCapsuleComponent()->LineTraceComponent(AimHit, PC.PlayerCameraManager->GetCameraLocation(), Rabbit->GetActorLocation(),
					FCollisionQueryParams(SCENE_QUERY_STAT(VRTrainingLiveShot), false)) && AimHit.GetComponent() == Rabbit->GetCapsuleComponent())) return true;
			const auto* Input = Cast<UEnhancedInputComponent>(Pawn.InputComponent);
			const UInputAction* Fire = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Fire.IA_Fire"));
			const FEnhancedInputActionEventBinding* Press = nullptr;
			const FEnhancedInputActionEventBinding* Release = nullptr;
			if (Input && Fire)
			{
				for (const auto& Binding : Input->GetActionEventBindings())
				{
					if (Binding->GetAction() != Fire) continue;
					if (Binding->GetTriggerEvent() == ETriggerEvent::Started) Press = Binding.Get();
					if (Binding->GetTriggerEvent() == ETriggerEvent::Completed) Release = Binding.Get();
				}
			}
			if (!Test->TestTrue(TEXT("The pawn has its normal pistol trigger bindings"), Press && Release)) return true;
			Pawn.SetAimWorldHit(AimHit.ImpactPoint, AimHit);
			Pawn.SetActorRotation(Pawn.GetAimDirection().Rotation());
			int32 Spawned = 0;
			const FDelegateHandle Observer = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&](AActor* Actor)
			{
				if (Actor->IsA<ATunaSweeperProjectile>() && Actor->GetInstigator() == &Pawn) ++Spawned;
			}));
			// Dispatch the normal trigger immediately while the capsule hit is still the pawn's aim intent.
			const FInputActionInstance Action(Fire);
			Press->Execute(Action);
			Release->Execute(Action);
			World->RemoveOnActorSpawnedHandler(Observer);
			LastLiveShotTime = Now;
			ProjectilesFired += Spawned;
			return !Test->TestTrue(TEXT("Pulling the pistol trigger spawned one player projectile and consumed one round"),
				Spawned == 1 && Game.GetWeaponLoadedAmmoCount(TestWeaponSlot) == Loaded - 1);
		}

		bool CheckFirstFight(ATunaSweeperPlayerController& PC, ATunaSweeperTopDownCharacter& Pawn, UTunaSweeperGameInstance& Game,
			const AVRTutorialDirector& Director, const UTunaSweeperGameHudWidget& Hud)
		{
			auto* Rabbit = FirstRabbit.Get();
			if (!Rabbit || Rabbit->IsDead() || !Pawn.GetVitalsComponent())
			{
				Test->AddError(TEXT("The first encounter must remain alive through two intentionally missed shots"));
				return true;
			}
			UWorld* World = Pawn.GetWorld();
			auto* AI = Cast<ATunaSweeperEnemyAIController>(Rabbit->GetController());
			const double Now = World->GetTimeSeconds();
			const double Elapsed = Now - FightStageTime;
			const auto& Prompt = PC.GetVRTrainingInputPrompt();
			const int32 Loaded = Game.GetWeaponLoadedAmmoCount(TestWeaponSlot);
			const float Health = Pawn.GetVitalsComponent()->GetVitalsState().Health;
			const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("VRTrainingCapture"));
			auto SetStage = [&](EFightStage Next)
			{
				FightStage = Next;
				FightStageTime = Now;
				bFightScreenshotRequested = false;
			};
			auto Send = [&PC](const FKey& InputKey, EInputEvent Event)
			{
				PC.InputKey(FInputKeyEventArgs::CreateSimulated(InputKey, Event, Event == IE_Released ? 0.f : 1.f, 1));
			};
			auto Capture = [&](const TCHAR* Filename)
			{
				if (!bCapture) return false;
				if (FScreenshotRequest::IsScreenshotRequested()) return true;
				if (bFightScreenshotRequested) return false;
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Filename, true, false);
				bFightScreenshotRequested = true;
				return true;
			};
			auto CheckRadio = [&](FName ExpectedKey)
			{
				const auto* Row = Hud.GetWidgetFromName(TEXT("TrainingRadioRow"));
				const auto* Bubble = Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("TrainingRadioBubble")));
				const auto* Body = Bubble ? Cast<UTextBlock>(Bubble->GetWidgetFromName(TEXT("BubbleText"))) : nullptr;
				const FText Pattern = Game.ResolveLocalizedText(ExpectedKey, FText::GetEmpty());
				const FText Expected = FormatCombatRadio(Pattern, Hud, FireKey, AimKey);
				return Test->TestTrue(TEXT("The combat radio shows the current lesson and mapped controls"), Director.GetCurrentRadioKey() == ExpectedKey &&
					Row && Row->IsRendered() && Body && !Pattern.IsEmpty()) &&
					Test->TestEqual(TEXT("The actual radio bubble contains the mapped control names"), Body->GetText().ToString(), Expected.ToString());
			};
			auto CheckApproachSight = [&](FHitResult& Hit)
			{
				FCollisionQueryParams Params(SCENE_QUERY_STAT(VRTrainingFightSight), true, Rabbit);
				Params.AddIgnoredActor(&Pawn);
				return !World->LineTraceSingleByChannel(Hit, Rabbit->GetActorLocation() + FVector(0, 0, 55),
					Pawn.GetActorLocation() + FVector(0, 0, 45), TunaSweeperCollisionChannels::Projectile, Params);
			};
			auto DescribeEncounter = [&]()
			{
				FTunaSweeperEnemyCombatDebugSnapshot Snapshot;
				const bool bSnapshot = AI && AI->GetCombatDebugSnapshot(Snapshot);
				FHitResult Hit;
				const bool bClear = CheckApproachSight(Hit);
				const auto* Move = Rabbit->GetCharacterMovement();
				return FString::Printf(TEXT("step=%d kind=%d required=%d aiming=%d loaded=%d hp=%.1f player=%s rabbit=%s ")
					TEXT("startPlayer=%s startRabbit=%s frozenPlayer=%s frozenRabbit=%s distance=%.1f ai=%s ")
					TEXT("aiTick=%d rabbitTick=%d moveTick=%d moveMode=%d velocity=%s suppressed=%d snapshot=%d ")
					TEXT("state=%s remaining=%.2f reason=%s facing=%s engaged=%d targetsPlayer=%d focus=%s ")
					TEXT("directSight=%d controllerLOS=%d projectileLOS=%d blocker=%s/%s"),
					int32(FightStage), int32(Prompt.Kind), Prompt.bRequired, Pawn.IsAiming(), Loaded, Health,
					*Pawn.GetActorLocation().ToCompactString(), *Rabbit->GetActorLocation().ToCompactString(),
					*StartingPlayerPosition.ToCompactString(), *StartingRabbitPosition.ToCompactString(),
					*FrozenPlayerPosition.ToCompactString(), *FrozenRabbitPose.GetLocation().ToCompactString(),
					FVector::Dist2D(Pawn.GetActorLocation(), Rabbit->GetActorLocation()), *GetNameSafe(AI),
					AI && AI->IsActorTickEnabled(), Rabbit->IsActorTickEnabled(), Move->IsComponentTickEnabled(),
					int32(Move->MovementMode), *Move->Velocity.ToCompactString(), Rabbit->IsStandardCombatSuppressed(), bSnapshot,
					*Snapshot.StateLabel, Snapshot.RemainingStateSeconds, *Snapshot.RecentEntryReason, *Snapshot.FacingDirection.ToCompactString(),
					Snapshot.bIsCombatEngaged, AI && AI->IsEngagedWith(&Pawn), *GetNameSafe(AI ? AI->GetFocusActor() : nullptr),
					Snapshot.bHasDirectTargetSight, AI && AI->LineOfSightTo(&Pawn), bClear, *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()));
			};
			auto PlaceOnApproach = [&](ACharacter& Character, const FVector2D& XY)
			{
				FCollisionQueryParams Params(SCENE_QUERY_STAT(VRTrainingFightFloor), false, Rabbit);
				Params.AddIgnoredActor(&Pawn);
				FHitResult Floor;
				const FVector At(XY, Character.GetActorLocation().Z);
				if (!World->LineTraceSingleByChannel(Floor, At + FVector(0, 0, 45), At - FVector(0, 0, 220), ECC_Visibility, Params) ||
					Floor.ImpactNormal.Z < Character.GetCharacterMovement()->GetWalkableFloorZ())
				{
					Test->AddError(FString::Printf(TEXT("Walkable floor missing for %s at %s; hit=%s/%s normal=%s"),
						*Character.GetName(), *At.ToCompactString(), *GetNameSafe(Floor.GetActor()), *GetNameSafe(Floor.GetComponent()),
						*Floor.ImpactNormal.ToCompactString()));
					return false;
				}
				const FVector Position(XY, Floor.ImpactPoint.Z + Character.GetSimpleCollisionHalfHeight() + 2.);
				Character.GetCharacterMovement()->StopMovementImmediately();
				Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
				return Character.GetActorLocation().Equals(Position, 2.);
			};
			auto ReportFailure = [&]()
			{
				Test->AddError(DescribeEncounter());
				return true;
			};
			auto FireAwayFromRabbit = [&]()
			{
				const FVector Away = (Pawn.GetActorLocation() - Rabbit->GetActorLocation()).GetSafeNormal2D();
				Pawn.SetAimWorldPoint(Pawn.GetActorLocation() + Away * 1000.f);
				Send(FireKey, IE_Pressed);
			};
			if ((FightStage != EFightStage::Encounter || FireKey.IsValid()) && Elapsed > 10.)
			{
				Test->AddError(TEXT("Combat practice stalled while waiting for live input or enemy behavior"));
				return ReportFailure();
			}
			switch (FightStage)
			{
			case EFightStage::Encounter:
			{
				if (!FireKey.IsValid())
				{
					if (bCapture && (FPlatformTime::Seconds() - LastChange < .75 || Capture(TEXT("TrainingRabbitEncounter.png")))) return false;
					if (Prompt.Kind != EVRTutorialInputKind::HipFire || Prompt.Keys.IsEmpty()) return false;
					FireKey = CourseActionKey(PC, TEXT("/Game/Input/IA_Fire.IA_Fire"));
					AimKey = CourseActionKey(PC, TEXT("/Game/Input/IA_Aim.IA_Aim"));
					MoveKey = CourseActionKey(PC, TEXT("/Game/Input/IA_Move.IA_Move"), EKeys::W);
					const auto AmmoKeys = PC.GetAmmoSelectKeys();
					if (!Test->TestTrue(TEXT("Uncommitted combat offers hip fire and leaves movement available"),
						!Prompt.bRequired && Prompt.Keys.Contains(FireKey) && AimKey.IsValid() && MoveKey.IsValid() && !AmmoKeys.IsEmpty() && Loaded >= 2)) return ReportFailure();
					AmmoMenuKey = AmmoKeys[0];
					LoadedBeforeShots = Loaded;
					RabbitHealthBeforeShots = Rabbit->GetHealth();
					if (!Test->TestTrue(TEXT("Both actors stand on the mapped western encounter approach"),
						AI && PlaceOnApproach(Pawn, FVector2D(-400, -1500)) && PlaceOnApproach(*Rabbit, FVector2D(55, -1438)))) return ReportFailure();
					StartingPlayerPosition = Pawn.GetActorLocation();
					StartingRabbitPosition = Rabbit->GetActorLocation();
					const FRotator Facing = (StartingPlayerPosition - StartingRabbitPosition).GetSafeNormal2D().Rotation();
					Rabbit->SetActorRotation(Facing, ETeleportType::TeleportPhysics);
					AI->SetControlRotation(Facing);
					FHitResult Sight;
					if (!Test->TestTrue(TEXT("The western encounter approach has a clear line of fire"), CheckApproachSight(Sight))) return ReportFailure();
					Test->AddInfo(FString(TEXT("First encounter approach ")) + DescribeEncounter());
					FightStageTime = Now;
					return false;
				}
				// Observe normal target acquisition and real approach before pausing the same pursuit.
				if (!AI || !AI->IsEngagedWith(&Pawn) || FVector::Dist2D(Pawn.GetActorLocation(), Rabbit->GetActorLocation()) >
					FVector::Dist2D(StartingPlayerPosition, StartingRabbitPosition) - 15.) return false;
				Send(AimKey, IE_Pressed);
				SetStage(EFightStage::Join);
				break;
			}
			case EFightStage::Join:
				if (Elapsed < .15 || Director.GetCurrentRadioKey() != HipRadio) return false;
				if (!Test->TestTrue(TEXT("Pressing aim first joins and freezes the encounter without aiming or firing"),
					Prompt.Kind == EVRTutorialInputKind::HipFire && Prompt.bRequired && !Pawn.IsAiming() &&
					Rabbit->IsStandardCombatSuppressed() && Loaded == LoadedBeforeShots) || !CheckRadio(HipRadio)) return ReportFailure();
				Send(AimKey, IE_Released);
				{
					const FVector TowardPlayer = (StartingPlayerPosition - Rabbit->GetActorLocation()).GetSafeNormal2D();
					const FVector InRange = Rabbit->GetActorLocation() + TowardPlayer * Rabbit->GetMeleeAttackRange() * .75f;
					if (!Test->TestTrue(TEXT("The close-range freeze check stays on the verified approach"),
						PlaceOnApproach(Pawn, FVector2D(InRange)))) return ReportFailure();
				}
				FrozenPlayerPosition = Pawn.GetActorLocation();
				FrozenPlayerHealth = Health;
				FrozenRabbitPose = Rabbit->GetActorTransform();
				if (!Test->TestFalse(TEXT("Even an in-range attack is rejected during the lesson"), Rabbit->AttackTarget(&Pawn))) return ReportFailure();
				Send(MoveKey, IE_Pressed);
				Send(AmmoMenuKey, IE_Pressed);
				SetStage(EFightStage::Frozen);
				break;
			case EFightStage::Frozen:
				if (Elapsed < 1.8) return false;
				if (!Test->TestTrue(TEXT("During a full attack cooldown the rabbit remains still, the player unharmed, and unrelated controls blocked"),
					Rabbit->GetActorTransform().Equals(FrozenRabbitPose, .5f) && FMath::IsNearlyEqual(Health, FrozenPlayerHealth) &&
					FVector::DistSquared2D(Pawn.GetActorLocation(), FrozenPlayerPosition) < 2.f && !Pawn.IsAmmoSelectionOpen() &&
					!Pawn.IsAiming() && Prompt.Kind == EVRTutorialInputKind::HipFire && Prompt.bRequired && Loaded == LoadedBeforeShots)) return ReportFailure();
				if (Capture(TEXT("TrainingCombatHip.png"))) return false;
				Send(MoveKey, IE_Released);
				Send(AmmoMenuKey, IE_Released);
				FireAwayFromRabbit();
				SetStage(EFightStage::HipShot);
				break;
			case EFightStage::HipShot:
				if (Loaded == LoadedBeforeShots) return false;
				Send(FireKey, IE_Released);
				if (!Test->TestEqual(TEXT("A real hip shot consumed exactly one round"), Loaded, LoadedBeforeShots - 1)) return ReportFailure();
				SetStage(EFightStage::WaitAfterHip);
				break;
			case EFightStage::WaitAfterHip:
				if (Elapsed < .6 || Director.GetCurrentRadioKey() != AimRadio) return false;
				if (!Test->TestTrue(TEXT("The first miss advances to aiming and keeps the rabbit inactive"), Prompt.Kind == EVRTutorialInputKind::Aim &&
					Prompt.bRequired && Prompt.Keys.Contains(AimKey) && !Pawn.IsAiming() && Rabbit->IsStandardCombatSuppressed() &&
					Rabbit->GetActorTransform().Equals(FrozenRabbitPose, .5f) && FMath::IsNearlyEqual(Rabbit->GetHealth(), RabbitHealthBeforeShots)) ||
					!CheckRadio(AimRadio)) return ReportFailure();
				FireAwayFromRabbit();
				SetStage(EFightStage::RejectSecondHipShot);
				break;
			case EFightStage::RejectSecondHipShot:
				if (Elapsed < .2) return false;
				Send(FireKey, IE_Released);
				if (!Test->TestTrue(TEXT("An extra un-aimed trigger press cannot consume the second round or end the lesson"),
					Loaded == LoadedBeforeShots - 1 && Prompt.Kind == EVRTutorialInputKind::Aim && !Pawn.IsAiming())) return ReportFailure();
				Send(AimKey, IE_Pressed);
				SetStage(EFightStage::HoldAim);
				break;
			case EFightStage::HoldAim:
				if (Elapsed < .2) return false;
				if (!Test->TestTrue(TEXT("The held aim control arms the fire instruction, with the enemy and health still unchanged"),
					Pawn.IsAiming() && Prompt.Kind == EVRTutorialInputKind::Fire && Prompt.bRequired && Prompt.Keys.Contains(FireKey) &&
					Rabbit->IsStandardCombatSuppressed() && Rabbit->GetActorTransform().Equals(FrozenRabbitPose, .5f) &&
					FMath::IsNearlyEqual(Health, FrozenPlayerHealth)) || !CheckRadio(AimRadio)) return ReportFailure();
				if (Capture(TEXT("TrainingCombatAimed.png"))) return false;
				// Restore the known pursuit lane before the aimed shot releases the rabbit.
				{
					FHitResult Sight;
					if (!Test->TestTrue(TEXT("The resumed pursuit starts on the same clear approach as before the freeze"),
						PlaceOnApproach(Pawn, FVector2D(StartingPlayerPosition)) && CheckApproachSight(Sight))) return ReportFailure();
				}
				FireAwayFromRabbit();
				SetStage(EFightStage::AimedShot);
				break;
			case EFightStage::AimedShot:
				if (Loaded == LoadedBeforeShots - 1) return false;
				Send(FireKey, IE_Released);
				Send(AimKey, IE_Released);
				if (!Test->TestEqual(TEXT("A real shot while aim was held consumed the second round"), Loaded, LoadedBeforeShots - 2)) return ReportFailure();
				SetStage(EFightStage::Resume);
				Test->AddInfo(FString(TEXT("First encounter released ")) + DescribeEncounter());
				break;
			case EFightStage::Resume:
				if (Prompt.Kind != EVRTutorialInputKind::None || Rabbit->IsStandardCombatSuppressed() ||
					!AI || !AI->IsEngagedWith(&Pawn) || FVector::Dist2D(Pawn.GetActorLocation(), Rabbit->GetActorLocation()) >
					FVector::Dist2D(FrozenRabbitPose.GetLocation(), StartingPlayerPosition) - 15. || Health >= FrozenPlayerHealth) return false;
				if (!Test->TestEqual(TEXT("Both misses completed training before the live rabbit pursued and hit the player"), Rabbit->GetHealth(), RabbitHealthBeforeShots)) return ReportFailure();
				BeginLiveShots(*Rabbit, Game, 5);
				SetStage(EFightStage::Complete);
				break;
			default: break;
			}
			return false;
		}
		bool bCartonPhoto = false;
		int32 DragStep = 0;
		int32 QuickSlotIndex = INDEX_NONE;
		FKey UseKey, WrongKey;
		bool bAssignedFood = false;
		bool bTriedWrongKey = false;
		bool bSentUseKey = false;
		int32 TestWeaponSlot = 1;
		FGuid ExtractedGun;
		int32 ExtractedRounds = 0;
		FString LastKeycapCheck;
		TSoftObjectPtr<UInputMappingContext> OriginalMappings;
		TWeakObjectPtr<UInputMappingContext> AlternateMappings;
		TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> RemappedInput;
		int32 OriginalPriority = 0;

		bool SetUpRemappedWeapon(ATunaSweeperPlayerController& PC)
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

		bool bConfirmedAmmo = false;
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
