#if WITH_DEV_AUTOMATION_TESTS
#include "AI/Hopper/HopperEnemyCharacter.h"
#include "AI/Hopper/HopperArmModule.h"
#include "HopperNavigationPlay.h"
#include "AI/Hopper/HopperPresentationComponent.h"
#include "AI/TunaSweeperAttackTelegraph.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Weapon/TunaSweeperWeapon.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Component/TunaSweeperVitalsComponent.h"
#include "Component/TunaSweeperScratchComponent.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "Engine/StaticMesh.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Misc/AutomationTest.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"

namespace HopperMk3Test
{
class FPlay : public IAutomationLatentCommand
{
public:
    explicit FPlay(FAutomationTestBase* InTest) : Test(InTest) {}

    bool Update() override
    {
        if (FPlatformTime::Seconds() - StartTime > 100.)
        {
            Test->AddError(TEXT("Mk3 PIE timed out during boarding or combat"));
            return true;
        }
        UWorld* World = GEditor->PlayWorld;
        auto* PC = World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
        auto* Player = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
        if (!Player) return false;
        TActorIterator<ATunaSweeperHopperEnemyCharacter> It(World);
        if (!It) return false;
        auto* H = *It;
        if (H->GetCombatPhase() == EHopperCombatPhase::WaitingForSight)
        {
            Player->SetActorLocation(H->GetActorLocation() + H->GetActorForwardVector()*365.f);
            Player->SetActorRotation((-H->GetActorForwardVector()).Rotation());
            H->BeginEncounterBoarding(PC);
        }
        if (H->GetCombatPhase() != EHopperCombatPhase::Mech || PC->IsHopperShotActive()) return false;
        Player->SetAimWorldPoint(H->GetActorLocation());
        if (Begin < 0.)
        {
            Begin = World->GetTimeSeconds();
            Test->TestEqual(TEXT("Mk3 test map contains Mk3"), H->GetClass()->GetName(), FString(TEXT("BP_HopperEnemyMk3_C")));
            Test->TestEqual(TEXT("Test map durability"), H->GetMechHealth(), 720.f);
            for (UStaticMeshComponent* Mesh : TInlineComponentArray<UStaticMeshComponent*>(H))
            {
                if (Mesh->GetName().StartsWith(TEXT("Armor_Trim_"))) Racks.Add(Mesh);
                if (Mesh->GetName().StartsWith(TEXT("Armor_Lid_"))) Lids.Add(Mesh);
            }
            if (!Test->TestEqual(TEXT("Two stowed racks"), Racks.Num(), 2) ||
                !Test->TestEqual(TEXT("Two hatch lids"), Lids.Num(), 2)) return true;
            Vitals = Player->FindComponentByClass<UTunaSweeperVitalsComponent>();
            if (!Test->TestNotNull(TEXT("Player vitals"), Vitals.Get())) return true;
            InitialHealth = Vitals->GetVitalsState().Health;
            for (auto Rack : Racks)
            {
                int32 Mouths = 0;
                for (USceneComponent* Child : Rack->GetAttachChildren())
                {
                    if (auto* Box = Cast<UBoxComponent>(Child))
                    {
                        Test->TestFalse(TEXT("Stowed launcher is not a weak point"), Box->IsQueryCollisionEnabled());
                    }
                    else if (Child->GetRelativeLocation().X>15.)
                    {
                        ++Mouths;
                        const FVector Pos = Child->GetRelativeLocation();
                        Test->TestTrue(TEXT("Launch point sits inside its physical emitter"),
                            FMath::Abs(Pos.Z - Rack->GetStaticMesh()->GetBoundingBox().Max.Z) < 10.);
                    }
                }
                if (!Test->TestEqual(TEXT("Three actual launch origins per rack"), Mouths, 3)) return true;
            }
        }
        const double Now = World->GetTimeSeconds();
        const float HP = Vitals->GetVitalsState().Health;
        int32 Raised = 0, Open = 0;
        UStaticMeshComponent* Exposed = nullptr;
        for (auto Rack : Racks)
            if (!Rack->bHiddenInGame && Rack->GetRelativeLocation().Z > 18.f) { ++Raised; Exposed = Rack.Get(); }
        for (auto Lid : Lids)
            if (Lid->GetRelativeRotation().Quaternion().GetAngle() > 1.6) ++Open;
        TArray<ATunaSweeperAttackTelegraph*> Shots;
        ATunaSweeperAttackTelegraph* Melee = nullptr;
        ATunaSweeperAttackTelegraph* Cannon = nullptr;
        for (TActorIterator<ATunaSweeperAttackTelegraph> Marker(World); Marker; ++Marker)
        {
            if (Marker->GetOwner()!=H) { Cannon = *Marker; continue; }
            if (Marker->FindComponentByClass<UStaticMeshComponent>()) Shots.Add(*Marker);
            else Melee = *Marker;
        }
        for (auto* Shot : Shots)
        {
            const FVector Point = Shot->GetActorLocation();
            if (const auto* Old = Seen.Find(Shot))
            {
                if (!Point.Equals(*Old,.02)) Test->AddError(TEXT("Retargeted an airborne missile"));
            }
            else
            {
                Seen.Add(Shot, Point);
                if (Stage == 1)
                {
                    const float Offset = FVector::DotProduct(Point - Player->GetActorLocation(), H->GetActorRightVector());
                    Test->TestTrue(TEXT("Middle lane stays clear of all six impacts"), FMath::Abs(Offset)>140.f);
                    if (Offset > 0) ++Positive;
                    else ++Negative;
                }
            }
        }

        auto Capture = [this](const TCHAR* Name)
        {
            if (Captured.Contains(Name)) return;
            Captured.Add(Name);
            FViewport* V = GEditor->GetPIEViewport();
            if (!V) return;
            TArray<FColor> Pixels;
            if (!V->ReadPixels(Pixels)) return;
            const FIntPoint Size = V->GetSizeXY();
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Size.X,Size.Y,TArrayView64<const FColor>(Pixels.GetData(),Pixels.Num()),Png);
            const FString Dir = FPaths::ProjectSavedDir()/TEXT("Screenshots/Hopper/Mk3");
            IFileManager::Get().MakeDirectory(*Dir,true);
            FFileHelper::SaveArrayToFile(Png,*(Dir/Name));
        };
        auto Move = [&](float Distance)
        {
            FVector At = H->GetActorLocation() + H->GetActorForwardVector()*Distance;
            At.Z = Player->GetActorLocation().Z;
            Player->SetActorLocation(At);
        };
        auto FireAt = [&](UStaticMeshComponent* Part, int32 Damage)
        {
            ATunaSweeperWeapon* Rifle = nullptr;
            for (TActorIterator<ATunaSweeperWeapon> Gun(World); Gun; ++Gun)
                if (*Gun == Player->GetEquippedWeapon()) Rifle = *Gun;
            if (!Test->TestNotNull(TEXT("Player has the test rifle"), Rifle)) return false;
            FVector Eye;
            FRotator Look;
            PC->GetPlayerViewPoint(Eye, Look);
            FHitResult Ray;
            const FVector Point = Part->Bounds.Origin;
            if (!Test->TestTrue(TEXT("Cursor reaches the open rack"), World->LineTraceSingleByChannel(
                Ray,Eye,Point,ECC_Visibility) && Ray.GetComponent() && Ray.GetComponent()->GetAttachParent()==Part)) return false;
            return Test->TestTrue(TEXT("Fire through equipped weapon with cursor intent"), Rifle->FireWithAimIntent(
                Player->GetActorForwardVector(), Player, NAME_None, NAME_None, NAME_None,
                0.f, Damage, 0.f, Point, true, H, Ray.GetComponent(), Ray.ImpactPoint, true));
        };
        switch (Stage)
        {
        case 0:
            if (Shots.Num() && Raised == 1 && Open == 1) bSawSingle = true;
            if (Shots.Num()==3) Capture(TEXT("01_Ripple.png"));
            if (Seen.Num()==3 && Shots.IsEmpty())
            {
                Test->TestTrue(TEXT("One open pod fires the three rounds"), bSawSingle);
                Test->TestTrue(TEXT("Standing on the locked impact takes damage"), HP < InitialHealth);
                FTunaSweeperVitalsDelta Restore;
                Restore.Health = 100.f;
                Vitals->ApplyVitalsDelta(Restore);
                InitialHealth = Vitals->GetVitalsState().Health;
                ++Stage;
            }
            break;
        case 1:
            if (Raised == 2 && Open == 2 && Shots.Num()==6) Capture(TEXT("02_Pincer.png"));
            if (Cannon)
            {
                Test->TestTrue(TEXT("Burst aimed into safe middle"), FVector::Dist2D(Cannon->GetActorLocation(), Player->GetActorLocation()) < 15.);
                Test->TestEqual(TEXT("Pincer left row"), Positive,3);
                Test->TestEqual(TEXT("Pincer right row"), Negative,3);
                Test->TestEqual(TEXT("Player held the safe lane"), HP, InitialHealth);
                Test->TestTrue(TEXT("Both pods reached full deployment"),Captured.Contains(TEXT("02_Pincer.png")));
                ++Stage;
            }
            break;
        case 2:
            if (Cannon && Cannon->GetProgress() > .8f)
            {
                bool bAimed = true;
                for (bool bLeft : {false,true})
                {
                    auto* Arm = H->GetArmModule(bLeft);
                    if (!Arm || FVector::DotProduct(-Arm->GetActorUpVector(),
                        (Cannon->GetActorLocation()-Arm->GetActorLocation()).GetSafeNormal()) < .95) bAimed = false;
                }
                if (bAimed) Capture(TEXT("02b_Center.png"));
            }
            if (!Cannon)
            {
                Test->TestTrue(TEXT("Both arms aimed during the warning"), Captured.Contains(TEXT("02b_Center.png")));
                FTunaSweeperVitalsDelta Restore;
                Restore.Health = 100.f;
                Vitals->ApplyVitalsDelta(Restore);
                Move(170);
                ++Stage;
            }
            break;

        case 3:
            if (Melee && Melee->GetProgress()>.64f && !bSlam)
            {
                Capture(TEXT("03_Slam.png"));
                bSlam = true;
                InitialHealth = HP;
            }
            if (bSlam && Melee && Melee->IsHidden() && HP < InitialHealth)
            {
                Capture(TEXT("04_Hit.png"));
                ++Stage;
            }
            break;
        case 4:
            if (!Melee)
            {
                InitialHealth = HP;
                ++Stage;
            }
            break;
        case 5:
            if (Melee && Melee->GetProgress()>.55f && !bStamp)
            {
                Capture(TEXT("05_Stomp.png"));
                bStamp = true;
            }
            if (bStamp && HP < InitialHealth)
            {
                InitialHealth = HP;
                Capture(TEXT("06_Shock.png"));
                ++Stage;
            }
            break;
        case 6:
            if (!Melee)
            {
                Test->TestEqual(TEXT("One wave scores once"),HP,InitialHealth);
                Move(365);
                ++Stage;
            }
            break;
        case 7:
            if (Raised == 1 && Shots.IsEmpty())
            {
                Interrupted = Exposed;
                if (!FireAt(Exposed,24)) return true;
                ++Stage;
            }
            break;
        case 8:
            if (Seen.Num() > 9)
            {
                Test->AddError(FString::Printf(TEXT("Rifle failed to interrupt. Durability %.0f after firing at %s"),
                    H->GetMechHealth(), *GetNameSafe(Interrupted.Get())));
                return true;
            }
            if (Raised == 2)
            {
                Test->TestEqual(TEXT("Rifle hit body through pod"), H->GetMechHealth(), 696.f);
                Test->TestEqual(TEXT("Interrupted pod skipped all three pending launches"), Seen.Num(),9);
                if (!FireAt(Interrupted.Get(),24)) return true;
                ++Stage;
            }
            break;
        case 9:
            if (Shots.Num()>=2 && Interrupted->bHiddenInGame) Capture(TEXT("07_Broken.png"));
            if (Seen.Num()==12 && !Shots.IsEmpty() && Raised == 1)
            {
                Test->TestEqual(TEXT("Second cold hit destroyed the same pod"), H->GetMechHealth(), 672.f);
                Test->TestTrue(TEXT("Opposite rack completed its volley"),Interrupted->bHiddenInGame);
                if (!FireAt(Exposed,32)) return true;
                ++Stage;
            }
            break;
        case 10:
            if (Shots.IsEmpty())
            {
                Test->TestEqual(TEXT("Hot tube amplified 32 to 48"), H->GetMechHealth(),624.f);
                for (auto Rack : Racks)
                    if (!Test->TestTrue(TEXT("Both pods disabled"), Rack->bHiddenInGame)) return true;
                Test->TestTrue(TEXT("Disarmed mech closes to melee"),H->UsesMeleeAttack());
                Move(-170);
                InitialHealth = HP;
                ++Stage;
            }
            break;
        case 11:
            // The charge fills the warning disk. On touchdown progress restarts
            // at the foot and measures the outgoing front. Roll into that front.
            if (Melee && Melee->GetProgress()>.65f) bRearWindup = true;
            if (bRearWindup && Melee && Melee->GetProgress()<.40f)
            {
                if (auto* Scratch = Player->FindComponentByClass<UTunaSweeperScratchComponent>())
                    BeforeRoll = Scratch->GetCurrentScratch();
                auto* Input = Cast<UEnhancedPlayerInput>(PC->PlayerInput);
                auto* Roll = LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Roll.IA_Roll"));
                if (!Test->TestNotNull(TEXT("Enhanced player input"), Input) ||
                    !Test->TestNotNull(TEXT("Roll action"), Roll)) return true;
                Input->InjectInputForAction(Roll, FInputActionValue(true));
                ++Stage;
            }
            break;
        case 12:
            if (Player->IsRolling()) bRolled = true;
            if (Player->IsRolling() && Melee && Melee->GetProgress() > .26f)
                Capture(TEXT("08_Dodge.png"));
            if (!Melee)
            {
                Test->TestTrue(TEXT("Player performed the roll"), bRolled);
                Test->TestEqual(TEXT("Dodge through the rear stomp"), HP, InitialHealth);
                auto* Scratch = Player->FindComponentByClass<UTunaSweeperScratchComponent>();
                Test->TestTrue(TEXT("Wave crossed the rolling player"), Scratch && Scratch->GetCurrentScratch() > BeforeRoll);
                Test->TestEqual(TEXT("No missiles after both pods broke"), Seen.Num(),12);
                Move(170);
                ++Stage;
            }
            break;
        case 13:
            if (Melee)
            {
                UGameplayStatics::ApplyDamage(H,10000.f,PC,Player,nullptr);
                Test->TestTrue(TEXT("Mech permanently defeated"),H->IsDead());
                for (TActorIterator<ATunaSweeperAttackTelegraph> Marker(World); Marker; ++Marker)
                    if (Marker->GetOwner()==H && !Marker->IsActorBeingDestroyed())
                        Test->AddError(TEXT("Incoming damage survived ejection"));
                return true;
            }
            break;
        }
        if (Now - Begin > 52.)
        {
            Test->AddError(FString::Printf(TEXT("Stage %d timed out, player %.0f, mech %.0f, %d unique missiles"), Stage, HP, H->GetMechHealth(), Seen.Num()));
            return true;
        }
        return false;
    }

private:
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Racks, Lids;
    TWeakObjectPtr<UStaticMeshComponent> Interrupted;
    TWeakObjectPtr<UTunaSweeperVitalsComponent> Vitals;
    TMap<TWeakObjectPtr<ATunaSweeperAttackTelegraph>,FVector> Seen;
    TSet<FString> Captured;
    int32 Stage = 0, Positive = 0, Negative = 0;
    bool bSawSingle = false, bSlam = false, bStamp = false, bRolled = false, bRearWindup = false;
    float InitialHealth = 0, BeforeRoll = 0;
    FAutomationTestBase* Test;
    double Begin = -1.;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHopperMk3PlayTest, "TunaSweeper.Hopper.Play.Mk3",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHopperMk3PlayTest::RunTest(const FString&)
{
    if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir()/TEXT("Maps/HopperMk3TestMap.umap"), false, true)) return false;
    ADD_LATENT_AUTOMATION_COMMAND(HopperPlayTest::FStartPlay(this, FVector(285,0,110), FRotator::ZeroRotator, 720));
    ADD_LATENT_AUTOMATION_COMMAND(HopperMk3Test::FPlay(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
