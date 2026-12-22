#include "Interaction/TunaSweeperRaidLiftActor.h"
#include "UI/TunaSweeperRaidLiftWidget.h"
#include "Interaction/LiftLaunchShot.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Subsystem/TunaSweeperAchievementSubsystem.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Image.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Vehicle/TunaSweeperATVRiderAnimInstance.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Player/TunaSweeperPlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // The padded back reaches X=34.5, and the cushion top is at Z=53.5.
    const FVector SeatedPelvis(40, 0, 61);
}

ATunaSweeperRaidLiftActor::ATunaSweeperRaidLiftActor()
{
    DepartureSound = FSoftObjectPath(LiftLaunch::ConfirmationPath);
    RequiredProgressId = TEXT("world.passage.raid_lift");
    TravelStringKey = TEXT("ui.lift.choose");
    PickerClass = FSoftObjectPath(TEXT("/Game/UI/RaidLift/WBP_RaidLift_GPT63Astra.WBP_RaidLift_GPT63Astra_C"));
    FTunaSweeperItemStack Part;
    Part.ItemId = 6025;
    Part.Quantity = 1;
    RepairParts.Add(Part);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    VisualMesh->SetStaticMesh(Cube.Object);
    VisualMesh->SetRelativeLocation(FVector(0, 0, 10));
    VisualMesh->SetRelativeScale3D(FVector(2.4, 2.4, 0.2));
    VisualMesh->SetCollisionProfileName(TEXT("BlockAll"));
    LeftRail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftRail"));
    RightRail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightRail"));
    for (UStaticMeshComponent* Rail : {LeftRail.Get(), RightRail.Get()})
    {
        Rail->SetupAttachment(SceneRoot);
        Rail->SetStaticMesh(Cube.Object);
        Rail->SetRelativeScale3D(FVector(0.16, 0.16, 5));
        Rail->SetCollisionProfileName(TEXT("BlockAll"));
    }
    LeftRail->SetRelativeLocation(FVector(-110, -110, 250));
    RightRail->SetRelativeLocation(FVector(-110, 110, 250));
    for (const TCHAR* Name : {TEXT("Forest"), TEXT("VillageEast"), TEXT("VillageWest"), TEXT("Plains")})
    {
        DestinationImages.Add(TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Game/UI/RaidLift/T_Lift_%s.T_Lift_%s"), Name, Name))));
    }
}
void ATunaSweeperRaidLiftActor::ApplyPassagePresentation(bool bUnlocked)
{
    if (!ReadyRailStatusMaterial || !LeftRail || !LeftRail->GetStaticMesh()) return;

    static const FName StatusLensSlot(TEXT("StatusLens"));
    const int32 Index = LeftRail->GetMaterialIndex(StatusLensSlot);
    if (Index != INDEX_NONE)
    {
        LeftRail->SetMaterial(Index, bUnlocked ? ReadyRailStatusMaterial.Get() : LeftRail->GetStaticMesh()->GetMaterial(Index));
    }
}

bool ATunaSweeperRaidLiftActor::IsPawnOnPlatform(const APawn* Pawn) const
{
    if (!IsValid(Pawn)) return false;
    if (const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Pawn); Character && Character->IsDead()) return false;
    if (const auto* PC = Cast<ATunaSweeperPlayerController>(Pawn->GetController()); PC &&
        (PC->IsDialogueSequenceActive() || PC->IsPauseMenuOpen() || PC->IsInventoryUiOpen() || PC->IsHousingModeOpen())) return false;

    if (bUseChairBoardingArea)
    {
        const FVector Local = TravelInterior->GetComponentTransform().InverseTransformPosition(Pawn->GetActorLocation());
        const FVector Extent = TravelInterior->GetUnscaledBoxExtent();
        return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
    }
    const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
    return FMath::Abs(Local.X) <= 115 && FMath::Abs(Local.Y) <= 115 && Local.Z >= 20 && Local.Z <= 180;
}
UTexture2D* ATunaSweeperRaidLiftActor::GetDestinationImage(int32 Index) const
{
    return DestinationImages.IsValidIndex(Index) ? DestinationImages[Index].LoadSynchronous() : nullptr;
}
bool ATunaSweeperRaidLiftActor::TravelToTargetLevel(APawn* Pawn)
{
    auto* PC = Pawn ? Cast<ATunaSweeperPlayerController>(Pawn->GetController()) : nullptr;
    if (!PC || !PC->IsLocalController() || !IsPassageUnlocked() || !IsPawnOnPlatform(Pawn)
        || Picker || RideFade || PC->IsPauseMenuOpen() || PC->IsInventoryUiOpen() || PC->IsHousingModeOpen()
        || PC->IsDialogueSequenceActive() || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored()) return false;
    const auto WidgetClass = PickerClass.LoadSynchronous();
    if (!WidgetClass) return false;
    Picker = CreateWidget<UTunaSweeperRaidLiftWidget>(PC, WidgetClass);
    if (!Picker) return false;
    if (bUseChairBoardingArea)
    {
        FActorSpawnParameters Spawn;
        Spawn.Owner = this;
        Spawn.ObjectFlags = RF_Transient;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FTransform Seat = VisualMesh->GetComponentTransform();
        LaunchShot = GetWorld()->SpawnActor<ALiftLaunchShot>(Seat.TransformPosition(FVector(SeatedPelvis.X,0,0)), Seat.Rotator(), Spawn);
        if (!LaunchShot)
        {
            Picker = nullptr;
            return false;
        }
        LaunchShot->PrepareSkirt(Pawn);
    }
    if (auto* Character = Cast<ATunaSweeperTopDownCharacter>(Pawn)) Character->CancelActiveGameplayActions();
    Passenger = Pawn;
    PassengerController = PC;
    Picker->InitializeLift(this);
    Picker->AddToViewport(100);
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    FInputModeUIOnly Input;
    UWidget* FirstButton = Picker->GetDesiredFocusWidget();
    Input.SetWidgetToFocus(FirstButton ? FirstButton->TakeWidget() : Picker->TakeWidget());
    Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Input);
    PC->bShowMouseCursor = true;
    return true;
}
bool ATunaSweeperRaidLiftActor::HasVisitedDestination(ETunaSweeperRaidArrivalGroup Group) const
{
    const auto* History = UGameInstance::GetSubsystem<UTunaSweeperAchievementSubsystem>(GetGameInstance());
    if (!History) return false;
    switch (Group)
    {
    case ETunaSweeperRaidArrivalGroup::Forest: return History->HasReachedLocation(TEXT("region.forest"));
    case ETunaSweeperRaidArrivalGroup::VillageWest:
    case ETunaSweeperRaidArrivalGroup::VillageEast: return History->HasReachedLocation(TEXT("region.village"));
    case ETunaSweeperRaidArrivalGroup::Plains: return History->HasReachedLocation(TEXT("region.plains"));
    default: return false;
    }
}

bool ATunaSweeperRaidLiftActor::SelectArrival(ETunaSweeperRaidArrivalGroup Group)
{
    if (!Picker || RideFade || !HasVisitedDestination(Group) || !IsPassageUnlocked() || !IsPawnOnPlatform(Passenger.Get())
        || Passenger->GetController() != Picker->GetOwningPlayer()) return false;
    switch (Group)
    {
    case ETunaSweeperRaidArrivalGroup::Forest: SetDestination(ETunaSweeperLevelTravelDestination::Forest); break;
    case ETunaSweeperRaidArrivalGroup::VillageEast:
    case ETunaSweeperRaidArrivalGroup::VillageWest: SetDestination(ETunaSweeperLevelTravelDestination::Village); break;
    case ETunaSweeperRaidArrivalGroup::Plains: SetDestination(ETunaSweeperLevelTravelDestination::Plains); break;
    default: return false;
    }
    SelectedArrival = Group;
    APawn* Pawn = Passenger.Get();
    if (bUseChairBoardingArea) return BeginDeparture();
    ClosePicker();
    return Super::TravelToTargetLevel(Pawn);
}

bool ATunaSweeperRaidLiftActor::BeginDeparture()
{
    auto* Viewport = UGameViewportSubsystem::Get();
    if (!Viewport || !PassengerController.IsValid() || !IsValid(LaunchShot)) return false;

    // The same overlay covers the picker-to-seat cut and the later map travel.
    FGameViewportWidgetSlot Slot;
    Slot.ZOrder = 900;
    UImage* Fade = NewObject<UImage>(this);
    if (UMaterialInterface* Surface = DepartureSurface.LoadSynchronous())
    {
        Fade->SetBrushFromMaterial(Surface);
        DepartureWipe = Fade->GetDynamicMaterial();
    }
    if (!DepartureWipe) Fade->SetBrush(FSlateColorBrush(FLinearColor::Black));
    Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (!Viewport->AddWidget(Fade, Slot))
    {
        DepartureWipe = nullptr;
        return false;
    }
    RideFade = Fade;
    SelectionElapsed = 0.f;
    SetWipe(0.f);
    Picker->SetDepartureProgress(SelectedArrival, 0.f);
    // The prepared shot is destroyed on cancellation, taking this cue with it.
    if (auto* Sound = DepartureSound.LoadSynchronous())
        UGameplayStatics::SpawnSoundAttached(Sound, LaunchShot->GetRootComponent(), NAME_None, FVector::ZeroVector,
            EAttachLocation::KeepRelativeOffset, true);
    PassengerController->bShowMouseCursor = false;
    SetActorTickEnabled(true);
    return true;
}

void ATunaSweeperRaidLiftActor::SetWipe(float Phase)
{
    if (DepartureWipe)
    {
        int32 Width = 0, Height = 0;
        PassengerController->GetViewportSize(Width, Height);
        if (Height > 0) DepartureWipe->SetScalarParameterValue(TEXT("Aspect"), float(Width)/Height);
        DepartureWipe->SetScalarParameterValue(TEXT("Sweep"), Phase);
    }
    else
    {
        // Retain an upward wipe if the UI material is unavailable.
        RideFade->SetRenderTransformPivot(FVector2D(.5, Phase <= .5f ? 1 : 0));
        RideFade->SetRenderScale(FVector2D(1, FMath::Max(.0001f, 1.f-FMath::Abs(2.f*Phase-1.f))));
    }
}

void ATunaSweeperRaidLiftActor::RemoveOverlay()
{
    if (RideFade) RideFade->RemoveFromParent();
    RideFade = nullptr;
    DepartureWipe = nullptr;
}

bool ATunaSweeperRaidLiftActor::StartChairRide(ATunaSweeperTopDownCharacter* Character)
{
    auto* Mesh = Character->GetMesh();
    auto* Movement = Character->GetCharacterMovement();
    if (!Mesh || !Movement || Mesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint) return false;

    BoardingTransform = Character->GetActorTransform();
    VisualMesh->SetMobility(EComponentMobility::Movable);
    if (!Character->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale))
    {
        return false;
    }
    Character->SetLiftWeaponHidden(true);
    BoardingMovementMode = Movement->MovementMode;
    BoardingCustomMode = Movement->CustomMovementMode;
    StandingAnimClass = Mesh->GetAnimClass();
    bBoardingCollision = Character->GetActorEnableCollision();
    ParkedChairLocation = VisualMesh->GetRelativeLocation();
    RideClock = 0.;
    Movement->StopMovementImmediately();
    Movement->DisableMovement();
    Character->SetActorEnableCollision(false);
    Character->SetActorRelativeLocation(SeatedPelvis);
    Mesh->SetAnimInstanceClass(UTunaSweeperLiftChairAnimInstance::StaticClass());
    Picker->RemoveFromParent();
    Picker = nullptr;

    bMarkerWasHidden = InteractableComponent->bHiddenInGame;
    InteractableComponent->SetHiddenInGame(true, true);
    ParkedCollision = VisualMesh->GetCollisionEnabled();
    VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LaunchShot->Start(PassengerController.Get());
    if (auto* Spark = RailContactSpark.LoadSynchronous())
    {
        const FTransform& Rail = LeftRail->GetComponentTransform();
        const FVector Direction = Rail.GetUnitAxis(EAxis::Z) + .18f * Rail.GetUnitAxis(EAxis::X);
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Spark,
            Rail.TransformPosition(FVector(12, 11, 106)), Direction.Rotation(), FVector(.85f), true, true, ENCPoolMethod::None, false);
    }
    return true;
}

void ATunaSweeperRaidLiftActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!RideFade) return;
    auto* Character = Cast<ATunaSweeperTopDownCharacter>(Passenger.Get());
    const bool bValidRide = Character && PassengerController.IsValid() && PassengerController->GetPawn() == Character
        && IsValid(LaunchShot) && IsPassageUnlocked();
    if (Picker)
    {
        // Input stays with the picker until the screen is covered. Only then take
        // ownership of the character, camera, animation and collision.
        if (!bValidRide || !Picker->IsInViewport() || !IsPawnOnPlatform(Character) || Character->GetAttachParentActor())
        {
            ClosePicker();
            return;
        }
        SelectionElapsed = FMath::Min(LiftLaunch::Cover, SelectionElapsed + DeltaSeconds);
        Picker->SetDepartureProgress(SelectedArrival, FMath::Min(1.f, SelectionElapsed/LiftLaunch::CardBounce));
        SetWipe(.5f * FMath::SmoothStep(LiftLaunch::CardBounce, LiftLaunch::Cover, SelectionElapsed));
        if (SelectionElapsed >= LiftLaunch::Cover - UE_SMALL_NUMBER && !StartChairRide(Character)) ClosePicker();
        return;
    }
    if (!bValidRide || Character->GetAttachParentActor() != this || Character->IsDead()
        || PassengerController->GetViewTarget() != LaunchShot)
    {
        FinishChairRide(true);
        return;
    }
    // Accumulate in double precision so a fixed-rate frame exactly on the release
    // boundary does not render the muzzle a frame before its exhaust.
    const float PreviousElapsed = GetRideElapsed();
    RideClock = FMath::Min(double(LiftLaunch::Finish), RideClock + DeltaSeconds);
    const float RideElapsed = GetRideElapsed();
    VisualMesh->SetRelativeLocation(ParkedChairLocation + FVector::UpVector * LiftLaunch::ChairHeight(RideElapsed),
        false, nullptr, ETeleportType::TeleportPhysics);
    LaunchShot->Frame(RideElapsed);
    if (RideElapsed < LiftLaunch::Reveal)
    {
        SetWipe(.5f + .5f * FMath::SmoothStep(0.f, LiftLaunch::Reveal, RideElapsed));
    }
    else
    {
        if (PreviousElapsed < LiftLaunch::Reveal)
        {
            RideFade->SetBrush(FSlateColorBrush(FLinearColor::Black));
            RideFade->SetRenderScale(FVector2D(1, 1));
            DepartureWipe = nullptr;
        }
        RideFade->SetRenderOpacity(FMath::SmoothStep(LiftLaunch::Finish-.31f, LiftLaunch::Finish-.06f, RideElapsed));
    }
    if (RideElapsed >= LiftLaunch::Finish)
    {
        SetActorTickEnabled(false);
        if (!Super::TravelToTargetLevel(Character)) FinishChairRide(true);
    }
}

void ATunaSweeperRaidLiftActor::FinishChairRide(bool bRestoreBoardingState)
{
    if (!RideFade || Picker) return;
    if (IsValid(LaunchShot)) LaunchShot->Stop(bRestoreBoardingState);
    LaunchShot = nullptr;
    RemoveOverlay();
    if (bRestoreBoardingState)
    {
        VisualMesh->SetRelativeLocation(ParkedChairLocation);
        VisualMesh->SetCollisionEnabled(ParkedCollision);
        InteractableComponent->SetHiddenInGame(bMarkerWasHidden, true);
        if (auto* Character = Cast<ATunaSweeperTopDownCharacter>(Passenger.Get()))
        {
            if (Character->GetAttachParentActor() == this)
            {
                Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Character->SetActorTransform(BoardingTransform, false, nullptr, ETeleportType::TeleportPhysics);
            }
            Character->SetActorEnableCollision(bBoardingCollision);
            Character->SetLiftWeaponHidden(false);
            if (!Character->IsDead())
            {
                Character->GetMesh()->SetAnimInstanceClass(StandingAnimClass);
                Character->GetCharacterMovement()->SetMovementMode(EMovementMode(BoardingMovementMode), BoardingCustomMode);
            }
        }
        SetActorTickEnabled(bUseSlidingDoors);
    }
    StandingAnimClass = nullptr;
    ReleasePassenger(bRestoreBoardingState);
}

void ATunaSweeperRaidLiftActor::ClosePicker()
{
    if (!Picker) return;
    RemoveOverlay();
    SetActorTickEnabled(bUseSlidingDoors);
    if (IsValid(LaunchShot)) LaunchShot->Stop(false);
    LaunchShot = nullptr;
    Picker->RemoveFromParent();
    Picker = nullptr;
    ReleasePassenger(true);
}

void ATunaSweeperRaidLiftActor::ReleasePassenger(bool bRestoreInput)
{
    auto* PC = PassengerController.Get();
    const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Passenger.Get());
    const bool bCanRestoreInput = bRestoreInput && PC && Passenger.IsValid() && PC->GetPawn() == Passenger.Get()
        && (!Character || !Character->IsDead()) && !PC->IsDialogueSequenceActive();
    Passenger.Reset();
    PassengerController.Reset();
    if (PC)
    {
        // Balance only this picker’s input locks; do not reset locks owned by other systems.
        PC->SetIgnoreMoveInput(false);
        PC->SetIgnoreLookInput(false);
        if (!bCanRestoreInput) return;
        if (PC->IsPauseMenuOpen()) PC->ApplyDefaultGameInputMode();
        else
        {
            FInputModeGameAndUI Input;
            Input.SetHideCursorDuringCapture(false);
            Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Input);
            PC->bShowMouseCursor = true;
        }
    }
}
void ATunaSweeperRaidLiftActor::EndPlay(const EEndPlayReason::Type Reason)
{
    FinishChairRide(Reason == EEndPlayReason::Destroyed || Reason == EEndPlayReason::RemovedFromWorld);
    ClosePicker();
    Super::EndPlay(Reason);
}
