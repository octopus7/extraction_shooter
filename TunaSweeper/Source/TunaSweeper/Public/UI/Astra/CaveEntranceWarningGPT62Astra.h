#pragma once

// Authored by gpt-6.2-astra with xhigh reasoning effort.
#include "Blueprint/UserWidget.h"
#include "CaveEntranceWarningGPT62Astra.generated.h"

class UButton;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FCaveEntranceChoice, bool);
DECLARE_DELEGATE_RetVal(bool, FCaveEntranceAvailable);

UCLASS(Abstract)
class TUNASWEEPER_API UCaveEntranceWarningGPT62Astra : public UUserWidget
{
    GENERATED_BODY()

public:
    FCaveEntranceChoice OnChoice;
    FCaveEntranceAvailable IsEntranceAvailable;
    bool HasAuthoredControls() const;
    void SetWarningKeys(FName Title, FName Body) { TitleKey = Title; BodyKey = Body; }
    void FocusCancel();
    UFUNCTION() void Cancel();

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
    friend class FCaveEntranceWarningTest;
    UFUNCTION() void Confirm();
    void Resolve(bool bEnter);
    bool bResolved = false;
    FName TitleKey = TEXT("ui.cave_entrance.warning_title");
    FName BodyKey = TEXT("ui.cave_entrance.warning_body");

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BodyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CancelButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CancelText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ConfirmText;
};
