#pragma once

// Model gpt-6.3-astra, reasoning effort max. The complete layout lives in WBP_FloorClock_GPT63Astra.
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FloorClockGPT63Astra.generated.h"

class UButton;
class UImage;
class USlider;
class UTextBlock;

UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API UFloorClockGPT63Astra : public UUserWidget
{
	GENERATED_BODY()
public:
	static int32 WaitMinutes(int32 From, int32 To) { return (To - From + 1440) % 1440; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	friend class FFloorClockInteractionTest;
	int32 Current = 720;
	int32 Target = 780;
	FText Label(FName Key) const;
	FText FormatTime(int32 Minutes) const;
	void SelectTime(int32 Minute);
	UFUNCTION() void OnSlider(float Value);
	UFUNCTION() void OnEarlier();
	UFUNCTION() void OnLater();
	UFUNCTION() void OnMorning();
	UFUNCTION() void OnNoon();
	UFUNCTION() void OnSunset();
	UFUNCTION() void OnNight();
	UFUNCTION() void OnConfirm();
	UFUNCTION() void OnCancel();

	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ClockTitle;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NowLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NowTime;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> TargetLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> TargetTime;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> TimePeriod;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Tomorrow;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Duration;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ConfirmLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CancelLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> MorningLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NoonLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> SunsetLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NightLabel;

	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Earlier;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Later;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Confirm;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Cancel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Morning;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Noon;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Sunset;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Night;

	UPROPERTY(meta=(BindWidget)) TObjectPtr<USlider> TimeSlider;

	UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> HourHand;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> MinuteHand;
};
