// Authored by gpt-6.2-astra with xhigh reasoning effort.
#include "UI/Astra/CaveEntranceWarningGPT62Astra.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputCoreTypes.h"
#include "UI/TunaSweeperUIFont.h"

bool UCaveEntranceWarningGPT62Astra::HasAuthoredControls() const
{
    return TitleText && BodyText && CancelButton && CancelText && ConfirmButton && ConfirmText;
}

void UCaveEntranceWarningGPT62Astra::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (!HasAuthoredControls()) return;
    SetIsFocusable(true);
    SetDesiredFocusWidget(CancelButton);
    CancelButton->OnClicked.AddDynamic(this, &ThisClass::Cancel);
    ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::Confirm);
}

void UCaveEntranceWarningGPT62Astra::NativeConstruct()
{
    Super::NativeConstruct();
    const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
    if (!Game || !HasAuthoredControls()) return;
    TitleText->SetText(Game->ResolveLocalizedText(TEXT("ui.cave_entrance.warning_title"), FText::GetEmpty()));
    BodyText->SetText(Game->ResolveLocalizedText(TEXT("ui.cave_entrance.warning_body"), FText::GetEmpty()));
    ConfirmText->SetText(Game->ResolveLocalizedText(TEXT("ui.cave_entrance.confirm"), FText::GetEmpty()));
    CancelText->SetText(Game->ResolveLocalizedText(TEXT("ui.common.cancel"), FText::GetEmpty()));
    TunaSweeperUIFont::ApplyFontToWidgetTree(this);
}

void UCaveEntranceWarningGPT62Astra::FocusCancel()
{
    CancelButton->SetUserFocus(GetOwningPlayer());
}

void UCaveEntranceWarningGPT62Astra::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (!bResolved && (!IsEntranceAvailable.IsBound() || !IsEntranceAvailable.Execute())) Cancel();
}

FReply UCaveEntranceWarningGPT62Astra::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right)
    {
        Cancel();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UCaveEntranceWarningGPT62Astra::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
    // Clicking the backdrop keeps the keyboard focus inside the dialog.
    return FReply::Handled();
}

void UCaveEntranceWarningGPT62Astra::Confirm()
{
    Resolve(IsEntranceAvailable.IsBound() && IsEntranceAvailable.Execute());
}

void UCaveEntranceWarningGPT62Astra::Cancel()
{
    Resolve(false);
}

void UCaveEntranceWarningGPT62Astra::Resolve(bool bEnter)
{
    if (bResolved) return;
    bResolved = true;
    RemoveFromParent();
    OnChoice.ExecuteIfBound(bEnter);
}

void UCaveEntranceWarningGPT62Astra::NativeDestruct()
{
    if (!bResolved)
    {
        bResolved = true;
        OnChoice.ExecuteIfBound(false);
    }
    Super::NativeDestruct();
}
