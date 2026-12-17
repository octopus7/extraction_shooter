#if WITH_DEV_AUTOMATION_TESTS
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatClearable.h"
#include "Retreat/RetreatBuilder.h"
#include "ImageUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Player/TunaSweeperPlayerController.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "Misc/AutomationTest.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationEditorCommon.h"

namespace RetreatPlayTest
{
	struct FIsolatedSlot
	{
		FString Root = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense/RetreatPlay") / FGuid::NewGuid().ToString();

		~FIsolatedSlot()
		{
			TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(FString());
			IFileManager::Get().DeleteDirectory(*Root, false, true);
		}
	};

	class FVisit : public IAutomationLatentCommand
	{
	public:
		FVisit(FAutomationTestBase* InTest, TSharedRef<FIsolatedSlot> InSlot)
			: Test(InTest), Slot(InSlot) {}

		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Started > 45)
			{
				Test->AddError(FString::Printf(TEXT("Timed out at retreat play step %d"), Step));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? World->GetFirstPlayerController() : nullptr;
			APawn* Player = PC ? PC->GetPawn() : nullptr;
			auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			if (!Player || !Game || World->GetTimeSeconds() < 0.8f) return false;

			const FString Path = Slot->Root / TEXT("TunaSweeperSave_Slot01/WildwoodRetreat.sav");
			if (Step == 0)
			{
				TActorIterator<ARetreatBoundary> Area(World);
				if (!Test->TestTrue(TEXT("Boundary loaded"), static_cast<bool>(Area))) return true;
				Test->TestTrue(TEXT("Clearing and beds share the grounds, bridge excluded"),
					Area->ContainsPoint(FVector(300, -1000, 0)) && Area->ContainsPoint(FVector(-2400, -1200, 0)) &&
					!Area->ContainsPoint(FVector(-500, 2300, 0)));
				TSet<FName> Ids;
				TSet<UClass*> Kinds;
				for (TActorIterator<ARetreatClearable> It(World); It; ++It)
				{
					Test->TestTrue(TEXT("Unique editable placement inside the boundary"),
						It->CanClear() && !Ids.Contains(It->PersistentId) && Area->ContainsPoint(It->GetActorLocation()));
					Ids.Add(It->PersistentId);
					if (!Kinds.Contains(It->GetClass()))
					{
						Kinds.Add(It->GetClass());
						Removed.Add(*It);
						Test->TestFalse(TEXT("Localized prompt"), It->GetInteractionDisplayName().IsEmpty());
						Player->SetActorLocation(It->GetActorLocation() + FVector(70, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
						Test->TestTrue(TEXT("Interact once"), It->RequestInteraction(Player));
						Test->TestTrue(TEXT("Cleared item no longer blocks or interacts"),
							It->IsHidden() && !It->GetActorEnableCollision() && !It->RequestInteraction(Player));
					}
				}
				Test->TestEqual(TEXT("Tree, weeds, path and bed"), Kinds.Num(), 4);
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Pressed, 1.f, 1));
				Since = Now;
				++Step;
				return false;
			}
			if (Step == 1)
			{
				if (Now - Since < 2.75) return false;
				Test->TestFalse(TEXT("No save during held movement"), FPaths::FileExists(Path));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Released, 0.f, 1));
				Since = Now;
				++Step;
				return false;
			}
			if (!FPaths::FileExists(Path)) return false;
			Test->TestTrue(TEXT("Deferred until idle"), Now - Since > 1.6);
			Test->TestFalse(TEXT("Changes coalesced into one write"), FPaths::FileExists(Path + TEXT(".previous")));
			if (TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex() > 1)
			{
				Test->TestTrue(TEXT("Select clean slot"), Game->SetActiveSaveSlotIndex(2));
				for (auto Object : Removed)
				{
					Test->TestTrue(TEXT("Clean slot restores object"), Object.IsValid() && Object->CanClear() && !Object->IsHidden());
				}
			}
			Test->TestTrue(TEXT("Reload first slot"), Game->SetActiveSaveSlotIndex(1));
			for (auto Object : Removed)
			{
				Test->TestTrue(TEXT("Restore each removal"), Object.IsValid() && Object->IsHidden() && !Object->CanClear());
			}
			return true;
		}

	private:
		FAutomationTestBase* Test;
		TSharedRef<FIsolatedSlot> Slot;
		TArray<TWeakObjectPtr<ARetreatClearable>> Removed;
		double Started = FPlatformTime::Seconds();
		double Since = 0;
		int32 Step = 0;
	};

	class FConstruction : public IAutomationLatentCommand
	{
	  public:
		FConstruction(FAutomationTestBase* InTest, TSharedRef<FIsolatedSlot> InSlot) : Test(InTest), Slot(InSlot)
		{
		}

		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Started > 50.)
			{
				Test->AddError(FString::Printf(TEXT("Construction timed out at %d"), Step));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? World->GetFirstPlayerController() : nullptr;
			auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!PC || !Pawn || !Game || World->GetTimeSeconds() < 1.) return false;
			TActorIterator<ARetreatBuilder> It(World);
			if (!Test->TestTrue(TEXT("Local building session spawned"), bool(It))) return true;
			auto* Builder = *It;
			const auto& Plans = Builder->Buildings();
			auto Press = [PC](FKey Key)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f, 1));
			};
			auto Floor = [&](double X, double Y, EInputEvent Event)
			{ return Builder->Pointer(FVector(X, Y, 1200), FVector(0, 0, -1), Event); };
			auto Wall = [&](double Y, EInputEvent Event)
			{ return Builder->Pointer(FVector(-200, Y, 550), FVector(1, 0, -1).GetSafeNormal(), Event); };
			auto Solid = [&](double Y, double Z)
			{
				FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatWallTest), false, Pawn);
				return World->LineTraceTestByChannel(FVector(135, Y, Z), FVector(270, Y, Z), ECC_Pawn, Query);
			};

			if (Step == 0)
			{
				if (FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture")))
					Game->SetTextLanguageOverride(ETunaSweeperItemTextLanguage::Korean);
				Pawn->SetActorLocation(FVector(200, -1000, 95), false, nullptr, ETeleportType::TeleportPhysics);
				auto* HUD = CastChecked<ATunaSweeperPlayerController>(PC)->GetGameHudWidget();
				if (!Test->TestNotNull(TEXT("Gameplay HUD ready"), HUD)) return true;
				InitialVisibility = HUD->GetVisibility();
				Press(EKeys::B);
				if (!Test->TestTrue(TEXT("B enters build mode"), Builder->IsEditing())) return true;
				Test->TestTrue(TEXT("Character leaves the lot while editing"),
				               Pawn->IsHidden() && !Pawn->GetActorEnableCollision() && PC->IsMoveInputIgnored());
				Floor(-500, 2300, IE_Pressed);
				Test->TestFalse(TEXT("Bridge outside edit zone"), Floor(-500, 2300, IE_Released));
				Floor(300, -1200, IE_Pressed);
				Press(EKeys::RightMouseButton);
				Test->TestTrue(TEXT("Cancel leaves no plan"), Plans.IsEmpty());
				Floor(300, -1200, IE_Pressed);
				if (!Test->TestTrue(TEXT("Draw 6x4 room"), Floor(500, -800, IE_Released)) || Plans.Num() != 1)
					return true;
				Test->TestEqual(TEXT("Six floor tiles"), Plans[0].Floors.Num(), 6);
				Floor(300, -600, IE_Pressed);
				Press(EKeys::V);
				if (!Test->TestTrue(TEXT("V restores pawn, camera and controls"),
				                    Builder->IsWalking() && !Builder->IsEditing() && !Pawn->IsHidden() &&
				                    Pawn->GetActorEnableCollision() && PC->GetViewTarget() == Pawn &&
				                    !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored())) return true;
				Test->TestTrue(TEXT("Blocked location moved outside the new closed room"),
				               Pawn->GetActorLocation().X < 163 &&
				               FVector::Dist2D(Pawn->GetActorLocation(), FVector(200, -1000, 95)) < 120.);
				Test->TestFalse(TEXT("Walking cannot place a floor"), Floor(300, -600, IE_Pressed));
				Test->TestTrue(TEXT("Preview hides conflicting combat shortcut"),
				               HUD->GetVisibility() == ESlateVisibility::Collapsed);
				Press(EKeys::V);
				Test->TestFalse(TEXT("Interrupted stroke stays canceled"), Floor(300, -600, IE_Released));
				Test->TestEqual(TEXT("No new tile on return"), Plans[0].Floors.Num(), 6);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestTrue(TEXT("Undo history survives walking"), Plans.IsEmpty());
				Floor(300, -1200, IE_Pressed);
				if (!Test->TestTrue(TEXT("Floor tool retained"), Floor(500, -800, IE_Released))) return true;
				Test->TestTrue(TEXT("Outer wall blocks pawn"), Solid(-800, 145));
				Test->TestFalse(
				    TEXT("No internal dividing wall"),
				    World->LineTraceTestByChannel(FVector(300, -1100, 145), FVector(500, -1100, 145), ECC_Pawn));
				Press(EKeys::Two);
				Floor(100, -1200, IE_Pressed);
				Test->TestTrue(TEXT("Attach porch"), Floor(100, -800, IE_Released));
				Test->TestEqual(TEXT("Nine floor tiles"), Plans[0].Floors.Num(), 9);
				Press(EKeys::Three);
				Wall(-800, IE_Pressed);
				Test->TestTrue(TEXT("Cut door"), Wall(-800, IE_Released));
				Press(EKeys::Four);
				Wall(-1100, IE_Pressed);
				if (!Test->TestTrue(TEXT("Window across floor seam"), Wall(-1100, IE_Released)) ||
				    Plans[0].Openings.Num() != 2)
					return true;
				Test->TestTrue(TEXT("Window blocks walking through"), Solid(-1100, 150));
				const FGuid Window = Plans[0].Openings.Last().Id;
				Wall(-1130, IE_Pressed);
				Test->TestTrue(TEXT("Drag window by frame offset"), Wall(-1080, IE_Released));
				Test->TestTrue(TEXT("Window identity and new center"), Plans[0].Openings.Num() == 2 &&
				                                                           Plans[0].Openings.Last().Id == Window &&
				                                                           Plans[0].Openings.Last().Along == 250);
				Press(EKeys::Three);
				Wall(-1050, IE_Pressed);
				Test->TestFalse(TEXT("Door cannot overwrite window"), Wall(-1050, IE_Released));
				Press(EKeys::One);
				Floor(100, -800, IE_Pressed);
				Test->TestFalse(TEXT("Porch enclosure cannot silently delete door"), Floor(100, -800, IE_Released));
				Test->TestTrue(TEXT("Keep original porch"), !Plans[0].Inside({-1, 2}) && Plans[0].Openings.Num() == 2);
				Press(EKeys::Five);
				Wall(-1160, IE_Pressed);
				Test->TestTrue(TEXT("Change one wall finish"), Wall(-1160, IE_Released));
				Press(EKeys::Six);
				Wall(-1050, IE_Pressed);
				Test->TestTrue(TEXT("Remove window"), Wall(-1050, IE_Released));
				Test->TestEqual(TEXT("Door retained"), Plans[0].Openings.Num(), 1);
				Test->TestTrue(TEXT("Filled wall blocks"), Solid(-1050, 155));
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestEqual(TEXT("Undo restores window"), Plans[0].Openings.Num(), 2);
				Press(EKeys::Four);
				const FVector RearEye(1000, -1000, 550);
				const FVector RearRay = FVector(-1, 0, -1).GetSafeNormal();
				Builder->Pointer(RearEye, RearRay, IE_Pressed);
				Test->TestTrue(TEXT("Fit rear window"), Builder->Pointer(RearEye, RearRay, IE_Released));
				const FVector SideEye(400, -1700, 550);
				const FVector SideRay = FVector(0, 1, -1).GetSafeNormal();
				Builder->Pointer(SideEye, SideRay, IE_Pressed);
				Test->TestTrue(TEXT("Fit side window"), Builder->Pointer(SideEye, SideRay, IE_Released));
				BuildingId = Plans[0].Id;
				Press(EKeys::Three);
				Since = Now;
				++Step;
				return false;
			}
			if (Step == 1)
			{
				const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture"));
				if (++Frames < (bCapture ? 45 : 2) || Now - Since < (bCapture ? 2.5 : .3)) return false;
				Test->TestTrue(TEXT("Build camera stays active"), Builder->IsEditing());
				Test->TestNotNull(TEXT("Build overlay HUD"), PC->GetHUD());
				if (bCapture)
				{
					const auto Viewport = GEngine->GetGameViewportWidget();
					TArray<FColor> Pixels;
					FIntVector Size = FIntVector::ZeroValue;
					if (Test->TestTrue(TEXT("Capture construction view"),
					                   Viewport.IsValid() && FSlateApplication::Get().TakeScreenshot(
					                                             Viewport.ToSharedRef(), Pixels, Size)))
					{
						TArray64<uint8> Png;
						FImageUtils::PNGCompressImageArray(
						    Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
						Test->TestTrue(TEXT("Save construction view"),
						               FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() /
						                                                   TEXT("WildwoodRetreat/Construction.png"))));
					}
					Game->SetTextLanguageOverride({});
				}
				Press(EKeys::B);
				Test->TestFalse(TEXT("Close restores gameplay"),
				                Builder->IsEditing() || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored());
				auto* HUD = CastChecked<ATunaSweeperPlayerController>(PC)->GetGameHudWidget();
				Test->TestTrue(TEXT("Close restores previous HUD"), HUD && HUD->GetVisibility() == InitialVisibility);
				Pawn->SetActorLocation(FVector(-85, -800, 95), false, nullptr, ETeleportType::TeleportPhysics);
				Since = Now;
				++Step;
				return false;
			}
			if (Step == 2)
			{
				if (Pawn->GetActorLocation().X < 275 && Now - Since < 4.)
				{
					Pawn->AddMovementInput(FVector::ForwardVector, 1.f, true);
					return false;
				}
				Test->TestTrue(
				    FString::Printf(TEXT("Walk from lawn through door at %s"), *Pawn->GetActorLocation().ToString()),
				    Pawn->GetActorLocation().X >= 275 &&
				        FMath::IsNearlyEqual(Pawn->GetActorLocation().Z - Pawn->GetSimpleCollisionHalfHeight(),
				                             double(RetreatLayout::Deck), 5.));
				Test->TestFalse(TEXT("Nearby door opens a clear passage"), Solid(-800, 145));
				Test->TestTrue(TEXT("Above door remains solid"), Solid(-800, 294));
				Pawn->SetActorLocation(FVector(-240, -800, 100), false, nullptr, ETeleportType::TeleportPhysics);
				if (auto* Movement = Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
				Since = Now;
				++Step;
				return false;
			}
			const FString Saved = Slot->Root / TEXT("TunaSweeperSave_Slot01/WildwoodRetreat.sav");
			if (!FPaths::FileExists(Saved) || Now - Since < 2.3) return false;
			Test->TestTrue(TEXT("Door closes again"), Solid(-800, 145));
			if (TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex() > 1)
			{
				Test->TestTrue(TEXT("Switch to unused slot"), Game->SetActiveSaveSlotIndex(2));
				Test->TestTrue(TEXT("Empty slot clears geometry"), Builder->Buildings().IsEmpty());
				Test->TestFalse(TEXT("No stale wall"), Solid(-800, 145));
			}
			Test->TestTrue(TEXT("Restore building slot"), Game->SetActiveSaveSlotIndex(1));
			const auto& Loaded = Builder->Buildings();
			Test->TestTrue(TEXT("Restore exact building after idle save"),
			               Loaded.Num() == 1 && Loaded[0].Id == BuildingId && Loaded[0].Openings.Num() == 4 &&
			                   Loaded[0].Timber.Num() == 1 && Loaded[0].Floors.Num() == 9);
			Test->TestTrue(TEXT("Restored collision"), Solid(-1050, 155));
			return true;
		}

	  private:
		FAutomationTestBase* Test;
		TSharedRef<FIsolatedSlot> Slot;
		FGuid BuildingId;
		ESlateVisibility InitialVisibility = ESlateVisibility::Visible;
		double Started = FPlatformTime::Seconds(), Since = 0;
		int32 Step = 0, Frames = 0;
	};

	class FStairWalk : public IAutomationLatentCommand
	{
	  public:
		FStairWalk(FAutomationTestBase* InTest, TSharedRef<FIsolatedSlot> InSlot) : Test(InTest), Slot(InSlot)
		{
		}

		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Started > 150.)
			{
				Test->AddError(FString::Printf(TEXT("Stair walk timed out at step %d"), Step));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? World->GetFirstPlayerController() : nullptr;
			auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!PC || !Game || !Pawn || World->GetTimeSeconds() < 1.) return false;
			TActorIterator<ARetreatBuilder> It(World);
			if (!Test->TestTrue(TEXT("Build system exists"), bool(It))) return true;
			auto* Builder = *It;
			auto Press = [&](FKey Key)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f, 1));
			};
			auto Drag = [&](int32 X, int32 Y, int32 X2, int32 Y2)
			{
				Builder->Pointer(FVector(X, Y, 1200), -FVector::UpVector, IE_Pressed);
				return Builder->Pointer(FVector(X2, Y2, 1200), -FVector::UpVector, IE_Released);
			};
			auto FloorAt = [&](int32 X, int32 Y)
			{
				FCollisionQueryParams Query(SCENE_QUERY_STAT(StairCheck), false, Pawn);
				return World->LineTraceTestByChannel(FVector(X, Y, 331), FVector(X, Y, 307), ECC_Pawn, Query);
			};
			const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture"));
			auto Advance = [&]()
			{
				++Step;
				Since = Now;
				Frames = 0;
				return false;
			};
			if (Step == 0)
			{
				if (bCapture) Game->SetTextLanguageOverride(ETunaSweeperItemTextLanguage::Korean);
				Press(EKeys::B);
				if (!Test->TestTrue(TEXT("Draw room"), Drag(300, -1200, 500, -800))) return true;
				Press(EKeys::Two);
				Test->TestTrue(TEXT("Porch leading to staircase"), Drag(100, -1200, 100, -800));
				auto Cut = [&](double Y)
				{
					const FVector Eye(-200, Y, 550);
					const FVector Ray = FVector(1, 0, -1).GetSafeNormal();
					Builder->Pointer(Eye, Ray, IE_Pressed);
					return Builder->Pointer(Eye, Ray, IE_Released);
				};
				Press(EKeys::Three);
				Test->TestTrue(TEXT("Door at foot of stairs"), Cut(-1190));
				Press(EKeys::Four);
				Test->TestTrue(TEXT("Window facing stairwell"), Cut(-900));
				Press(EKeys::Seven);
				Test->TestFalse(TEXT("The short axis has no room for the landing"), Drag(400, -1000, 400, -1000));
				Press(EKeys::R);
				if (!Test->TestTrue(TEXT("Start stairs before upper floor"), Drag(400, -1000, 400, -1000))) return true;
				Test->TestTrue(TEXT("Automatic arrival pad"), FloorAt(340, -1180));
				Test->TestFalse(TEXT("No unwanted floor on opposite side"), FloorAt(540, -800));
				Press(EKeys::Eight);
				Test->TestFalse(TEXT("An overhang is rejected"), Drag(300, -1200, 100, -1200));
				Test->TestTrue(TEXT("Draw over stairs"), Drag(300, -1200, 500, -800));
				Test->TestFalse(TEXT("Opening stays clear"), FloorAt(340, -960));
				Builder->SelectTool(ERetreatTool::Undo);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestFalse(TEXT("Landing removed on undo"), FloorAt(340, -1180));
				if (!Test->TestTrue(TEXT("Build full upper first"), Drag(300, -1200, 500, -800))) return true;
				Test->TestTrue(TEXT("Full floor before stair cut"), FloorAt(340, -960));
				Press(EKeys::Seven);
				if (!Test->TestTrue(TEXT("Insert stairs"), Drag(400, -1000, 400, -1000))) return true;
				Press(EKeys::Three);
				Builder->Pointer(FVector(-200, -1190, 550), FVector(1, 0, -1).GetSafeNormal(), IE_Pressed);
				Test->TestFalse(
				    TEXT("Reject moving the entry into the stairwell"),
				    Builder->Pointer(FVector(1000, -1000, 550), FVector(-1, 0, -1).GetSafeNormal(), IE_Released));
				Press(EKeys::Seven);
				const auto& Plan = Builder->Buildings()[0];
				if (!Test->TestEqual(TEXT("Single stair"), Plan.Stairs.Num(), 1)) return true;
				Id = Plan.Stairs[0].Id;
				Test->TestFalse(TEXT("Opening through two rows"), FloorAt(340, -960));
				Test->TestTrue(TEXT("Narrow strip retained"), FloorAt(550, -960));
				Test->TestTrue(TEXT("Move stairs"), Drag(460, -1000, 510, -1000));
				Test->TestTrue(TEXT("Old opening closes"), FloorAt(300, -960));
				Test->TestFalse(TEXT("New opening cut"), FloorAt(550, -960));
				Test->TestTrue(TEXT("Preserve stair identity"), Plan.Stairs.Num() == 1 && Plan.Stairs[0].Id == Id);
				Builder->SelectTool(ERetreatTool::Undo);
				Press(EKeys::Six);
				Test->TestTrue(TEXT("Remove staircase"), Drag(460, -1000, 460, -1000));
				Test->TestTrue(TEXT("Rebuild entire deck"), FloorAt(340, -960));
				Builder->SelectTool(ERetreatTool::Undo);
				Press(EKeys::Tab);
				Test->TestFalse(TEXT("Protect arrival pad"), Drag(340, -1180, 340, -1180));
				Test->TestTrue(TEXT("Remove a different upper tile"), Drag(550, -800, 550, -800));
				Test->TestFalse(TEXT("Only upper tile goes away"), FloorAt(550, -800));
				Builder->SelectTool(ERetreatTool::Undo);
				Press(EKeys::Tab);
				Test->TestFalse(TEXT("Cannot remove support"), Drag(550, -800, 550, -800));
				// Pave the approach in freehand strokes. One stroke can span several frames.
				Test->TestTrue(TEXT("Grass on a new slot"), Builder->Paths().IsEmpty());
				Press(EKeys::Nine);
				Test->TestFalse(TEXT("Cannot paint outside the bank"), Drag(10000, 9000, 10000, 9000));
				Test->TestFalse(TEXT("Cannot paint through a house"), Drag(350, -1000, 350, -1000));
				Builder->Pointer(FVector(-210, -1930, 900), -FVector::UpVector, IE_Pressed);
				Press(EKeys::RightMouseButton);
				Test->TestTrue(TEXT("Canceled strokes leave no path"), Builder->Paths().IsEmpty());
				Builder->Pointer(FVector(-210, -1930, 900), -FVector::UpVector, IE_Pressed);
				Builder->Pointer(FVector(-125, -1630, 900), -FVector::UpVector, IE_Axis);
				Test->TestTrue(TEXT("Dirt path bends toward porch"),
				               Builder->Pointer(FVector(-240, -1190, 900), -FVector::UpVector, IE_Released));
				const auto Dirt = Builder->Paths();
				const FIntPoint Common(-5, -24);
				if (!Test->TestTrue(TEXT("Dirt deposited"), Dirt.FindRef(Common) == ERetreatPath::Dirt)) return true;
				Press(EKeys::Zero);
				auto Pave = [&]()
				{
					Builder->Pointer(FVector(-30, -1190, 900), -FVector::UpVector, IE_Pressed);
					Builder->Pointer(FVector(-240, -1190, 900), -FVector::UpVector, IE_Axis);
					Builder->Pointer(FVector(-280, -900, 900), -FVector::UpVector, IE_Axis);
					Builder->Pointer(FVector(-170, -600, 900), -FVector::UpVector, IE_Axis);
					return Builder->Pointer(FVector(75, -310, 900), -FVector::UpVector, IE_Released);
				};
				Test->TestTrue(TEXT("Replace part of the soil with paving"),
				               Pave() && Builder->Paths().FindRef(Common) == ERetreatPath::Stone);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestTrue(TEXT("Single undo restores dirt and grass"),
				               Builder->Paths().OrderIndependentCompareEqual(Dirt));
				Test->TestTrue(TEXT("Repeat stroke"), Pave());
				SavedPaths = Builder->Paths();
				Press(EKeys::Six);
				Test->TestTrue(TEXT("Return a stroke to grass"),
				               Drag(-240, -1190, -280, -900) && !Builder->Paths().Contains(Common));
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestTrue(TEXT("Undo restores paving"), Builder->Paths().OrderIndependentCompareEqual(SavedPaths));
				Press(EKeys::One);
				Test->TestFalse(TEXT("Cannot cover paving with a building"), Drag(-250, -1050, -250, -1050));
				Press(EKeys::MouseScrollDown);
				Press(EKeys::MouseScrollDown);
				Press(EKeys::Seven);
				return Advance();
			}
			if (Step == 1 || Step == 2)
			{
				if (++Frames < (bCapture ? 40 : 3) || Now - Since < (bCapture ? 1.2 : .1)) return false;
				if (bCapture)
				{
					const auto View = GEngine->GetGameViewportWidget();
					TArray<FColor> Pixels;
					FIntVector Size = FIntVector::ZeroValue;
					if (Test->TestTrue(TEXT("Stairs view"), View.IsValid() && FSlateApplication::Get().TakeScreenshot(
					                                                              View.ToSharedRef(), Pixels, Size)))
					{
						TArray64<uint8> Png;
						FImageUtils::PNGCompressImageArray(
						    Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
						const auto Output = FPaths::ProjectSavedDir() / TEXT("WildwoodRetreat") /
						                    (Step == 1 ? TEXT("Stairs.png") : TEXT("UpperFloor.png"));
						Test->TestTrue(TEXT("Save floor preview"), FFileHelper::SaveArrayToFile(Png, *Output));
					}
				}
				if (Step == 1)
				{
					Press(EKeys::Eight);
					return Advance();
				}
				const auto* Camera = PC->GetViewTarget();
				const auto CameraPose = Camera->GetActorTransform();
				Builder->SelectTool(ERetreatTool::Walk);
				if (!Test->TestTrue(TEXT("Walk toolbar action"), Builder->IsWalking())) return true;
				Press(EKeys::V);
				Test->TestTrue(TEXT("V resumes the same upper camera pose"),
				               Builder->IsEditing() && PC->GetViewTarget() == Camera &&
				                   Camera->GetActorTransform().Equals(CameraPose, .01));
				Press(EKeys::Six);
				Test->TestTrue(TEXT("Still editing upstairs"), Drag(550, -800, 550, -800) && !FloorAt(550, -800));
				Builder->SelectTool(ERetreatTool::Undo);
				if (bCapture) Game->SetTextLanguageOverride({});
				Press(EKeys::B);
				return Advance();
			}
			if (Step == 3)
			{
				if (Now - Since < 2.5 ||
				    !FPaths::FileExists(Slot->Root / TEXT("TunaSweeperSave_Slot01/WildwoodRetreat.sav")))
					return false;
				if (TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex() > 1)
				{
					Test->TestTrue(TEXT("Separate empty slot"), Game->SetActiveSaveSlotIndex(2));
					Test->TestFalse(TEXT("No leaked landing"), FloorAt(340, -1180));
					Test->TestTrue(TEXT("Other slot remains grass"), Builder->Paths().IsEmpty());
				}
				Test->TestTrue(TEXT("Reload saved second floor"), Game->SetActiveSaveSlotIndex(1));
				Test->TestTrue(TEXT("Restore paths exactly after idle save"),
				               Builder->Paths().OrderIndependentCompareEqual(SavedPaths));
				const auto& Plans = Builder->Buildings();
				if (!Test->TestTrue(TEXT("Stair and six authored upper cells survived"),
				                    Plans.Num() == 1 && Plans[0].Stairs.Num() == 1 && Plans[0].Stairs[0].Id == Id &&
				                        Plans[0].UpperFloors.Num() == 6 && Plans[0].Openings.Num() == 2 &&
				                        FloorAt(340, -1180) && !FloorAt(340, -960)))
					return true;
				Pawn->SetActorLocation(FVector(-85, -1190, 95), false, nullptr, ETeleportType::TeleportPhysics);
				Press(EKeys::B);
				Press(EKeys::V);
				if (!Test->TestTrue(TEXT("Walk the actual saved house in preview"), Builder->IsWalking())) return true;
				return Advance();
			}

			// Drive the actual pawn uphill, across the turning platform and onto the upper
			// deck, then retrace the same route downstairs. No teleport on either flight.
			const FVector Goals[] = {{460, -1190, 42}, {460, -835, 182}, {340, -835, 182}, {340, -1190, 322},
			                         {340, -835, 182}, {460, -835, 182}, {460, -1190, 42}, {100, -1190, 42}};
			const FVector Target = Goals[Step - 4];
			const FVector Position = Pawn->GetActorLocation();
			const FVector Delta = Target - Position;
			const double Feet = Position.Z - Pawn->GetSimpleCollisionHalfHeight();
			if (Now - Since > 8.)
			{
				Test->AddError(
				    FString::Printf(TEXT("Stuck on leg %d at %s, feet %.1f cm"), Step - 3, *Position.ToString(), Feet));
				return true;
			}
			if (Delta.Size2D() > 12.)
			{
				// Keep a slow rendering frame from taking the pawn back and forth across a waypoint.
				const auto* Move = Pawn->GetMovementComponent();
				const double Speed = Move ? Move->GetMaxSpeed() : 0.;
				const double BrakingDistance = FMath::Max(90., Speed * World->GetDeltaSeconds() * 1.5);
				const float Input = FMath::Clamp(float(Delta.Size2D() / BrakingDistance), .06f, .56f);
				Pawn->AddMovementInput(Delta.GetSafeNormal2D(), Input);
				return false;
			}
			if (auto* Move = Pawn->GetMovementComponent()) Move->StopMovementImmediately();
			if (FMath::Abs(Feet - Target.Z) > 6.) return false;
			if (Step == 7)
			{
				Press(EKeys::V);
				Press(EKeys::Six);
				Test->TestTrue(TEXT("Can remove stairs while player is absent"), Drag(460, -1000, 460, -1000));
				Builder->SelectTool(ERetreatTool::Undo);
				Press(EKeys::V);
				Test->TestTrue(TEXT("Safe upstairs position retained"),
				               Builder->IsWalking() && Position.Equals(Pawn->GetActorLocation(), 5.));
			}
			if (Step == 11)
			{
				Press(EKeys::B);
				Test->TestTrue(TEXT("B ends preview in place"), !Builder->IsWalking() && !Builder->IsEditing() &&
				                                                    Position.Equals(Pawn->GetActorLocation(), .1) &&
				                                                    PC->GetViewTarget() == Pawn);
				Pawn->SetActorLocation(FVector(340, -1190, 322 + Pawn->GetSimpleCollisionHalfHeight() + 2.));
				Press(EKeys::B);
				Press(EKeys::Six);
				Test->TestTrue(TEXT("Remove final staircase"), Drag(460, -1000, 460, -1000));
				Press(EKeys::B);
				Test->TestTrue(
				    TEXT("Exit never strands player upstairs"),
				    !Pawn->IsHidden() && !Builder->IsEditing() && Pawn->GetActorLocation().Z < 160 &&
				        !Builder->Buildings()[0].Inside(Builder->Buildings()[0].CellAt(Pawn->GetActorLocation())));
				return true;
			}
			return Advance();
		}

	  private:
		FAutomationTestBase* Test;
		TSharedRef<FIsolatedSlot> Slot;
		FGuid Id;
		TMap<FIntPoint, ERetreatPath> SavedPaths;
		double Started = FPlatformTime::Seconds(), Since = 0;
		int32 Step = 0, Frames = 0;
	};

	// Keep the test directory selected until after PIE has finished its final flush.
	DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FReleaseSlot, TSharedRef<FIsolatedSlot>, Slot);
	bool FReleaseSlot::Update() { return !GEditor->PlayWorld; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatPlayTest, "TunaSweeper.Retreat.Play",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatPlayTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/WildwoodRetreat.umap"), false, true)) return false;
	const auto Slot = MakeShared<RetreatPlayTest::FIsolatedSlot>();
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Slot->Root)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FVisit(this, Slot));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FReleaseSlot(Slot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatConstructionTest, "TunaSweeper.Retreat.Construction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatConstructionTest::RunTest(const FString&)
{
	for (const auto* Path : {TEXT("/Game/UI/Retreat/T_RetreatConstructionTools.T_RetreatConstructionTools"),
	                         TEXT("/Game/UI/Retreat/T_RetreatPathTools.T_RetreatPathTools")})
	{
		const auto* Atlas = LoadObject<UTexture2D>(nullptr, Path);
		if (!TestNotNull(TEXT("Construction thumbnail atlas"), Atlas)) return false;
		TestTrue(TEXT("Square thumbnail cells, UI compression and sRGB"),
			Atlas->GetSizeX() == 2 * Atlas->GetSizeY() && Atlas->LODGroup == TEXTUREGROUP_UI &&
			Atlas->CompressionSettings == TC_EditorIcon && Atlas->SRGB);
	}
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/WildwoodRetreat.umap"), false, true)) return false;
	const auto Slot = MakeShared<RetreatPlayTest::FIsolatedSlot>();
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Slot->Root)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Play.EditorPlaySettings->NewWindowWidth = 1440;
	Play.EditorPlaySettings->NewWindowHeight = 900;
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FConstruction(this, Slot));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FReleaseSlot(Slot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatStairWalkTest, "TunaSweeper.Retreat.StairWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatStairWalkTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/WildwoodRetreat.umap"), false, true)) return false;
	const auto Slot = MakeShared<RetreatPlayTest::FIsolatedSlot>();
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Slot->Root)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Play.EditorPlaySettings->NewWindowWidth = 1440;
	Play.EditorPlaySettings->NewWindowHeight = 900;
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FStairWalk(this, Slot));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FReleaseSlot(Slot));
	return true;
}
#endif
