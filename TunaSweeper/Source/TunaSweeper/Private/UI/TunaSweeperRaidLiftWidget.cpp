#include "UI/TunaSweeperRaidLiftWidget.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputCoreTypes.h"
#include "Interaction/TunaSweeperRaidLiftActor.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"

void UTunaSweeperRaidLiftWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);
    ForestButton->OnClicked.AddDynamic(this, &ThisClass::Forest);
    VillageWestButton->OnClicked.AddDynamic(this, &ThisClass::VillageWest);
    VillageEastButton->OnClicked.AddDynamic(this, &ThisClass::VillageEast);
    PlainsButton->OnClicked.AddDynamic(this, &ThisClass::Plains);
    CancelButton->OnClicked.AddDynamic(this, &ThisClass::Cancel);
}

void UTunaSweeperRaidLiftWidget::NativePreConstruct()
{
    Super::NativePreConstruct();
    if (!TitleLabel) return;

    const auto Label = [Game = GetGameInstance<UTunaSweeperGameInstance>()](FName Key)
    {
        if (Game) return Game->ResolveLocalizedText(Key, FText::GetEmpty());
        FText Value;
#if WITH_EDITOR
        GetDefault<UTunaSweeperTextSubsystem>()->TryGetTextByKey(Key, ETunaSweeperItemTextLanguage::Korean, Value);
#endif
        return Value;
    };
    TitleLabel->SetText(Label(TEXT("ui.lift.title")));
    ForestLabel->SetText(Label(TEXT("ui.lift.forest")));
    VillageWestLabel->SetText(Label(TEXT("ui.lift.village_west")));
    VillageEastLabel->SetText(Label(TEXT("ui.lift.village_east")));
    PlainsLabel->SetText(Label(TEXT("ui.lift.plains")));
    EmptyLabel->SetText(Label(TEXT("codex.empty")));
    CancelLabel->SetText(Label(TEXT("ui.lift.cancel")));
}

void UTunaSweeperRaidLiftWidget::InitializeLift(ATunaSweeperRaidLiftActor* InLift)
{
    Lift = InLift;
    using EArrival = ETunaSweeperRaidArrivalGroup;
    UButton* FirstDestination = nullptr;
    const auto Configure = [InLift, &FirstDestination](EArrival Group, UButton* Button, UImage* Image)
    {
        const bool bVisited = InLift && InLift->HasVisitedDestination(Group);
        Button->SetVisibility(bVisited ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!bVisited) return;
        if (!FirstDestination) FirstDestination = Button;
        // The asset array uses arrival-group order, independent of the visual west/east order.
        if (auto* Texture = InLift->GetDestinationImage(static_cast<int32>(Group) - 1))
            Image->SetBrushFromTexture(Texture);
    };
    Configure(EArrival::Forest, ForestButton, ForestImage);
    Configure(EArrival::VillageWest, VillageWestButton, VillageWestImage);
    Configure(EArrival::VillageEast, VillageEastButton, VillageEastImage);
    Configure(EArrival::Plains, PlainsButton, PlainsImage);
    EmptyLabel->SetVisibility(FirstDestination ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    SetDesiredFocusWidget(FirstDestination ? FirstDestination : CancelButton.Get());
}

void UTunaSweeperRaidLiftWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!Lift.IsValid()) return;
    if (!Lift->IsPawnOnPlatform(GetOwningPlayerPawn()))
    {
        Cancel();
        return;
    }

    UButton* Buttons[] = {ForestButton, VillageWestButton, VillageEastButton, PlainsButton, CancelButton};
    UButton* Highlight = nullptr;
    for (UButton* Button : Buttons)
    {
        if (Button->IsHovered())
        {
            Highlight = Button;
            break;
        }
        if (Button->HasKeyboardFocus()) Highlight = Button;
    }
    for (UButton* Button : Buttons)
    {
        if (Button->GetVisibility() == ESlateVisibility::Collapsed) continue;
        const float Target = Button->IsPressed() ? .98f : (Button == Highlight ? 1.035f : 1.f);
        const float Scale = Button->GetRenderTransform().Scale.X;
        if (Scale != Target)
            Button->SetRenderScale(FVector2D(FMath::FInterpTo(Scale, Target, DeltaTime, 18.f)));
    }
}

FReply UTunaSweeperRaidLiftWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right)
    {
        Cancel();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UTunaSweeperRaidLiftWidget::Forest() { if (Lift.IsValid()) Lift->SelectArrival(ETunaSweeperRaidArrivalGroup::Forest); }
void UTunaSweeperRaidLiftWidget::VillageEast() { if (Lift.IsValid()) Lift->SelectArrival(ETunaSweeperRaidArrivalGroup::VillageEast); }
void UTunaSweeperRaidLiftWidget::VillageWest() { if (Lift.IsValid()) Lift->SelectArrival(ETunaSweeperRaidArrivalGroup::VillageWest); }
void UTunaSweeperRaidLiftWidget::Plains() { if (Lift.IsValid()) Lift->SelectArrival(ETunaSweeperRaidArrivalGroup::Plains); }
void UTunaSweeperRaidLiftWidget::Cancel() { if (Lift.IsValid()) Lift->ClosePicker(); }
