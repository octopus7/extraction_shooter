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

void UTunaSweeperRaidLiftWidget::SetDepartureProgress(ETunaSweeperRaidArrivalGroup Group, float Alpha)
{
    // Match the arrival array, not the visual order of the village cards.
    UButton* Cards[] = {ForestButton, VillageEastButton, VillageWestButton, PlainsButton};
    static_assert(UE_ARRAY_COUNT(Cards) == UE_ARRAY_COUNT(DepartureStartScales));
    const int32 Selected = static_cast<int32>(Group) - 1;
    if (Selected < 0 || Selected >= UE_ARRAY_COUNT(Cards)) return;

    const float T = FMath::Clamp(Alpha, 0.f, 1.f);
    const float Press = FMath::SmoothStep(0.f, .2f, T);
    const float Shade = FMath::Lerp(1.f, .58f, FMath::SmoothStep(0.f, .75f, T));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cards); ++Index)
    {
        UButton* Card = Cards[Index];
        if (Card->GetVisibility() == ESlateVisibility::Collapsed) continue;
        if (!bDeparting) DepartureStartScales[Index] = Card->GetRenderTransform().Scale.X;
        const float Start = DepartureStartScales[Index];
        if (Index != Selected)
        {
            Card->SetRenderScale(FVector2D(FMath::Lerp(Start, 1.f, Press)));
            Card->SetColorAndOpacity(FLinearColor(Shade, Shade, Shade, 1.f));
            continue;
        }

        // Start at the actual hover/press size. The peak stays inside the gap between cards.
        const float Scale = T < .2f ? FMath::Lerp(Start, .94f, Press)
            : T < .5f ? FMath::Lerp(.94f, 1.06f, FMath::SmoothStep(.2f, .5f, T))
            : T < .74f ? FMath::Lerp(1.06f, .984f, FMath::SmoothStep(.5f, .74f, T))
            : FMath::Lerp(.984f, 1.f, FMath::SmoothStep(.74f, 1.f, T));
        Card->SetRenderScale(FVector2D(Scale));
    }
    bDeparting = true;
}

void UTunaSweeperRaidLiftWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!Lift.IsValid() || bDeparting) return;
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
