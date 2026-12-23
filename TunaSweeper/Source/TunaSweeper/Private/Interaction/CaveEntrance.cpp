#include "Interaction/CaveEntrance.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Player/TunaSweeperPlayerController.h"
#include "UI/Astra/CaveEntranceWarningGPT62Astra.h"

ACaveEntrance::ACaveEntrance()
{
    Destination = ETunaSweeperLevelTravelDestination::AntCave;
    VisualMesh->SetStaticMesh(nullptr);
    VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InteractableComponent->SetInteractionDisplayNameStringKey(TEXT("ui.interaction.inspect_cave_entrance"));
    WarningClass = FSoftObjectPath(TEXT("/Game/UI/Astra/WBP_CaveEntranceWarning_GPT62Astra.WBP_CaveEntranceWarning_GPT62Astra_C"));
}

ATideCaveEntrance::ATideCaveEntrance()
{
    Destination = ETunaSweeperLevelTravelDestination::TideCave;
    InteractableComponent->SetInteractionDisplayNameStringKey(TEXT("ui.tide_cave.inspect"));
}

ATideCaveLadder::ATideCaveLadder()
{
    Destination = ETunaSweeperLevelTravelDestination::Village;
    VisualMesh->SetStaticMesh(nullptr);
    VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InteractableComponent->SetInteractionDisplayNameStringKey(TEXT("ui.tide_cave.leave"));
}

bool ACaveEntrance::CanInspect(const ATunaSweeperTopDownCharacter* Character, const ATunaSweeperPlayerController* Controller) const
{
    return IsValid(Character) && IsValid(Controller) && GetWorld() == Character->GetWorld() &&
        Controller->GetPawn() == Character && Controller->IsLocalController() && Controller->GetLocalPlayer() &&
        !Character->IsDead() && !Character->IsMountedInVehicle() && IsWithinInteractionDistance(Character) &&
        FMath::Abs(InteractableComponent->GetComponentLocation().Z - Character->GetActorLocation().Z) <= GetInteractionDistance() &&
        !UGameplayStatics::IsGamePaused(this) && !Controller->IsDialogueSequenceActive() &&
        !Controller->IsHopperShotActive() && !Controller->IsPauseMenuOpen() && !Controller->IsInventoryUiOpen() &&
        !Controller->IsHousingModeOpen() && !IsActorBeingDestroyed();
}

bool ACaveEntrance::CanContinueInspection() const
{
    return CanInspect(InspectingCharacter.Get(), InspectingController.Get());
}

bool ACaveEntrance::TravelToTargetLevel(APawn* InstigatorPawn)
{
    auto* Character = Cast<ATunaSweeperTopDownCharacter>(InstigatorPawn);
    auto* Controller = Character ? Cast<ATunaSweeperPlayerController>(Character->GetController()) : nullptr;
    if (Warning || bTravelStarted || !CanInspect(Character, Controller) ||
        Controller->IsMoveInputIgnored() || Controller->IsLookInputIgnored()) return false;

    const auto DialogClass = WarningClass.LoadSynchronous();
    if (!DialogClass) return false;
    auto* Dialog = CreateWidget<UCaveEntranceWarningGPT62Astra>(Controller, DialogClass);
    if (Dialog && Destination == ETunaSweeperLevelTravelDestination::TideCave)
        Dialog->SetWarningKeys(TEXT("ui.tide_cave.title"), TEXT("ui.tide_cave.raid"));
    if (!Dialog || !Dialog->HasAuthoredControls() || !Dialog->AddToPlayerScreen(1000) || !Dialog->IsInViewport()) return false;

    Warning = Dialog;
    InspectingCharacter = Character;
    InspectingController = Controller;
    Dialog->OnChoice.BindUObject(this, &ThisClass::HandleChoice);
    Dialog->IsEntranceAvailable.BindUObject(this, &ThisClass::CanContinueInspection);
    Character->CancelActiveGameplayActions();
    Character->GetCharacterMovement()->StopMovementImmediately();
    Character->ConsumeMovementInputVector();
    Controller->StopMovement();
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(Dialog->TakeWidget());
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Controller->SetInputMode(InputMode);
    Controller->SetShowMouseCursor(true);
    Dialog->FocusCancel();
    return true;
}

void ACaveEntrance::HandleChoice(bool bEnter)
{
    if (!Warning) return;
    ATunaSweeperTopDownCharacter* Character = InspectingCharacter.Get();
    const bool bTravel = bEnter && !bTravelStarted && CanContinueInspection();
    Warning = nullptr;
    if (auto* Controller = InspectingController.Get())
    {
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        if (ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer(); LocalPlayer && FSlateApplication::IsInitialized())
        {
            if (auto User = LocalPlayer->GetSlateUser())
                FSlateApplication::Get().SetUserFocusToGameViewport(User->GetUserIndex());
        }
        Controller->RestoreInputModeAfterTransientModal();
    }
    InspectingController.Reset();
    InspectingCharacter.Reset();
    if (bTravel)
    {
        bTravelStarted = true;
        if (!Super::TravelToTargetLevel(Character)) bTravelStarted = false;
    }
}

void ACaveEntrance::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Dialog = Warning.Get())
    {
        HandleChoice(false);
        Dialog->Cancel();
    }
    Super::EndPlay(Reason);
}
