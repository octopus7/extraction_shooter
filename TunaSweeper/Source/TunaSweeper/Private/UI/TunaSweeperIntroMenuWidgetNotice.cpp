#include "UI/TunaSweeperIntroMenuWidget.h"

#include "Dom/JsonObject.h"
#include "Components/Button.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonSerializer.h"

void UTunaSweeperIntroMenuWidget::CancelInternalNotice()
{
	if (NoticeRequest)
	{
		NoticeRequest->OnProcessRequestComplete().Unbind();
		NoticeRequest->CancelRequest();
		NoticeRequest.Reset();
	}
}

void UTunaSweeperIntroMenuWidget::OpenInternalNotice()
{
	if (bPauseSettingsMode || bDifficultyAdjustmentMode || !MainMenuPanel ||
		MainMenuPanel->GetVisibility() != ESlateVisibility::Visible) return;
	FPlatformProcess::LaunchURL(TEXT("https://tuna-sweeper-qa.pages.dev/"), nullptr, nullptr);
}

void UTunaSweeperIntroMenuWidget::RequestInternalNotice()
{
	CancelInternalNotice();
	if (auto* Link = Cast<UButton>(FindIntroWidget(TEXT("InternalNoticeLink"))))
		Link->OnClicked.AddUniqueDynamic(this, &UTunaSweeperIntroMenuWidget::OpenInternalNotice);
	if (!InternalTestNotice || bPauseSettingsMode || bDifficultyAdjustmentMode ||
		!GetWorld() || !GetWorld()->IsGameWorld()) return;

	// The packaged Korean strings stay visible until a valid notice arrives.
	// This optional request never changes the separate launch version check.
	NoticeRequest = FHttpModule::Get().CreateRequest();
	NoticeRequest->SetURL(TEXT("https://tuna-sweeper-qa.pages.dev/notice.json"));
	NoticeRequest->SetVerb(TEXT("GET"));
	NoticeRequest->SetHeader(TEXT("Cache-Control"), TEXT("no-cache"));
	NoticeRequest->SetTimeout(5.f);
	NoticeRequest->OnProcessRequestComplete().BindWeakLambda(this,
		[this](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
		{
			if (Request != NoticeRequest) return;
			NoticeRequest.Reset();
			if (bSucceeded && Response && Response->GetResponseCode() == 200 &&
				Response->GetContent().Num() <= 4096)
			{
				ApplyInternalNotice(Response->GetContentAsString());
			}
		});
	if (!NoticeRequest->ProcessRequest()) NoticeRequest.Reset();
}

bool UTunaSweeperIntroMenuWidget::ApplyInternalNotice(const FString& Json)
{
	TSharedPtr<FJsonObject> Object;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object) return false;

	FString Title, First, Second, Highlight;
	const TArray<TSharedPtr<FJsonValue>>* Lines = nullptr;
	if (!Object->TryGetStringField(TEXT("title"), Title) ||
		!Object->TryGetArrayField(TEXT("lines"), Lines) || Lines->Num() != 2 ||
		!(*Lines)[0]->TryGetString(First) || !(*Lines)[1]->TryGetString(Second)) return false;
	auto Fits = [](FString& Line, int32 Limit)
	{
		Line.TrimStartAndEndInline();
		return !Line.IsEmpty() && Line.Len() <= Limit && !Line.Contains(TEXT("\n")) && !Line.Contains(TEXT("\r"));
	};
	if (!Fits(Title, 20) || !Fits(First, 26) || !Fits(Second, 48)) return false;
	Object->TryGetStringField(TEXT("highlight"), Highlight);
	FString Before, After;
	if (Highlight.IsEmpty() || !Second.Split(Highlight, &Before, &After, ESearchCase::CaseSensitive))
	{
		Before = Second;
		Highlight.Reset();
	}
	SetNamedText(TEXT("NoticeHeading"), FText::AsCultureInvariant(Title));
	SetNamedText(TEXT("NoticeSchedule"), FText::AsCultureInvariant(First));
	SetNamedText(TEXT("NoticeTestPrompt"), FText::AsCultureInvariant(Before.TrimEnd()));
	SetNamedText(TEXT("NoticeBetaBranch"), FText::AsCultureInvariant(Highlight));
	SetNamedText(TEXT("NoticeEnable"), FText::AsCultureInvariant(After.TrimStart()));
	return true;
}
