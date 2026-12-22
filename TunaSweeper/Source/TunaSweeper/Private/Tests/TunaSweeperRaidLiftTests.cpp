#if WITH_DEV_AUTOMATION_TESTS
#include "Interaction/TunaSweeperRaidLiftActor.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Game/TunaSweeperGameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Interaction/LiftLaunchShot.h"
#include "Sound/SoundWave.h"
#include "Camera/CameraComponent.h"
#include "Character/TunaSweeperOutfitCatalog.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperOutfitComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vehicle/TunaSweeperATVRiderAnimInstance.h"
#include "Weapon/TunaSweeperWeapon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiftLaunchWeaponTest,
    "TunaSweeper.RaidLift.LaunchWeapon",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLiftLaunchWeaponTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); World->RemoveFromRoot(); };
    auto* Rider = World->SpawnActor<ATunaSweeperTopDownCharacter>();
    if (!TestNotNull(TEXT("Rider"), Rider)) return false;
    Rider->EnsureEquippedWeaponActor();
    auto* Weapon = Rider->EquippedWeapon.Get();
    if (!TestNotNull(TEXT("Weapon"), Weapon)) return false;
    Weapon->SetLaserSightEnabled(true);
    TestTrue(TEXT("Laser on before boarding"), Weapon->IsLaserSightEnabled());
    Rider->SetLiftWeaponHidden(true);
    TestTrue(TEXT("Weapon hidden on boarding"), Weapon->IsHidden());
    TestFalse(TEXT("Beam stopped immediately"), Weapon->IsLaserSightEnabled());
    Rider->RefreshCharacterVisualVisibility();
    TestTrue(TEXT("Visual refresh keeps weapon hidden"), Weapon->IsHidden());
    Rider->SetLiftWeaponHidden(false);
    TestFalse(TEXT("Aborted ride restores weapon"), Weapon->IsHidden());
    TestTrue(TEXT("Same equipped actor"), Rider->GetEquippedWeapon() == Weapon);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiftLaunchTimingTest,
    "TunaSweeper.RaidLift.LaunchTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLiftLaunchTimingTest::RunTest(const FString& Parameters)
{
    using namespace LiftLaunch;
    const auto* Confirmation = LoadObject<USoundWave>(nullptr, ConfirmationPath);
    if (!TestNotNull(TEXT("Departure sound loads"), Confirmation)) return false;
    TestTrue(TEXT("Button and wipe end at handoff"), !Confirmation->bLooping &&
        FMath::IsNearlyEqual(Confirmation->GetDuration(), Cover, .01f));
    const auto* Sound = LoadObject<USoundWave>(nullptr, SoundPath);
    if (!TestNotNull(TEXT("Launch sound loads"), Sound)) return false;
    TestFalse(TEXT("The sound plays once"), bool(Sound->bLooping));
    TestTrue(TEXT("The soundtrack matches the shot duration"), FMath::IsNearlyEqual(Sound->GetDuration(), Finish, .01f));
    TestEqual(TEXT("Chair is parked at boarding"), ChairHeight(0.f), 0.f);
    TestTrue(TEXT("The chair exits at speed"), ChairHeight(Exterior)-ChairHeight(ClearShaft) > 200.f);
    TestTrue(TEXT("The passenger is inside the barrel at the cut"), ChairHeight(Exterior) + 155.f < MuzzleHeight);
    TestTrue(TEXT("The chair clears the bore"), ChairHeight(Fire+.16f) > MuzzleHeight);
    constexpr float Step = 1.f/24.f;
    const float ExitStep = ChairHeight(Fire+.5f) - ChairHeight(Fire+.5f-Step);
    const float CoastStep = ChairHeight(Finish) - ChairHeight(Finish-Step);
    TestTrue(TEXT("Momentum carries the chair up after launch"), ExitStep > CoastStep && CoastStep > 0.f);
    for (float Rate : {24.f, 30.f, 60.f, 120.f})
    {
        for (int32 I = 1; I <= FMath::RoundToInt(Finish*Rate); ++I)
        {
            const float T = I/Rate;
            const float Delta = ChairHeight(T) - ChairHeight((I-1)/Rate);
            // Exclude the spatial jump past the cabin ceiling from velocity comparisons.
            if (T > EnterShaft + 2.f/Rate && T <= Fire+.11f &&
                Delta+.004f < ChairHeight((I-1)/Rate)-ChairHeight((I-2)/Rate))
            {
                AddError(FString::Printf(TEXT("Chair slowed at %.3f s (%.0f fps)"), T, Rate));
                return false;
            }
            if (Delta < -.001f)
            {
                AddError(FString::Printf(TEXT("Chair reversed at %.3f s (%.0f fps)"), T, Rate));
                return false;
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiftLaunchFramingTest,
    "TunaSweeper.RaidLift.GameplayFraming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLiftLaunchFramingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); World->RemoveFromRoot(); };
    using namespace LiftLaunch;
    for (const float Distance : {650.f, 1000.f, 1200.f, 1500.f})
    {
        auto* Shot = World->SpawnActor<ALiftLaunchShot>();
        if (!TestNotNull(TEXT("Launch shot"), Shot)) return false;
        const float FOV = Distance < 800.f ? 65.f : 70.f;
        Shot->BoardingDirection = FRotator(-60.f, 33.f, 0.f).Vector();
        Shot->BoardingFocus = FVector(-42, 81, 71);
        Shot->ViewDistance = Distance;
        Shot->ViewWidth = Distance * 2.f * FMath::Tan(FMath::DegreesToRadians(FOV * .5f));
        Shot->ViewHeight = Shot->ViewWidth * 9.f/16.f;
        Shot->Lens->SetFieldOfView(FOV);
        Shot->Frame(FlyBy);
        const FVector FixedEye = Shot->Lens->GetRelativeLocation();
        double PreviousDepth = 0.;
        for (int32 Step=0; Step<=FMath::RoundToInt(Finish * 60.f); ++Step)
        {
            const float Time = Step/60.f;
            Shot->Frame(Time);
            const FVector Eye = Shot->Lens->GetRelativeLocation();
            const FVector Forward = Shot->Lens->GetRelativeRotation().Vector();
            const FVector Rider(0, 0, ChairHeight(Time)+67.f);
            if (Step == 0)
                TestTrue(TEXT("Start on the current game view"), (Eye + Forward*Distance).Equals(Shot->BoardingFocus, .01f));
            const double Depth = FVector::DotProduct(Rider-Eye,Forward);
            const bool bFramed = Time < EnterShaft ? Depth > Distance*.95f
                : Time < FlyBy ? FMath::Abs(Depth-Distance) < .02
                : Eye.Equals(FixedEye,.01f) && (Time < FlyBy+.01f || Depth > PreviousDepth)
                    && (Time < FlyBy+.5f || (Depth > 4.*Distance && Forward.Z > .92));
            PreviousDepth = Depth;
            if (!bFramed || !FMath::IsNearlyEqual(Shot->Lens->FieldOfView, FOV))
            {
                AddError(FString::Printf(TEXT("Unexpected camera position, speed or FOV at %.3f s (%.0f cm)"), Time, Distance));
                return false;
            }
        }
        Shot->Frame(ClearShaft);
        const FVector Bottom(0, 0, ChairHeight(ClearShaft));
        const FVector Up = Shot->Lens->GetRelativeRotation().RotateVector(FVector::UpVector);
        TestTrue(TEXT("Chair clears the top of the shaft view before the exterior cut"),
            FVector::DotProduct(Bottom-Shot->Lens->GetRelativeLocation(), Up) > Shot->ViewHeight*.5f);
        Shot->Destroy();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiftLaunchWardrobeTest,
    "TunaSweeper.RaidLift.HandsAndSeatedOutfits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLiftLaunchWardrobeTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); World->RemoveFromRoot(); };
    auto* PlayerClass = LoadClass<ATunaSweeperTopDownCharacter>(nullptr,
        TEXT("/Game/Characters/Player/BP_TunaSweeperPlayerCharacter.BP_TunaSweeperPlayerCharacter_C"));
    auto* Catalog = LoadObject<UTunaSweeperOutfitCatalog>(nullptr,
        TEXT("/Game/Characters/Player/LunaMk2/Outfits/DA_LunaMk2_Outfits.DA_LunaMk2_Outfits"));
    if (!TestNotNull(TEXT("Player"), PlayerClass) || !TestNotNull(TEXT("Outfits"), Catalog)) return false;
    auto* Rider = World->SpawnActor<ATunaSweeperTopDownCharacter>(PlayerClass);
    auto* Outfit = Rider ? Rider->GetOutfitComponent() : nullptr;
    if (!TestNotNull(TEXT("Rider outfit"), Outfit)) return false;
    Rider->SetActorRotation(FRotator(0.f, -129.45f, 0.f));
    auto* Body = Rider->GetMesh();
    Body->SetAnimInstanceClass(UTunaSweeperLiftChairAnimInstance::StaticClass());
    Body->TickAnimation(1.f/60.f, false);
    Body->RefreshBoneTransforms();
    for (const TCHAR* Side : {TEXT("_l"), TEXT("_r")})
    {
        const auto Bone = [&](const TCHAR* Name)
        {
            return Rider->GetActorTransform().InverseTransformPosition(Body->GetSocketLocation(FName(*(FString(Name)+Side))));
        };
        const FVector Elbow = Bone(TEXT("lowerarm"));
        const FVector Wrist = Bone(TEXT("hand"));
        const FVector Knuckle = Bone(TEXT("middle_01"));
        const FVector Tip = Bone(TEXT("middle_03"));
        TestTrue(TEXT("Elbows stay close and below shoulders"), FMath::Abs(Elbow.Y) < 19 && Elbow.Z < Bone(TEXT("upperarm")).Z - 5);
        TestTrue(TEXT("Wrists approach the pad from above"), Wrist.Z > 11.56 && Wrist.Z < 16 && Wrist.X < 2.83);
        TestTrue(TEXT("Middle knuckles straddle the rounded front"), FMath::Abs(FMath::Abs(Knuckle.Y)-27.51) < 1.5 && Knuckle.X > 4);
        TestTrue(TEXT("Fingers curl over the lip"), Tip.X > 4 && Tip.Z < 11.56 && Tip.Z > 6);
        TestTrue(TEXT("Thumb on the inside"), FMath::Abs(Bone(TEXT("thumb_02")).Y) < FMath::Abs(Knuckle.Y));
    }
    for (FName Id : {FName(TEXT("Maid")), FName(TEXT("SchoolUniform")), FName(TEXT("Sportswear"))})
    {
        const auto* Definition = Catalog->FindOutfit(Id);
        if (!TestNotNull(*Id.ToString(), Definition) || !TestTrue(TEXT("Dress rider"), Outfit->ApplyOutfit(*Definition))) return false;
        auto* Clothes = Outfit->GetClothingMesh();
        if (!TestNotNull(TEXT("Clothing"), Clothes)) return false;
        const bool bSkirt = Id != TEXT("Sportswear");
        const int32 Slot = Clothes->GetMaterialIndex(Id == TEXT("Maid") ? TEXT("M_Maid_Skirt") : TEXT("M_Uniform_Skirt"));
        if (bSkirt && !TestTrue(TEXT("Original skirt slot"), Slot != INDEX_NONE)) return false;
        for (bool bPaused : {false, true})
        {
            if (bPaused) Clothes->SuspendClothingSimulation();
            else Clothes->ResumeClothingSimulation();
            auto* Shot = World->SpawnActor<ALiftLaunchShot>();
            if (!TestNotNull(TEXT("Launch camera"), Shot)) return false;
            Shot->PrepareSkirt(Rider);
            TestEqual(TEXT("Picker leaves simulation alone"), Clothes->IsClothingSimulationSuspended(), bPaused);
            if (bSkirt) TestTrue(TEXT("Picker keeps the standing skirt"), Clothes->IsMaterialSectionShown(Slot, 0));
            Shot->FitSeatedSkirt(Rider);
            TestEqual(TEXT("Simulation while seated"), Clothes->IsClothingSimulationSuspended(), bPaused || bSkirt);
            TestEqual(TEXT("Only skirts are replaced"), Shot->Garment.IsValid(), bSkirt);
            if (bSkirt)
            {
                TestFalse(TEXT("No double skirt"), Clothes->IsMaterialSectionShown(Slot, 0));
                TestTrue(TEXT("Seated cut follows rider"), Shot->Lap->GetAttachParent() == Rider->GetRootComponent());
                TestTrue(TEXT("Correct seated cut"), Shot->Lap->GetStaticMesh() && Shot->Lap->GetStaticMesh()->GetName() == TEXT("SM_LiftLap_")+Id.ToString());
                TestNotNull(TEXT("Seated hem"), Shot->Hem.Get());
            }
            Shot->RestoreSkirt();
            if (bSkirt) TestTrue(TEXT("Original skirt restored"), Clothes->IsMaterialSectionShown(Slot, 0));
            TestEqual(TEXT("Restore the previous simulation state"), Clothes->IsClothingSimulationSuspended(), bPaused);
            Shot->Destroy();
        }
        Clothes->ResumeClothingSimulation();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaSweeperRaidLiftPlatformTest,
    "TunaSweeper.RaidLift.PlatformAndLockedInteraction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaSweeperRaidLiftPlatformTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); World->RemoveFromRoot(); };
    auto* Lift = World->SpawnActor<ATunaSweeperRaidLiftActor>();
    auto* Pawn = World->SpawnActor<APawn>();
    if (!TestNotNull(TEXT("Lift"), Lift) || !TestNotNull(TEXT("Pawn"), Pawn)) return false;
    // APawn has no root by default; supply one so test locations are real.
    auto* Root = NewObject<USceneComponent>(Pawn);
    Pawn->SetRootComponent(Root);
    Root->RegisterComponent();
    Lift->SetActorLocationAndRotation(FVector(500, 300, 40), FRotator(0, 90, 0));
    const auto Place = [Lift, Pawn](const FVector& Local) { Pawn->SetActorLocation(Lift->GetActorTransform().TransformPosition(Local)); };
    Place(FVector(0, 0, 108));
    TestTrue(TEXT("Standing pawn is accepted on rotated lift"), Lift->IsPawnOnPlatform(Pawn));
    TestFalse(TEXT("Unrepaired lift cannot open picker"), Lift->TravelToTargetLevel(Pawn));
    TestFalse(TEXT("Selection without open picker cannot travel"), Lift->SelectArrival(ETunaSweeperRaidArrivalGroup::Forest));
    Place(FVector(160, 0, 108));
    TestFalse(TEXT("Nearby pawn outside platform is rejected"), Lift->IsPawnOnPlatform(Pawn));
    Place(FVector(0, 0, -20));
    TestFalse(TEXT("Pawn underneath lift is rejected"), Lift->IsPawnOnPlatform(Pawn));
    Place(FVector(0, 0, 300));
    TestFalse(TEXT("Pawn above lift is rejected"), Lift->IsPawnOnPlatform(Pawn));
    TestFalse(TEXT("Missing pawn is rejected"), Lift->IsPawnOnPlatform(nullptr));
    return true;
}


namespace RaidLiftTest
{
struct FContextAccess : UGameInstance
{
    static void Attach(UGameInstance* Instance, FWorldContext* Context)
    { auto Member = &FContextAccess::WorldContext; Instance->*Member = Context; }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaSweeperRaidLiftRepairTest,
    "TunaSweeper.RaidLift.RepairMaterialsAndPersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTunaSweeperRaidLiftRepairTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    TStrongObjectPtr<UTunaSweeperGameInstance> Game(NewObject<UTunaSweeperGameInstance>(GEngine));
    RaidLiftTest::FContextAccess::Attach(Game.Get(), &Context);
    Context.OwningGameInstance = Game.Get();
    World->SetGameInstance(Game.Get());
    Game->bInventoryStateInitialized = true;
    Game->bSuppressSaveWritesForTests = true;
    Game->UGameInstance::Init();
    ON_SCOPE_EXIT {
        Game->UGameInstance::Shutdown(); World->SetGameInstance(nullptr); Context.OwningGameInstance = nullptr;
        RaidLiftTest::FContextAccess::Attach(Game.Get(), nullptr); World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World); World->RemoveFromRoot();
    };
    Game->ResetPlayerSlotArrays();
    Game->WorldProgressStatesById.Reset();
    auto* Lift = World->SpawnActor<ATunaSweeperRaidLiftActor>();
    if (!TestNotNull(TEXT("Lift spawns"), Lift)) return false;
    Lift->RefreshPassage();
    auto* RepairMarker = Lift->FindComponentByClass<UTunaSweeperInteractableComponent>();
    if (!TestNotNull(TEXT("Lift interaction marker"), RepairMarker)) return false;
    TestTrue(TEXT("An unrepaired lift shows the repair requirement"), RepairMarker->bShowRequirementPreview);
    if (TestEqual(TEXT("There is one required part"), RepairMarker->RequirementPreviews.Num(), 1))
    {
        const auto& Preview = RepairMarker->RequirementPreviews[0];
        TestEqual(TEXT("The repair icon reports one part"), Preview.Quantity, 1);
        TestTrue(TEXT("The preview uses the High Capacity Capacitor icon"),
            Preview.Icon && Preview.Icon->GetFName() == FName(TEXT("T_UIIcon_HighCapacityCapacitor")));
    }
    TestTrue(TEXT("Unrelated part added"), Game->AddItemToFirstAvailableInventorySlot(6010, 1));
    TestFalse(TEXT("Interaction with the wrong part cannot repair lift"), Lift->RepairPassageFromInteraction(nullptr));
    TestEqual(TEXT("Rejected repair preserves unrelated part"), Game->CountInventoryItemById(6010), 1);
    TestFalse(TEXT("Rejected repair does not unlock lift"), Lift->IsPassageUnlocked());
    Game->ResetPlayerSlotArrays();
    TestTrue(TEXT("Electromagnets added"), Game->AddItemToFirstAvailableInventorySlot(6026, 3));
    TestFalse(TEXT("Electromagnets alone cannot repair lift"), Lift->RepairPassage(false));
    TestEqual(TEXT("Missing capacitor preserves electromagnets"), Game->CountInventoryItemById(6026), 3);
    Game->ResetPlayerSlotArrays();
    TestTrue(TEXT("Capacitors restored"), Game->AddItemToFirstAvailableInventorySlot(6025, 2));
    TestTrue(TEXT("Capacitor alone repairs lift without electromagnets"), Lift->RepairPassage(false));
    TestFalse(TEXT("Repaired lift clears the repair requirement"), RepairMarker->bShowRequirementPreview);
    TestEqual(TEXT("Exactly one capacitor is consumed"), Game->CountInventoryItemById(6025), 1);
    TestTrue(TEXT("Electromagnets remain available as items"), Game->AddItemToFirstAvailableInventorySlot(6026, 3));
    TestFalse(TEXT("Duplicate repair is rejected"), Lift->RepairPassage(false));
    TestEqual(TEXT("Duplicate repair preserves remaining capacitor"), Game->CountInventoryItemById(6025), 1);
    TestEqual(TEXT("Duplicate repair preserves unrelated electromagnets"), Game->CountInventoryItemById(6026), 3);
    FTunaSweeperWorldProgressSaveData Saved;
    TestTrue(TEXT("Repair produces persisted world progress"), Game->TryGetWorldProgressState(TEXT("world.passage.raid_lift"), Saved));
    const auto SavedProgress = Game->WorldProgressStatesById;
    Game->WorldProgressStatesById.Reset();
    TestFalse(TEXT("Fresh progression locks lift"), Lift->IsPassageUnlocked());
    Game->WorldProgressStatesById = SavedProgress;
    auto* Restored = World->SpawnActor<ATunaSweeperRaidLiftActor>();
    if (!TestNotNull(TEXT("Restored lift spawns"), Restored)) return false;
    TestTrue(TEXT("Restored progression unlocks every lift instance"), Restored->IsPassageUnlocked());
    TestFalse(TEXT("Restored lift cannot consume another capacitor"), Restored->RepairPassage(false));
    TestEqual(TEXT("Restored lift preserves remaining capacitor"), Game->CountInventoryItemById(6025), 1);
    TestEqual(TEXT("Restored lift preserves unrelated electromagnets"), Game->CountInventoryItemById(6026), 3);
    return true;
}
#endif
