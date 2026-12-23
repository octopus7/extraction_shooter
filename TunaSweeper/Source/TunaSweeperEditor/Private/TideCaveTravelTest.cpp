#if WITH_DEV_AUTOMATION_TESTS
#include "BossTest/BossBounty.h"
#include "BossTest/TentacleArena.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Components/SphereComponent.h"
#include "Editor.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Interaction/CaveEntrance.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Raid/TunaSweeperSupplyDropActor.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Subsystem/TunaSweeperInteractionSubsystem.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/Astra/CaveEntranceWarningGPT62Astra.h"
#include "UI/TunaSweeperRaidExperienceWidget.h"
#include "Widgets/SViewport.h"

namespace TideCaveTest
{
    struct FSaveScope
    {
        FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense/TideCave") / FGuid::NewGuid().ToString();
        ~FSaveScope()
        {
            TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory({});
            IFileManager::Get().DeleteDirectory(*Directory, false, true);
        }
    };

    class FVisit : public IAutomationLatentCommand
    {
    public:
        FVisit(FAutomationTestBase* InTest, bool bInExtract) : Test(InTest), bExtract(bInExtract) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now - Since > 70.)
            {
                Test->AddError(FString::Printf(TEXT("Tide cave stalled on step %d"), Step));
                return true;
            }
            UWorld* World = GEditor->PlayWorld;
            auto* PC = World ? World->GetFirstPlayerController() : nullptr;
            auto* Player = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
            auto* Game = World ? World->GetGameInstance<UTunaSweeperGameInstance>() : nullptr;
            if (!Player || !Game || World->GetTimeSeconds() < 1.1f || Now < ResumeAt) return false;
            auto* Use = World->GetSubsystem<UTunaSweeperInteractionSubsystem>();
            auto* Arena = World->GetAuthGameMode<ATideCaveGameMode>();
            const auto Advance = [&](double Delay)
            {
                Test->AddInfo(FString::Printf(TEXT("Tide cave step %d in %s at %s"), Step, *World->GetMapName(),
                    *Player->GetActorLocation().ToCompactString()));
                ++Step;
                Since = FPlatformTime::Seconds();
                ResumeAt = Since + Delay;
                return false;
            };
            auto Move = [Player](FVector Target)
            {
                Player->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
            };
            auto CheckGear = [&]()
            {
                Test->TestFalse(TEXT("Regular raid inventory is active"), Game->IsCombatTestSession());
                TArray<FGuid> Actual;
                for (const auto& Slot : Game->GetEquipmentSlots()) Actual.Add(Slot.ItemUid);
                Test->TestTrue(TEXT("Equipped instances stay in the same slots"), Actual == Gear);
                Test->TestEqual(TEXT("Reserve stays in backpack"), Game->CountInventoryItemById(2002), Reserve);
            };
            if (Step >= 4 && Step <= 13 && !Arena) return false;
            switch (Step)
            {
            case 0:
            {
                TActorIterator<ATideCaveEntrance> Cave(World);
                if (!Test->TestTrue(TEXT("Prairie entrance exists"), bool(Cave))) return true;
                Game->SetTextLanguageOverride(ETunaSweeperItemTextLanguage::Korean);
                if (!Game->IsEquipmentWeaponSlotOccupied(1)) Game->AddItemToPreferredAvailableSlot(1002);
                for (const auto& Slot : Game->GetEquipmentSlots()) Gear.Add(Slot.ItemUid);
                Test->TestTrue(TEXT("Player brings equipment"), Gear.ContainsByPredicate([](FGuid Id) { return Id.IsValid(); }));
                Test->TestTrue(TEXT("Add reserve ammunition"), Game->AddItemToFirstAvailableInventorySlot(2002, 7));
                Reserve = Game->CountInventoryItemById(2002);
                Initial = Game->CountInventoryItemById(Figurine);
                auto State = Player->GetVitalsComponent()->GetVitalsState();
                State.Health = State.MaxHealth * .67f;
                Player->GetVitalsComponent()->SetVitalsState(State);
                Entrance = Cave->GetActorLocation();
                Move(Entrance - Cave->GetActorForwardVector()*126. + FVector(0,0,105));
                return Advance(2.4);
            }
            case 1:
                Capture(TEXT("Approach"));
                if (!Test->TestTrue(TEXT("Inspect the cave"), Use->TryInteract(Player))) return true;
                return Advance(.45);
            case 2:
            {
                auto* Prompt = Dialog(World);
                if (!Test->TestNotNull(TEXT("Confirmation UI"), Prompt)) return true;
                Capture(TEXT("Warning"));
                Prompt->Cancel();
                Test->TestFalse(TEXT("Cancel restores control"), PC->IsMoveInputIgnored() || PC->IsLookInputIgnored());
                if (!Test->TestTrue(TEXT("Inspect again"), Use->TryInteract(Player))) return true;
                return Advance(.35);
            }
            case 3:
                if (auto* Prompt = Dialog(World))
                    Prompt->ProcessEvent(Prompt->FindFunctionChecked(TEXT("Confirm")), nullptr);
                else { Test->AddError(TEXT("Missing second dialog")); return true; }
                return Advance(1.6);
            case 4:
                CheckGear();
                Test->TestTrue(TEXT("No free healing"), Player->GetVitalsComponent()->GetVitalsState().Health <
                    Player->GetVitalsComponent()->GetVitalsState().MaxHealth * .8f);
                if (!Test->TestTrue(TEXT("The boss and its coffer exist"), IsValid(Arena->Boss) && IsValid(Arena->Bounty))) return true;
                Test->TestFalse(TEXT("No pre-fight reward"), Arena->Bounty->ClaimFigurine(Player));
                Test->TestFalse(TEXT("No pre-fight extraction"), bool(TActorIterator<ATunaSweeperExtractionPointActor>(World)));
                Capture(TEXT("Ladder"));
                Move({-1030,0,104});
                return Advance(.5);
            case 5:
                if (!Arena->Boss->IsRoaring()) return false;
                return Advance(.38);
            case 6:
                Capture(TEXT("Boss"));
                return Advance(.05);
            case 7:
            {
                auto* Boss = Arena->Boss.Get();
                if (Boss->IsRoaring()) return false;
                auto* Shell = FindObject<USphereComponent>(Boss, TEXT("ShellHit"));
                if (!Test->TestNotNull(TEXT("Vulnerable boss shell"), Shell)) return true;
                FHitResult Hit(Boss, Shell, Shell->GetComponentLocation(), -FVector::ForwardVector);
                const FPointDamageEvent Shot(2000.f, Hit, FVector::ForwardVector, nullptr);
                Boss->TakeDamage(Shot.Damage, Shot, PC, Player);
                if (!Test->TestTrue(TEXT("Final hit defeats the boss"), Boss->IsDefeated())) return true;
                VictoryTime = World->GetTimeSeconds();
                return Advance(1.);
            }
            case 8:
                if (!bSawFall && World->GetTimeSeconds()-VictoryTime >= 2.19f)
                {
                    Capture(TEXT("Collapse"));
                    bSawFall = true;
                }
                if (!Arena->Bounty->IsReady()) return false;
                if (World->GetTimeSeconds()-VictoryTime < 4.6f) return false;
                for (TActorIterator<ATunaSweeperExtractionPointActor> It(World); It; ++It)
                {
                    Test->TestFalse(TEXT("Single opening"), Point.IsValid());
                    Point = *It;
                }
                if (!Test->TestTrue(TEXT("Opened northern route"), Point.IsValid())) return true;
                Test->TestTrue(TEXT("Exit sits at twelve o'clock outside looting range"),
                    Point->GetActorLocation().X > 700. && FMath::Abs(Point->GetActorLocation().Y) < 75. &&
                    FVector::Dist2D(Point->GetActorLocation(), Arena->Bounty->LandingPoint()) > Point->GetExtractionRadius()+205.);
                Capture(TEXT("Victory"));
                Test->TestFalse(TEXT("No claim across room"), Arena->Bounty->ClaimFigurine(Player));
                Move(Arena->Bounty->LandingPoint() + FVector(-145, 0, 102));
                return Advance(1.4);
            case 9:
            {
                Capture(TEXT("Treasure"));
                Test->TestFalse(TEXT("No parachutes underground"), bool(TActorIterator<ATunaSweeperSupplyDropActor>(World)));
                const int32 Empty = Game->GetInventorySlots().Num();
                for (int32 I=0; I<Empty && Game->AddItemToFirstAvailableInventorySlot(1002); ++I) ++Fillers;
                Test->TestFalse(TEXT("Full inventory declines reward"), Use->TryInteract(Player));
                Test->TestTrue(TEXT("Full bag leaves chest intact"), Arena->Bounty->IsReady() && Fillers > 0);
                Test->TestEqual(TEXT("Full inventory gets no item"), Game->CountInventoryItemById(Figurine), Initial);
                Game->ConsumeInventoryItemById(1002, Fillers);
                return Advance(3.8);
            }
            case 10:
                Test->TestTrue(TEXT("Claim through normal interaction"), Use->TryInteract(Player));
                Test->TestFalse(TEXT("Repeated input is harmless"), Use->TryInteract(Player));
                Test->TestEqual(TEXT("One bonus"), Game->CountInventoryItemById(Figurine), Initial + 1);
                return Advance(.55);
            case 11:
                Capture(TEXT("Bonus"));
                return Advance(.8);
            case 12:
            {
                Capture(TEXT("Reward"));
                Test->TestTrue(TEXT("Chest opened"), Arena->Bounty->IsOpen());
                Test->TestEqual(TEXT("Looting does not trigger extraction"), Point->GetCurrentHoldSeconds(), 0.f);
                if (bExtract)
                {
                    Move(Point->GetActorLocation()+FVector(-274,0,93));
                    Step = 16;
                    return Advance(1.35);
                }
                TActorIterator<ATideCaveLadder> Exit(World);
                if (!Test->TestTrue(TEXT("Exit exists"), bool(Exit))) return true;
                Move(Exit->GetActorLocation() + FVector(-70,115,100));
                return Advance(1.4);
            }
            case 13:
                Capture(TEXT("Exit"));
                if (!Test->TestTrue(TEXT("Use the ladder"), Use->TryInteract(Player))) return true;
                return Advance(1.7);
            case 14:
                if (Arena || !World->GetMapName().EndsWith(TEXT("RaidVillage_Prairie"))) return false;
                CheckGear();
                Test->TestEqual(TEXT("Figurine returns to the village"), Game->CountInventoryItemById(Figurine), Initial + 1);
                Test->TestTrue(TEXT("Returned to shore"), FVector::Dist(Player->GetActorLocation(), Entrance) < 345.);
                return Advance(1.2);
            case 15:
                Capture(TEXT("Return"));
                CastChecked<ATunaSweeperPlayerController>(PC)->ToggleInventoryOnlyPanel();
                return Advance(.7);
            case 16:
                Test->TestTrue(TEXT("Backpack accessible"), CastChecked<ATunaSweeperPlayerController>(PC)->IsInventoryUiOpen());
                Capture(TEXT("Inventory"));
                Game->SetTextLanguageOverride({});
                return true;
            case 17:
                Capture(TEXT("Sunshaft"));
                Move(Point->GetActorLocation()+FVector(-91,0,92));
                return Advance(1.25);
            case 18:
                Test->TestTrue(TEXT("Hold timer starts inside"), Point->GetCurrentHoldSeconds() > .3f);
                Capture(TEXT("Extraction"));
                Move(Point->GetActorLocation()+FVector(-250,0,98));
                return Advance(.36);
            case 19:
                Test->TestEqual(TEXT("Stepping out cancels hold"), Point->GetCurrentHoldSeconds(), 0.f);
                Move(Point->GetActorLocation()+FVector(0,54,98));
                return Advance(4.1);
            default:
                if (Arena)
                {
                    for (TObjectIterator<UTunaSweeperRaidExperienceWidget> It; It; ++It)
                        if (It->GetWorld() == World && It->IsInViewport()) It->OnContinueRequested.Broadcast();
                    return false;
                }
                CheckGear();
                Test->TestTrue(TEXT("Arrived at base"), World->GetMapName().EndsWith(TEXT("BunkerMap")));
                Test->TestEqual(TEXT("Figurine survives extraction"), Game->CountInventoryItemById(Figurine), Initial + 1);
                Capture(TEXT("Base"));
                Game->SetTextLanguageOverride({});
                return true;
            }
        }

    private:
        static UCaveEntranceWarningGPT62Astra* Dialog(UWorld* World)
        {
            for (TObjectIterator<UCaveEntranceWarningGPT62Astra> It; It; ++It)
                if (It->GetWorld() == World && It->IsInViewport()) return *It;
            return nullptr;
        }

        void Capture(const TCHAR* Name)
        {
            if (!FParse::Param(FCommandLine::Get(), TEXT("TideCaveScreenshots"))) return;
            auto View = GEngine->GetGameViewportWidget();
            TArray<FColor> Pixels;
            FIntVector Size = FIntVector::ZeroValue;
            if (!Test->TestTrue(TEXT("Read PIE viewport"), View.IsValid() &&
                FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size))) return;
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
            Test->TestTrue(TEXT("Save PIE screenshot"), FFileHelper::SaveArrayToFile(Png,
                *(FPaths::ProjectSavedDir() / TEXT("Automation/TideCave") / (FString(Name) + TEXT(".png")))));
        }

        static constexpr int32 Figurine = 6036;
        FAutomationTestBase* Test;
        bool bExtract;
        bool bSawFall = false;
        double VictoryTime = 0.;
        TWeakObjectPtr<ATunaSweeperExtractionPointActor> Point;
        int32 Step = 0, Initial = 0, Reserve = 0, Fillers = 0;
        double Since = FPlatformTime::Seconds(), ResumeAt = 0;
        TArray<FGuid> Gear;
        FVector Entrance = FVector::ZeroVector;
    };
}

static bool RunTideCaveVisit(FAutomationTestBase* Test, bool bExtract)
{
    if (!GEditor || GEditor->PlayWorld || TunaSweeperBuildFlavor::IsDemo() ||
        !FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("MainRaid/RaidVillage_Prairie.umap"), false, true)) return false;
    auto Save = MakeShared<TideCaveTest::FSaveScope>();
    if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(Save->Directory)) return false;
    FRequestPlaySessionParams Play;
    Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
    Play.EditorPlaySettings->NewWindowWidth = 1920;
    Play.EditorPlaySettings->NewWindowHeight = 1080;
    GEditor->RequestPlaySession(Play);
    ADD_LATENT_AUTOMATION_COMMAND(TideCaveTest::FVisit(Test, bExtract));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    // Keep the isolated save directory alive until after PIE shuts down.
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Save]() { return true; }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTideCaveTravel, "TunaSweeper.TideCave.Travel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTideCaveTravel::RunTest(const FString&) { return RunTideCaveVisit(this, false); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTideCaveExtraction, "TunaSweeper.TideCave.Extraction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTideCaveExtraction::RunTest(const FString&) { return RunTideCaveVisit(this, true); }
#endif
