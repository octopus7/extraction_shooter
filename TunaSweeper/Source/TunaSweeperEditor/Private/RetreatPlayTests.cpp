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
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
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
				Press(EKeys::B);
				if (!Test->TestTrue(TEXT("B enters build mode"), Builder->IsEditing())) return true;
				Floor(-500, 2300, IE_Pressed);
				Test->TestFalse(TEXT("Bridge outside edit zone"), Floor(-500, 2300, IE_Released));
				Floor(300, -1200, IE_Pressed);
				Press(EKeys::RightMouseButton);
				Test->TestTrue(TEXT("Cancel leaves no plan"), Plans.IsEmpty());
				Floor(300, -1200, IE_Pressed);
				if (!Test->TestTrue(TEXT("Draw 6x4 room"), Floor(500, -800, IE_Released)) || Plans.Num() != 1)
					return true;
				Test->TestEqual(TEXT("Six floor tiles"), Plans[0].Floors.Num(), 6);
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
#endif
