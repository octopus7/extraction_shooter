#pragma once

#include "Blueprint/UserWidget.h"
#include "TutorialChoiceGPT62Astra.generated.h"

class UBorder;
class UButton;
class USizeBox;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE_OneParam(FTutorialAnswer, bool);

// Authored by gpt-6.2-astra with max reasoning effort.
UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API UTutorialChoiceGPT62Astra : public UUserWidget
{
	GENERATED_BODY()

public:
	explicit UTutorialChoiceGPT62Astra(const FObjectInitializer& ObjectInitializer);
	virtual void RemoveFromParent() override;
	FTutorialAnswer OnAnswer;
	FSimpleMulticastDelegate OnDismissed;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event, const FNavigationReply& DefaultReply) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> ChoicePanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PromptText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> YesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> YesText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> YesHighlight;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> NoHighlight;

	UFUNCTION() void HighlightYes();
	UFUNCTION() void HighlightNo();
	UFUNCTION() void AnswerYes();
	UFUNCTION() void AnswerNo();
	void SetSelection(bool bYes);
	void Answer(bool bYes);

	bool bYesSelected = true;
	bool bAnswered = false;
};
