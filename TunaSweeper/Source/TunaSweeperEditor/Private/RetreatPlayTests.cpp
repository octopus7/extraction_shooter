#if WITH_DEV_AUTOMATION_TESTS
#include "Retreat/RetreatBoundary.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Retreat/RetreatClearable.h"
#include "Retreat/RetreatBuilder.h"
#include "ImageUtils.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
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
				Test->TestTrue(TEXT("Character stays visible and cannot block editing"),
				               !Pawn->IsHidden() && !Pawn->GetActorEnableCollision() && PC->IsMoveInputIgnored());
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
				Builder->SelectTool(ERetreatTool::Porch);
				Floor(100, -1200, IE_Pressed);
				Test->TestTrue(TEXT("Attach porch"), Floor(100, -800, IE_Released));
				Test->TestEqual(TEXT("Nine floor tiles"), Plans[0].Floors.Num(), 9);
				Builder->SelectTool(ERetreatTool::Door);
				Wall(-800, IE_Pressed);
				Test->TestTrue(TEXT("Cut door"), Wall(-800, IE_Released));
				Builder->SelectTool(ERetreatTool::Window);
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
				Builder->SelectTool(ERetreatTool::Door);
				Wall(-1050, IE_Pressed);
				Test->TestFalse(TEXT("Door cannot overwrite window"), Wall(-1050, IE_Released));
				Builder->SelectTool(ERetreatTool::Floor);
				Floor(100, -800, IE_Pressed);
				Test->TestFalse(TEXT("Porch enclosure cannot silently delete door"), Floor(100, -800, IE_Released));
				Test->TestTrue(TEXT("Keep original porch"), !Plans[0].Inside({-1, 2}) && Plans[0].Openings.Num() == 2);
				Builder->SelectTool(ERetreatTool::Finish);
				Wall(-1160, IE_Pressed);
				Test->TestTrue(TEXT("Change one wall finish"), Wall(-1160, IE_Released));
				Builder->SelectTool(ERetreatTool::Erase);
				Wall(-1050, IE_Pressed);
				Test->TestTrue(TEXT("Remove window"), Wall(-1050, IE_Released));
				Test->TestEqual(TEXT("Door retained"), Plans[0].Openings.Num(), 1);
				Test->TestTrue(TEXT("Filled wall blocks"), Solid(-1050, 155));
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestEqual(TEXT("Undo restores window"), Plans[0].Openings.Num(), 2);
				Builder->SelectTool(ERetreatTool::Window);
				const FVector RearEye(1000, -1000, 550);
				const FVector RearRay = FVector(-1, 0, -1).GetSafeNormal();
				Builder->Pointer(RearEye, RearRay, IE_Pressed);
				Test->TestTrue(TEXT("Fit rear window"), Builder->Pointer(RearEye, RearRay, IE_Released));
				const FVector SideEye(400, -1700, 550);
				const FVector SideRay = FVector(0, 1, -1).GetSafeNormal();
				Builder->Pointer(SideEye, SideRay, IE_Pressed);
				Test->TestTrue(TEXT("Fit side window"), Builder->Pointer(SideEye, SideRay, IE_Released));
				BuildingId = Plans[0].Id;
				Builder->SelectTool(ERetreatTool::Door);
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

	// GenerateBoxMesh emits four vertices per face. The stairs and upper floor have only
	// cardinal yaw, so an upward face has an exact rectangular footprint in house space.
	bool CheckStairFinishes(FAutomationTestBase& Test, UWorld* World, APawn* Pawn)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(StairTopCheck), false, Pawn);
		World->LineTraceSingleByChannel(Hit, FVector(550, -960, 331), FVector(550, -960, 307), ECC_Pawn, Query);
		auto* Structure = Hit.GetActor() ? Cast<UProceduralMeshComponent>(Hit.GetActor()->GetRootComponent()) : nullptr;
		if (!Test.TestNotNull(TEXT("Stair structure"), Structure)) return false;
		TArray<FBox> Tops;
		for (const int32 Index : {2, 3})
		{
			const auto* Section = Structure->GetProcMeshSection(Index);
			if (!Test.TestNotNull(TEXT("Stair / upper mesh"), Section)) return false;
			const auto& V = Section->ProcVertexBuffer;
			for (int32 I = 0; I + 3 < V.Num(); I += 4)
			{
				if (V[I].Normal.Z < .9999) continue;
				FBox Face(ForceInit);
				for (int32 J = 0; J < 4; ++J)
					Face += V[I + J].Position;
				for (const FBox& Other : Tops)
				{
					if (FMath::Abs(Other.Min.Z - Face.Min.Z) > .01) continue;
					const FVector Overlap = Face.Max.ComponentMin(Other.Max) - Face.Min.ComponentMax(Other.Min);
					if (Overlap.X > .01 && Overlap.Y > .01)
					{
						Test.AddError(FString::Printf(TEXT("Overlapping stair finishes %s and %s"), *Face.ToString(),
						                              *Other.ToString()));
						return false;
					}
				}
				Tops.Add(Face);
			}
		}
		return Test.TestTrue(TEXT("Both flights have finished treads"), Tops.Num() >= 14);
	}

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
				Builder->SelectTool(ERetreatTool::Porch);
				Test->TestTrue(TEXT("Porch leading to staircase"), Drag(100, -1200, 100, -800));
				auto Cut = [&](double Y)
				{
					const FVector Eye(-200, Y, 550);
					const FVector Ray = FVector(1, 0, -1).GetSafeNormal();
					Builder->Pointer(Eye, Ray, IE_Pressed);
					return Builder->Pointer(Eye, Ray, IE_Released);
				};
				Builder->SelectTool(ERetreatTool::Door);
				Test->TestTrue(TEXT("Door at foot of stairs"), Cut(-1190));
				Builder->SelectTool(ERetreatTool::Window);
				Test->TestTrue(TEXT("Window facing stairwell"), Cut(-900));
				Builder->SelectTool(ERetreatTool::Stairs);
				Test->TestFalse(TEXT("The short axis has no room for the landing"), Drag(400, -1000, 400, -1000));
				Press(EKeys::R);
				if (!Test->TestTrue(TEXT("Start stairs before upper floor"), Drag(400, -1000, 400, -1000))) return true;
				Test->TestTrue(TEXT("Automatic arrival pad"), FloorAt(340, -1180));
				Test->TestFalse(TEXT("No unwanted floor on opposite side"), FloorAt(540, -800));
				Builder->SelectTool(ERetreatTool::Upper);
				Test->TestFalse(TEXT("An overhang is rejected"), Drag(300, -1200, 100, -1200));
				Test->TestTrue(TEXT("Draw over stairs"), Drag(300, -1200, 500, -800));
				Test->TestFalse(TEXT("Opening stays clear"), FloorAt(340, -960));
				Builder->SelectTool(ERetreatTool::Undo);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestFalse(TEXT("Landing removed on undo"), FloorAt(340, -1180));
				if (!Test->TestTrue(TEXT("Build full upper first"), Drag(300, -1200, 500, -800))) return true;
				Test->TestTrue(TEXT("Full floor before stair cut"), FloorAt(340, -960));
				Builder->SelectTool(ERetreatTool::Stairs);
				if (!Test->TestTrue(TEXT("Insert stairs"), Drag(400, -1000, 400, -1000))) return true;
				Builder->SelectTool(ERetreatTool::Door);
				Builder->Pointer(FVector(-200, -1190, 550), FVector(1, 0, -1).GetSafeNormal(), IE_Pressed);
				Test->TestFalse(
				    TEXT("Reject moving the entry into the stairwell"),
				    Builder->Pointer(FVector(1000, -1000, 550), FVector(-1, 0, -1).GetSafeNormal(), IE_Released));
				Builder->SelectTool(ERetreatTool::Stairs);
				const auto& Plan = Builder->Buildings()[0];
				if (!Test->TestEqual(TEXT("Single stair"), Plan.Stairs.Num(), 1)) return true;
				Id = Plan.Stairs[0].Id;
				Test->TestFalse(TEXT("Opening through two rows"), FloorAt(340, -960));
				Test->TestTrue(TEXT("Narrow strip retained"), FloorAt(550, -960));
				if (!CheckStairFinishes(*Test, World, Pawn)) return true;
				Test->TestTrue(TEXT("Move stairs"), Drag(460, -1000, 510, -1000));
				Test->TestTrue(TEXT("Old opening closes"), FloorAt(300, -960));
				Test->TestFalse(TEXT("New opening cut"), FloorAt(550, -960));
				Test->TestTrue(TEXT("Preserve stair identity"), Plan.Stairs.Num() == 1 && Plan.Stairs[0].Id == Id);
				Builder->SelectTool(ERetreatTool::Undo);
				Builder->SelectTool(ERetreatTool::Erase);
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
				Builder->SelectTool(ERetreatTool::DirtPath);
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
				Builder->SelectTool(ERetreatTool::StonePath);
				auto Pave = [&]()
				{
					Builder->Pointer(FVector(-30, -1190, 900), -FVector::UpVector, IE_Pressed);
					Builder->Pointer(FVector(-240, -1190, 900), -FVector::UpVector, IE_Axis);
					Builder->Pointer(FVector(-280, -900, 900), -FVector::UpVector, IE_Axis);
					Builder->Pointer(FVector(-170, -600, 900), -FVector::UpVector, IE_Axis);
					return Builder->Pointer(FVector(75, -310, 900), -FVector::UpVector, IE_Released);
				};
				const FIntPoint Lawn(-6, -19);
				auto* Surface = CastChecked<UProceduralMeshComponent>(Builder->GetRootComponent());
				auto* Soil = Surface->GetProcMeshSection(0);
				if (!Test->TestNotNull(TEXT("Dirt mesh"), Soil)) return true;
				const auto SoilVertices = Soil->ProcVertexBuffer;
				Test->TestTrue(TEXT("Worn shoulders between bare earth and lawn"),
				               SoilVertices.ContainsByPredicate(
				                   [](const auto& V) { return V.UV1.Y == 1. && V.UV1.X > .5 && V.UV1.X < .8; }));
				Test->TestTrue(TEXT("Place individual stones on dirt and grass"),
				               Pave() && Builder->Paths().FindRef(Common) == ERetreatPath::StoneOnDirt &&
				                   Builder->Paths().FindRef(Lawn) == ERetreatPath::Stone);
				Soil = Surface->GetProcMeshSection(0);
				bool bUnchanged = Soil && Soil->ProcVertexBuffer.Num() == SoilVertices.Num();
				for (int32 I = 0; bUnchanged && I < SoilVertices.Num(); ++I)
					bUnchanged = Soil->ProcVertexBuffer[I].Position == SoilVertices[I].Position &&
					             Soil->ProcVertexBuffer[I].UV1 == SoilVertices[I].UV1 &&
					             Soil->ProcVertexBuffer[I].Color == SoilVertices[I].Color;
				Test->TestTrue(TEXT("No extra mortar layer or changes to the original soil"), bUnchanged);
				auto* Stones = Surface->GetProcMeshSection(1);
				Test->TestTrue(TEXT("Stone edges have real relief"),
				               Stones && Stones->ProcVertexBuffer.ContainsByPredicate(
				                             [](const auto& V) { return FMath::Abs(V.Normal.Z) < .3; }));
				if (!Test->TestNotNull(TEXT("Paved trail"), Stones)) return true;
				// Check both substrates in the actual meadow. The skirt stays below the turf
				// and the visible crown should only stand a few centimetres proud.
				for (const auto& Cell : {Common, Lawn})
				{
					FVector Point((Cell.X + .5) * RetreatLayout::PathSize, (Cell.Y + .5) * RetreatLayout::PathSize, 0);
					FHitResult Hit;
					FCollisionQueryParams Query(SCENE_QUERY_STAT(StoneBed), false, Pawn);
					if (!Test->TestTrue(TEXT("Ground under stones"),
					                    World->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 70),
					                                                    Point - FVector(0, 0, 70), ECC_Visibility,
					                                                    Query)))
						return true;
					double Bottom = 100., Highest = -100.;
					for (const auto& V : Stones->ProcVertexBuffer)
					{
						if (FVector::DistSquared2D(V.Position, Point) > 45. * 45.) continue;
						const double Height = (V.Position - Hit.ImpactPoint) | Hit.ImpactNormal;
						Bottom = FMath::Min(Bottom, Height);
						Highest = FMath::Max(Highest, Height);
					}
					Test->TestTrue(TEXT("Stone bedding below ground, shallow crown above"),
					               Bottom < -2. && Highest > 1. && Highest < 9.);
				}
				Test->TestFalse(TEXT("Paving twice on soil is a no-op"), Pave());
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestTrue(TEXT("Single undo restores dirt and grass"),
				               Builder->Paths().OrderIndependentCompareEqual(Dirt));
				Test->TestTrue(TEXT("Repeat stroke"), Pave());
				SavedPaths = Builder->Paths();
				Builder->SelectTool(ERetreatTool::Erase);
				Test->TestTrue(TEXT("One stroke lifts stones and leaves both original surfaces"),
				               Drag(-240, -1190, -280, -900) &&
				                   Builder->Paths().FindRef(Common) == ERetreatPath::Dirt &&
				                   !Builder->Paths().Contains(Lawn));
				Test->TestTrue(TEXT("Second stroke removes dirt"),
				               Drag(-240, -1190, -240, -1190) && !Builder->Paths().Contains(Common));
				Builder->SelectTool(ERetreatTool::Undo);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestTrue(TEXT("Undo restores paving"), Builder->Paths().OrderIndependentCompareEqual(SavedPaths));
				Builder->SelectTool(ERetreatTool::Floor);
				Test->TestFalse(TEXT("Cannot cover paving with a building"), Drag(-250, -1050, -250, -1050));
				Press(EKeys::MouseScrollDown);
				Press(EKeys::MouseScrollDown);
				Builder->SelectTool(ERetreatTool::Stairs);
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
					Builder->SelectTool(ERetreatTool::Upper);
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
				Builder->SelectTool(ERetreatTool::Erase);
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
				Builder->SelectTool(ERetreatTool::Erase);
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
				Builder->SelectTool(ERetreatTool::Erase);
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

	class FPreview : public IAutomationLatentCommand
	{
	  public:
		FPreview(FAutomationTestBase* InTest, TSharedRef<FIsolatedSlot> InSlot) : Test(InTest), Slot(InSlot)
		{
		}
		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now - Started > 160.)
			{
				Test->AddError(FString::Printf(TEXT("Preview timeout at step %d"), Step));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? World->GetFirstPlayerController() : nullptr;
			auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
			if (!PC || !Game || !PC->GetPawn() || World->GetTimeSeconds() < 1.) return false;
			TActorIterator<ARetreatBuilder> It(World);
			if (!Test->TestTrue(TEXT("Preview builder"), bool(It))) return true;
			auto* Builder = *It;
			UProceduralMeshComponent* Preview = nullptr;
			TInlineComponentArray<UProceduralMeshComponent*> Components(Builder);
			for (auto* C : Components)
				if (C != Builder->GetRootComponent()) Preview = C;
			if (!Test->TestNotNull(TEXT("Preview component"), Preview)) return true;
			auto Press = [PC](FKey Key)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f, 1));
			};
			const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture"));
			if (Step > 0 && ++Frames < (bCapture ? (Step == 1 ? 42 : 16) : 2)) return false;
			Frames = 0;
			const auto Capture = [&](const TCHAR* Name, bool bExpectBlue = true)
			{
				if (!bCapture) return;
				const auto View = GEngine->GetGameViewportWidget();
				TArray<FColor> Pixels;
				FIntVector Size = FIntVector::ZeroValue;
				if (!Test->TestTrue(TEXT("Capture game viewport"),
				                    View.IsValid() &&
				                        FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)))
					return;
				// A populated component may still render nothing. Exclude both HUD and blue character.
				if (bExpectBlue)
				{
					FVector2D Avatar;
					const bool bOnScreen = PC->ProjectWorldLocationToScreen(PC->GetPawn()->GetActorLocation(), Avatar);
					int32 Blue = 0;
					for (int32 Y = Size.Y / 9; Y < Size.Y * 8 / 9; Y += 2)
						for (int32 X = Size.X / 5; X < Size.X * 4 / 5; X += 2)
						{
							if (bOnScreen && FMath::Abs(X - Avatar.X) < 35 && FMath::Abs(Y - Avatar.Y) < 55) continue;
							const FColor& Pixel = Pixels[Y * Size.X + X];
							if (Pixel.B >= 115 && Pixel.B > Pixel.G + 20 && Pixel.B > Pixel.R + 50) ++Blue;
						}
					Test->TestTrue(FString::Printf(TEXT("%s renders blue geometry in the world"), Name), Blue > 50);
				}
				TArray64<uint8> Png;
				FImageUtils::PNGCompressImageArray(Size.X, Size.Y,
				                                   TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
				const FString Output =
				    FPaths::ProjectSavedDir() / TEXT("WildwoodRetreat") / (FString(Name) + TEXT(".png"));
				Test->TestTrue(TEXT("Write preview"), FFileHelper::SaveArrayToFile(Png, *Output));
			};
			const auto Point = [&](double X, double Y, EInputEvent Event)
			{ return Builder->Pointer({X, Y, 1200}, -FVector::UpVector, Event); };
			const auto Drag = [&](double X, double Y, double U, double V)
			{
				Point(X, Y, IE_Pressed);
				return Point(U, V, IE_Released);
			};
			const auto Visible = [&]()
			{
				auto* Part = Preview->GetProcMeshSection(0);
				if (!Part || Part->ProcVertexBuffer.IsEmpty()) Part = Preview->GetProcMeshSection(1);
				return Preview->IsVisible() && Preview->GetMaterial(0) && Part && !Part->ProcVertexBuffer.IsEmpty() &&
				       Preview->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
			};
			switch (Step)
			{
			case -1:
				if (bCapture) Game->SetTextLanguageOverride(ETunaSweeperItemTextLanguage::Korean);
				Press(EKeys::B);
				if (!Test->TestTrue(TEXT("Enter preview test"), Builder->IsEditing())) return true;
				Since = World->GetTimeSeconds();
				break;
			case 0:
				// Let the real outfit turn blue before freezing simulated input for the captures.
				if (World->GetTimeSeconds() - Since < .6) return false;
				// Retain the simulated rays independently of the desktop cursor between renders.
				Builder->SetActorTickEnabled(false);
				// The old part shortcuts must not change what a click will build.
				Press(EKeys::Six);
				Press(EKeys::F2);
				Point(300, -1200, IE_Pressed);
				Point(500, -800, IE_Axis);
				Test->TestTrue(TEXT("Room preview without placement"), Visible() && Builder->Buildings().IsEmpty());
				break;
			case 1:
				Capture(TEXT("GhostRoom"));
				Test->TestTrue(TEXT("Place proposed room"), Point(500, -800, IE_Released) && !Preview->IsVisible());
				if (!Test->TestTrue(TEXT("Number and function keys leave floor selected"),
				                    Builder->Buildings().Num() == 1 && Builder->Buildings()[0].Floors.Num() == 6))
					return true;
				Builder->SelectTool(ERetreatTool::Porch);
				Point(100, -1200, IE_Axis);
				Test->TestTrue(TEXT("Porch includes only one panel and its supports"),
				               Visible() && Preview->GetProcMeshSection(0)->ProcVertexBuffer.Num() == 5 * 24);
				break;
			case 2:
				Capture(TEXT("GhostPorch"));
				Press(EKeys::RightMouseButton);
				Test->TestFalse(TEXT("Cancel removes projection"), Preview->IsVisible());
				Builder->SelectTool(ERetreatTool::Door);
				Test->TestTrue(TEXT("Door ghost"),
				               Builder->Pointer({-200, -1190, 550}, FVector(1, 0, -1).GetSafeNormal(), IE_Axis) &&
				                   Visible());
				break;
			case 3:
				Capture(TEXT("GhostDoor"));
				for (const auto Part : {ERetreatTool::Window, ERetreatTool::Finish})
				{
					Builder->SelectTool(Part);
					Builder->Pointer({-200, -900, 550}, FVector(1, 0, -1).GetSafeNormal(), IE_Axis);
					Test->TestTrue(TEXT("Window or wall preview"), Visible());
				}
				Builder->SelectTool(ERetreatTool::Stairs);
				Test->TestFalse(TEXT("Short side rejected"), Point(400, -1000, IE_Axis));
				Test->TestTrue(TEXT("Rejected placement still has geometry"), Visible());
				break;
			case 4:
				Capture(TEXT("GhostInvalid"), false);
				Press(EKeys::R);
				Test->TestTrue(TEXT("Rotated staircase preview"), Point(400, -1000, IE_Axis) && Visible());
				break;
			case 5:
				Capture(TEXT("GhostSteps"));
				Test->TestTrue(TEXT("Place stair"), Drag(400, -1000, 400, -1000));
				Builder->SelectTool(ERetreatTool::Upper);
				Builder->Tick(0);
				Point(300, -1200, IE_Pressed);
				Point(500, -800, IE_Axis);
				Test->TestTrue(TEXT("Second floor ghost"), Visible());
				break;
			case 6:
				Capture(TEXT("GhostUpper"));
				Press(EKeys::RightMouseButton);
				Builder->SelectTool(ERetreatTool::Undo);
				Builder->SelectTool(ERetreatTool::Undo);
				if (!Test->TestTrue(TEXT("Empty garden site"), Builder->Buildings().IsEmpty())) return true;
				Builder->SelectTool(ERetreatTool::Fence);
				Builder->Tick(.5f);
				Point(690, -1440, IE_Pressed);
				Test->TestTrue(TEXT("Fence drag preview"),
				               Point(690, -570, IE_Axis) && Visible() && Builder->Garden().IsEmpty());
				break;
			case 7:
				Capture(TEXT("FencePreview"));
				Test->TestTrue(TEXT("Fence drag"), Point(690, -570, IE_Released));
				Test->TestTrue(TEXT("Corner joins fence"), Drag(680, -580, 260, -570));
				Test->TestEqual(TEXT("Two fence spans"), Builder->Garden().Num(), 2);
				Builder->SelectTool(ERetreatTool::Bed);
				Test->TestTrue(TEXT("First bed"), Drag(430, -1210, 430, -1210));
				Test->TestTrue(TEXT("Adjacent bed"), Drag(430, -1090, 430, -1090));
				Test->TestFalse(TEXT("Double bed rejected"), Drag(430, -1090, 430, -1090));
				Builder->SelectTool(ERetreatTool::Bush);
				Test->TestTrue(TEXT("Shrub preview"), Point(480, -760, IE_Axis) && Visible());
				break;
			case 8:
				Capture(TEXT("BushPreview"));
				Test->TestTrue(TEXT("Shrub"), Drag(480, -760, 480, -760));
				Builder->SelectTool(ERetreatTool::Flowers);
				Test->TestTrue(TEXT("Flowers preview"), Point(270, -860, IE_Axis) && Visible());
				break;
			case 9:
				Capture(TEXT("FlowersPreview"));
				Test->TestTrue(TEXT("Flower patch"), Drag(270, -860, 270, -860));
				Builder->SelectTool(ERetreatTool::Bed);
				Builder->Tick(.5f);
				Press(EKeys::R);
				Point(80, -1150, IE_Axis);
				Test->TestTrue(TEXT("Garden rotation preview"), Visible());
				break;
			case 10:
				Capture(TEXT("GardenPreview"));
				Builder->SelectTool(ERetreatTool::Erase);
				Test->TestTrue(TEXT("Erase preview"), Point(430, -1210, IE_Axis) && Visible());
				break;
			case 11:
				Capture(TEXT("BedErase"), false);
				Test->TestTrue(TEXT("Lift one bed"), Drag(430, -1210, 430, -1210) && Builder->Garden().Num() == 5);
				Builder->SelectTool(ERetreatTool::Undo);
				Test->TestEqual(TEXT("Undo restores garden"), Builder->Garden().Num(), 6);
				Builder->SelectTool(ERetreatTool::Floor);
				Test->TestFalse(TEXT("No flooring through bed"), Drag(430, -1210, 430, -1210));
				Builder->SelectTool(ERetreatTool::DirtPath);
				Test->TestFalse(TEXT("No path through bed"), Drag(430, -1210, 430, -1210));
				// Bring both the garden and the path into the same build view.
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::S, IE_Pressed, 1.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::A, IE_Pressed, 1.f, 1));
				Builder->Tick(.13f);
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::A, IE_Released, 0.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::S, IE_Released, 0.f, 1));
				Point(-330, -1740, IE_Pressed);
				Point(-240, -1050, IE_Axis);
				Test->TestTrue(TEXT("Dirt preview"), Visible());
				Test->TestTrue(TEXT("Dirt approach"), Point(-240, -1050, IE_Released));
				Builder->SelectTool(ERetreatTool::StonePath);
				Point(-240, -1300, IE_Pressed);
				Point(-240, -680, IE_Axis);
				Test->TestTrue(TEXT("Stone preview"), Visible());
				break;
			case 12:
				Capture(TEXT("StonePreview"));
				Test->TestTrue(TEXT("Stone approach"), Point(-240, -680, IE_Released));
				break;
			case 13:
				Capture(TEXT("GardenComplete"), false);
				Press(EKeys::V);
				PC->GetPawn()->SetActorLocation({-390, -1080, 90}, false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("No ghost while walking"), Builder->IsWalking() && !Preview->IsVisible());
				break;
			case 14:
				Capture(TEXT("GardenWalk"), false);
				PC->GetPawn()->SetActorLocation({105, -1030, 90}, false, nullptr, ETeleportType::TeleportPhysics);
				break;
			case 15:
				Capture(TEXT("GardenYard"), false);
				Press(EKeys::B);
				if (bCapture) Game->SetTextLanguageOverride({});
				Since = Now;
				break;
			default:
				if (Now - Since < 2.6) return false;
				if (TunaSweeperBuildFlavor::GetMaximumSaveSlotIndex() > 1)
				{
					Test->TestTrue(TEXT("No garden in other slot"),
					               Game->SetActiveSaveSlotIndex(2) && Builder->Garden().IsEmpty());
				}
				Test->TestTrue(TEXT("Garden reload"), Game->SetActiveSaveSlotIndex(1) && Builder->Garden().Num() == 6);
				return true;
			}
			++Step;
			return false;
		}

	  private:
		FAutomationTestBase* Test;
		TSharedRef<FIsolatedSlot> Slot;
		int32 Step = -1, Frames = 0;
		double Started = FPlatformTime::Seconds(), Since = 0;
	};

	class FWanderCheck : public IAutomationLatentCommand
	{
	  public:
		explicit FWanderCheck(FAutomationTestBase* InTest) : Test(InTest)
		{
		}
		bool Update() override
		{
			if (FPlatformTime::Seconds() - Started > 90.)
			{
				Test->AddError(TEXT("Retreat walk timed out"));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? World->GetFirstPlayerController() : nullptr;
			auto* Pawn = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			if (!Pawn || World->GetTimeSeconds() < 1.) return false;
			TActorIterator<ARetreatBuilder> It(World);
			if (!Test->TestTrue(TEXT("Build session exists"), bool(It))) return true;
			auto* Builder = *It;
			auto* Body = Pawn->GetMesh();
			auto Press = [PC](FKey Key)
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f, 1));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f, 1));
			};
			const double Now = World->GetTimeSeconds();
			const auto Capture = [&](const TCHAR* Name)
			{
				if (!FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture"))) return;
				const auto View = GEngine->GetGameViewportWidget();
				TArray<FColor> Pixels;
				FIntVector Size = FIntVector::ZeroValue;
				if (!Test->TestTrue(TEXT("Capture roaming player"),
				                    View.IsValid() &&
				                        FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)))
					return;
				FVector2D Pixel;
				if (!Test->TestTrue(TEXT("Player projects into build viewport"),
				                    PC->ProjectWorldLocationToScreen(Pawn->GetActorLocation(), Pixel)))
					return;
				// The green lawn shows through more strongly while yielding to the pointer.
				int32 Blue = 0;
				for (int32 Y = FMath::Max(0, int32(Pixel.Y) - 27); Y < FMath::Min(Size.Y, int32(Pixel.Y) + 27); ++Y)
					for (int32 X = FMath::Max(0, int32(Pixel.X) - 18); X < FMath::Min(Size.X, int32(Pixel.X) + 18); ++X)
					{
						const FColor Color = Pixels[Y * Size.X + X];
						if (Color.B > 110 && Color.B > Color.G + 5 && Color.B > Color.R + 55) ++Blue;
					}
				Test->TestTrue(FString::Printf(TEXT("%s has a blue player silhouette (%d pixels)"), Name, Blue),
				               Blue > 28);
				TArray64<uint8> Png;
				FImageUtils::PNGCompressImageArray(Size.X, Size.Y,
				                                   TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
				FFileHelper::SaveArrayToFile(
				    Png, *(FPaths::ProjectSavedDir() / TEXT("WildwoodRetreat") / (FString(Name) + TEXT(".png"))));
			};
			switch (Step)
			{
			case -2:
				if (auto* Game = World->GetGameInstance<UTunaSweeperGameInstance>())
					Game->SetTextLanguageOverride(ETunaSweeperItemTextLanguage::Korean);
				Press(EKeys::B);
				Since = Now;
				break;
			case -1:
				if (Now - Since < .65) return false;
				Test->TestTrue(TEXT("Entering from the bridge brings the character into the work area"),
				               FVector::Dist2D(Pawn->GetActorLocation(), FVector(300, -1000, 0)) < 1050.);
				Capture(TEXT("WanderEntry"));
				Press(EKeys::B);
				break;
			case 0:
				Pawn->SetActorLocationAndRotation(FVector(160, -970, Pawn->GetSimpleCollisionHalfHeight() + 2.2),
				                                  FRotator::ZeroRotator, false, nullptr,
				                                  ETeleportType::TeleportPhysics);
				Origin = Pawn->GetActorLocation();
				Original = Body->GetMaterial(0);
				Overlay = Body->GetOverlayMaterial();
				bShadow = Body->CastShadow;
				Press(EKeys::B);
				if (!Test->TestTrue(TEXT("Visible while shifting into focus"),
				                    Builder->IsEditing() && !Pawn->IsHidden() && Body->IsVisible() &&
				                        Body->GetOverlayMaterial() != Overlay.Get()))
					return true;
				Since = Now;
				break;
			case 1:
				if (Now - Since < .42) return false;
				Test->TestTrue(TEXT("Blue body without collision or shadow"),
				               !Pawn->GetActorEnableCollision() && !Body->CastShadow && Body->IsVisible() &&
				                   Body->GetMaterial(0) && Body->GetMaterial(0) != Original.Get());
				Capture(TEXT("WanderBlue"));
				Builder->Pointer(Origin + FVector(-18, 0, 900), -FVector::UpVector, IE_Axis);
				break;
			case 2:
				if (Now - Since < .78) return false;
				Test->TestTrue(TEXT("Hover interrupts the first pause"),
				               Pawn->GetRetreatWalkGait().Get(0.f) > .05f ||
				                   FVector::Dist2D(Pawn->GetActorLocation(), Origin) > 5.);
				Capture(TEXT("WanderDodge"));
				break;
			case 3:
				if (Now - Since < 1.85) return false;
				Departure = Pawn->GetActorLocation();
				Test->TestTrue(TEXT("Moves clear of the pointer without a click"),
				               FVector::Dist2D(Departure, Origin) > 95. && Builder->Buildings().IsEmpty() &&
				                   !Builder->IsOperating());
				Capture(TEXT("WanderAway"));
				Press(EKeys::V);
				Test->TestTrue(TEXT("Take control of the same player at the new spot"),
				               Builder->IsWalking() && PC->GetPawn() == Pawn && Pawn->GetActorEnableCollision() &&
				                   FVector::Dist2D(Departure, Pawn->GetActorLocation()) < 3.);
				Test->TestTrue(TEXT("Body shading restored"),
				               Body->GetMaterial(0) == Original.Get() && Body->GetOverlayMaterial() == Overlay.Get() &&
				                   Body->CastShadow == bShadow && !Pawn->GetRetreatWalkGait().IsSet());
				Press(EKeys::V);
				Since = Now;
				break;
			case 4:
				if (Now - Since < 2.45) return false;
				Test->TestTrue(TEXT("Autonomous stroll after re-entering"),
				               Builder->IsEditing() && FVector::Dist2D(Pawn->GetActorLocation(), Departure) > 65.);
				Capture(TEXT("WanderIdle"));
				Press(EKeys::B);
				if (auto* Game = World->GetGameInstance<UTunaSweeperGameInstance>()) Game->SetTextLanguageOverride({});
				Test->TestTrue(TEXT("Focus exit restores original material after repeated transition"),
				               !Builder->IsEditing() && !Pawn->GetRetreatWalkGait().IsSet() &&
				                   Body->GetMaterial(0) == Original.Get() &&
				                   Body->GetOverlayMaterial() == Overlay.Get() && !PC->IsMoveInputIgnored());
				return true;
			}
			++Step;
			return false;
		}

	  private:
		FAutomationTestBase* Test;
		int32 Step = -2;
		double Started = FPlatformTime::Seconds(), Since = 0;
		TWeakObjectPtr<UMaterialInterface> Original, Overlay;
		bool bShadow = false;
		FVector Origin, Departure;
	};

	// Keep the test directory selected until after PIE has finished its final flush.
	DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FReleaseSlot, TSharedRef<FIsolatedSlot>, Slot);
	bool FReleaseSlot::Update()
	{
		return !GEditor->PlayWorld;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatWanderTest, "TunaSweeper.Retreat.Wander",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatWanderTest::RunTest(const FString&)
{
	auto* Blue = LoadObject<UMaterialInterface>(
	    nullptr, TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatFocus.M_RetreatFocus"));
	if (!TestNotNull(TEXT("Character projection material"), Blue)) return false;
	if (FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture"))) Blue->EnsureIsComplete();
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/WildwoodRetreat.umap"), false, true))
		return false;
	const auto Slot = MakeShared<RetreatPlayTest::FIsolatedSlot>();
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Slot->Root)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Play.EditorPlaySettings->NewWindowWidth = 1280;
	Play.EditorPlaySettings->NewWindowHeight = 720;
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FWanderCheck(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FReleaseSlot(Slot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatPreviewTest, "TunaSweeper.Retreat.Preview",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatPreviewTest::RunTest(const FString&)
{
	const auto* Atlas =
	    LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Retreat/T_RetreatGardenTools.T_RetreatGardenTools"));
	if (!TestNotNull(TEXT("Garden tools atlas"), Atlas)) return false;
	auto* Ghost = LoadObject<UMaterialInterface>(
	    nullptr, TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatPlacement.M_RetreatPlacement"));
	if (!TestNotNull(TEXT("Projector material"), Ghost)) return false;
	auto* Flagstone = LoadObject<UMaterialInterface>(nullptr,
	    TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatFlagstone.M_RetreatFlagstone"));
	if (!TestNotNull(TEXT("Flagstone material"), Flagstone)) return false;
	auto* Trail = LoadObject<UMaterialInterface>(
	    nullptr, TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatDirtTrail.M_RetreatDirtTrail"));
	if (!TestNotNull(TEXT("Dirt trail material"), Trail)) return false;
	if (FParse::Param(FCommandLine::Get(), TEXT("RetreatCapture")))
	{
		Ghost->EnsureIsComplete();
		Flagstone->EnsureIsComplete();
		Trail->EnsureIsComplete();
	}
	TestTrue(TEXT("Square garden atlas with UI compression"),
	         Atlas->GetSizeX() == Atlas->GetSizeY() && Atlas->LODGroup == TEXTUREGROUP_UI &&
	             Atlas->CompressionSettings == TC_EditorIcon && Atlas->SRGB);
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/WildwoodRetreat.umap"), false, true))
		return false;
	const auto Slot = MakeShared<RetreatPlayTest::FIsolatedSlot>();
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Slot->Root)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Play.EditorPlaySettings->NewWindowWidth = 1280;
	Play.EditorPlaySettings->NewWindowHeight = 720;
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FPreview(this, Slot));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(RetreatPlayTest::FReleaseSlot(Slot));
	return true;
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
