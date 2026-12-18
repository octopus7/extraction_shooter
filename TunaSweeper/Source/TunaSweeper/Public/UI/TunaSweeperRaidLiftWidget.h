#pragma once

// Model gpt-6.3-astra, reasoning effort max. Layout authored in WBP_RaidLift_GPT63Astra.
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TunaSweeperRaidLiftWidget.generated.h"

class ATunaSweeperRaidLiftActor;
class UButton;
class UImage;
class UTextBlock;
enum class ETunaSweeperRaidArrivalGroup : uint8;

UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API UTunaSweeperRaidLiftWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void InitializeLift(ATunaSweeperRaidLiftActor* InLift);
    void SetDepartureProgress(ETunaSweeperRaidArrivalGroup Group, float Alpha);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TWeakObjectPtr<ATunaSweeperRaidLiftActor> Lift;
    bool bDeparting = false;
    float DepartureStartScales[4] = {};

    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> TitleLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> EmptyLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CancelLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> CancelButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> ForestButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> VillageWestButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> VillageEastButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> PlainsButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> ForestImage;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> VillageWestImage;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> VillageEastImage;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> PlainsImage;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ForestLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> VillageWestLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> VillageEastLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PlainsLabel;

    UFUNCTION() void Forest();
    UFUNCTION() void VillageEast();
    UFUNCTION() void VillageWest();
    UFUNCTION() void Plains();
    UFUNCTION() void Cancel();
};
