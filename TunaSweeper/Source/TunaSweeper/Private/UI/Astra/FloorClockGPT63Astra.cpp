// Model gpt-6.3-astra, reasoning effort max.
#include "UI/Astra/FloorClockGPT63Astra.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"

void UFloorClockGPT63Astra::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	Earlier->OnClicked.AddDynamic(this, &ThisClass::OnEarlier);
	Later->OnClicked.AddDynamic(this, &ThisClass::OnLater);
	Confirm->OnClicked.AddDynamic(this, &ThisClass::OnConfirm);
	Cancel->OnClicked.AddDynamic(this, &ThisClass::OnCancel);
	Morning->OnClicked.AddDynamic(this, &ThisClass::OnMorning);
	Noon->OnClicked.AddDynamic(this, &ThisClass::OnNoon);
	Sunset->OnClicked.AddDynamic(this, &ThisClass::OnSunset);
	Night->OnClicked.AddDynamic(this, &ThisClass::OnNight);
	TimeSlider->OnValueChanged.AddDynamic(this, &ThisClass::OnSlider);
}

FText UFloorClockGPT63Astra::Label(FName Key) const
{
	if (const auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
		return Game->ResolveLocalizedText(Key, FText::GetEmpty());
	FText Value;
#if WITH_EDITOR
	GetDefault<UTunaSweeperTextSubsystem>()->TryGetTextByKey(Key, ETunaSweeperItemTextLanguage::Korean, Value);
#endif
	return Value;
}

FText UFloorClockGPT63Astra::FormatTime(int32 Minutes) const
{
	FNumberFormattingOptions Digits;
	Digits.MinimumIntegralDigits = 2;
	Digits.UseGrouping = false;
	FFormatNamedArguments Args;
	Args.Add(TEXT("Hour"), FText::AsNumber(Minutes / 60, &Digits));
	Args.Add(TEXT("Minute"), FText::AsNumber(Minutes % 60, &Digits));
	return FText::Format(Label(TEXT("ui.floor_clock.time")), Args);
}

void UFloorClockGPT63Astra::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (!ClockTitle) return;
	ClockTitle->SetText(Label(TEXT("ui.floor_clock.title")));
	NowLabel->SetText(Label(TEXT("ui.floor_clock.now")));
	TargetLabel->SetText(Label(TEXT("ui.floor_clock.target")));
	Tomorrow->SetText(Label(TEXT("ui.floor_clock.tomorrow")));
	ConfirmLabel->SetText(Label(TEXT("ui.floor_clock.confirm")));
	CancelLabel->SetText(Label(TEXT("ui.common.cancel")));
	MorningLabel->SetText(Label(TEXT("ui.floor_clock.morning")));
	NoonLabel->SetText(Label(TEXT("ui.floor_clock.noon")));
	SunsetLabel->SetText(Label(TEXT("ui.floor_clock.sunset")));
	NightLabel->SetText(Label(TEXT("ui.floor_clock.night")));
	const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	Current = Game ? FMath::FloorToInt(Game->GetDayMinutes()) : 610;
	NowTime->SetText(FormatTime(Current));
	SelectTime((Current / 15 + 4) * 15);
}

void UFloorClockGPT63Astra::SelectTime(int32 Minute)
{
	Target = (Minute + 1440) % 1440;
	const int32 Delta = WaitMinutes(Current, Target);
	Confirm->SetIsEnabled(Delta > 0);
	TimeSlider->SetValue(Target / 1425.f);
	TargetTime->SetText(FormatTime(Target));
	Tomorrow->SetVisibility(Target < Current ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	MinuteHand->SetRenderTransformAngle((Target % 60) * 6.f);
	HourHand->SetRenderTransformAngle((Target % 720) * .5f);
	const FName Period = Target < 300 || Target >= 1260 ? TEXT("ui.floor_clock.night")
		: Target < 420 ? TEXT("ui.floor_clock.dawn") : Target < 660 ? TEXT("ui.floor_clock.morning")
		: Target < 840 ? TEXT("ui.floor_clock.noon") : Target < 1020 ? TEXT("ui.floor_clock.afternoon")
		: Target < 1140 ? TEXT("ui.floor_clock.sunset") : TEXT("ui.floor_clock.dusk");
	TimePeriod->SetText(Label(Period));
	FFormatNamedArguments Args;
	Args.Add(TEXT("Hours"), Delta / 60);
	Args.Add(TEXT("Minutes"), Delta % 60);
	Duration->SetText(FText::Format(Label(TEXT("ui.floor_clock.duration")), Args));
}

void UFloorClockGPT63Astra::OnSlider(float Value) { SelectTime(FMath::RoundToInt(Value * 95) * 15); }
void UFloorClockGPT63Astra::OnEarlier() { SelectTime(Target - 15); }
void UFloorClockGPT63Astra::OnLater() { SelectTime(Target + 15); }
void UFloorClockGPT63Astra::OnMorning() { SelectTime(480); }
void UFloorClockGPT63Astra::OnNoon() { SelectTime(720); }
void UFloorClockGPT63Astra::OnSunset() { SelectTime(1080); }
void UFloorClockGPT63Astra::OnNight() { SelectTime(1320); }

void UFloorClockGPT63Astra::OnConfirm()
{
	if (Target == Current) return;
	auto* PC = GetOwningPlayer<ATunaSweeperPlayerController>();
	if (PC && !PC->ConfirmFloorClock(Target) && IsInViewport())
		Duration->SetText(Label(TEXT("ui.floor_clock.failed")));
}

void UFloorClockGPT63Astra::OnCancel()
{
	if (auto* PC = GetOwningPlayer<ATunaSweeperPlayerController>()) PC->CloseFloorClock();
}

FReply UFloorClockGPT63Astra::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left) OnEarlier();
	else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right) OnLater();
	else if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up) SelectTime(Target + 60);
	else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down) SelectTime(Target - 60);
	else if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right) OnCancel();
	else if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) { if (!Event.IsRepeat()) OnConfirm(); }
	else return Super::NativeOnPreviewKeyDown(Geometry, Event);
	return FReply::Handled();
}
