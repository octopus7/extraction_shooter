#if WITH_DEV_AUTOMATION_TESTS
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatClearable.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Pawn.h"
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
#endif
