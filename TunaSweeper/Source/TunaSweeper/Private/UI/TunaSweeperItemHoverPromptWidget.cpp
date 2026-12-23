#include "UI/TunaSweeperItemHoverPromptWidget.h"
#include "Weapon/TunaSweeperTopAttackRocket.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Styling/SlateBrush.h"
#include "UI/TunaSweeperCurrencyDisplayWidget.h"
#include "UI/TunaSweeperUIFont.h"
#include "UI/TunaSweeperUiText.h"
#include "Widgets/SWidget.h"

namespace TunaSweeperItemHoverPrompt
{
	constexpr float PromptOffsetX = 16.0f;
	constexpr float PromptOffsetY = 16.0f;
	constexpr float InfoBoxWidth = 300.0f;
	constexpr float ActionBoxWidth = 200.0f;
	constexpr float PromptGap = 6.0f;
	constexpr float PromptWidth = InfoBoxWidth + ActionBoxWidth + PromptGap;
	constexpr float MinPromptHeight = 124.0f;
	constexpr float ItemInfoHorizontalPadding = 32.0f;
	constexpr float DescriptionWrapWidth = InfoBoxWidth - ItemInfoHorizontalPadding;

	using TunaSweeperUiText::ResolveUiText;

	FSlateBrush MakeRoundedBoxBrush(
		const FVector2D& ImageSize,
		const FLinearColor& FillColor,
		const FLinearColor& OutlineColor,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FillColor);
		Brush.SetImageSize(ImageSize);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(6.0f, FSlateColor(OutlineColor), OutlineWidth);
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	void ConfigureTextBlock(UTextBlock* TextBlock, const FText& Text, const FLinearColor& Color, int32 FontSize)
	{
		if (!TextBlock)
		{
			return;
		}

		TunaSweeperUIFont::ApplyFont(TextBlock, FontSize);
		TextBlock->SetText(Text);
		TextBlock->SetColorAndOpacity(FSlateColor(Color));
		TextBlock->SetJustification(ETextJustify::Left);
	}

	void AddTextLine(UVerticalBox* Stack, UTextBlock* TextBlock, float BottomPadding)
	{
		if (!Stack || !TextBlock)
		{
			return;
		}

		UVerticalBoxSlot* LineSlot = Stack->AddChildToVerticalBox(TextBlock);
		if (LineSlot)
		{
			LineSlot->SetHorizontalAlignment(HAlign_Fill);
			LineSlot->SetVerticalAlignment(VAlign_Top);
			LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		}
	}

	USizeBox* BuildKeyBox(UWidgetTree* WidgetTree, const TCHAR* Prefix, const FText& KeyText, UTextBlock*& OutKeyText)
	{
		USizeBox* KeySizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(FString::Printf(TEXT("%sKeySizeBox"), Prefix)));
		UBorder* KeyOuterBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(FString::Printf(TEXT("%sKeyOuterBorder"), Prefix)));
		UBorder* KeyInnerBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(FString::Printf(TEXT("%sKeyInnerBorder"), Prefix)));
		OutKeyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(FString::Printf(TEXT("%sKeyText"), Prefix)));

		if (!KeySizeBox || !KeyOuterBorder || !KeyInnerBorder || !OutKeyText)
		{
			return nullptr;
		}

		KeySizeBox->SetWidthOverride(46.0f);
		KeySizeBox->SetHeightOverride(28.0f);
		KeyOuterBorder->SetPadding(FMargin(3.0f, 2.0f));
		KeyOuterBorder->SetBrush(MakeRoundedBoxBrush(
			FVector2D(46.0f, 28.0f),
			FLinearColor(0.36f, 0.39f, 0.42f, 0.96f),
			FLinearColor::Transparent,
			0.0f));
		KeyInnerBorder->SetPadding(FMargin(0.0f));
		KeyInnerBorder->SetHorizontalAlignment(HAlign_Center);
		KeyInnerBorder->SetVerticalAlignment(VAlign_Center);
		KeyInnerBorder->SetBrush(MakeRoundedBoxBrush(
			FVector2D(38.0f, 22.0f),
			FLinearColor(0.94f, 0.95f, 0.96f, 1.0f),
			FLinearColor::Transparent,
			0.0f));
		ConfigureTextBlock(OutKeyText, KeyText, FLinearColor(0.02f, 0.025f, 0.03f, 1.0f), 14);
		OutKeyText->SetJustification(ETextJustify::Center);
		KeyInnerBorder->SetContent(OutKeyText);
		KeyOuterBorder->SetContent(KeyInnerBorder);
		KeySizeBox->SetContent(KeyOuterBorder);
		return KeySizeBox;
	}

	UHorizontalBox* AddActionRow(
		UWidgetTree* WidgetTree,
		UVerticalBox* Stack,
		const TCHAR* Prefix,
		const FText& KeyText,
		const FText& ActionText,
		UTextBlock*& OutKeyText,
		UTextBlock*& OutActionText)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(FString::Printf(TEXT("%sActionRow"), Prefix)));
		USizeBox* KeyBox = BuildKeyBox(WidgetTree, Prefix, KeyText, OutKeyText);
		OutActionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(FString::Printf(TEXT("%sActionText"), Prefix)));
		if (!Row || !KeyBox || !OutActionText)
		{
			return nullptr;
		}

		ConfigureTextBlock(OutActionText, ActionText, FLinearColor(0.94f, 0.96f, 0.98f, 1.0f), 14);

		UHorizontalBoxSlot* KeySlot = Row->AddChildToHorizontalBox(KeyBox);
		if (KeySlot)
		{
			KeySlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			KeySlot->SetVerticalAlignment(VAlign_Center);
			KeySlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		UHorizontalBoxSlot* ActionSlot = Row->AddChildToHorizontalBox(OutActionText);
		if (ActionSlot)
		{
			ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ActionSlot->SetVerticalAlignment(VAlign_Center);
		}

		UVerticalBoxSlot* RowSlot = Stack->AddChildToVerticalBox(Row);
		if (RowSlot)
		{
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
			RowSlot->SetVerticalAlignment(VAlign_Top);
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}

		return Row;
	}
}

void UTunaSweeperItemHoverPromptWidget::SetItemTileData(const FTunaSweeperItemStackTileData& InTileData)
{
	CachedTileData = InTileData;
	ApplyTileData();
}

void UTunaSweeperItemHoverPromptWidget::SetPromptViewportPosition(const FVector2D& ViewportPosition)
{
	FVector2D PromptPosition =
		ViewportPosition + FVector2D(TunaSweeperItemHoverPrompt::PromptOffsetX, TunaSweeperItemHoverPrompt::PromptOffsetY);

	if (UWorld* World = GetWorld())
	{
		FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(World);
		const float ViewportScale = UWidgetLayoutLibrary::GetViewportScale(World);
		if (!FMath::IsNearlyZero(ViewportScale))
		{
			ViewportSize /= ViewportScale;
		}

		const float MaxPositionX = FMath::Max(0.0f, ViewportSize.X - TunaSweeperItemHoverPrompt::PromptWidth);
		PromptPosition.X = FMath::Clamp(PromptPosition.X, 0.0f, MaxPositionX);
	}

	SetPositionInViewport(PromptPosition, false);
}

TSharedRef<SWidget> UTunaSweeperItemHoverPromptWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildNativeWidgetTree();
	}

	CacheNamedWidgets();
	TSharedRef<SWidget> RebuiltWidget = Super::RebuildWidget();
	ApplyTileData();
	return RebuiltWidget;
}

void UTunaSweeperItemHoverPromptWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	CacheNamedWidgets();
	ApplyTileData();
}

void UTunaSweeperItemHoverPromptWidget::BuildNativeWidgetTree()
{
	if (!WidgetTree)
	{
		return;
	}

	UHorizontalBox* PromptRootRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PromptRootRow"));
	RootSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RootSizeBox"));
	USizeBox* InfoSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InfoSizeBox"));
	ItemInfoBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ItemInfoBackground"));
	UVerticalBox* ItemInfoStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ItemInfoStack"));
	USizeBox* ActionSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ActionSizeBox"));
	ActionHintsBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActionHintsBackground"));
	UVerticalBox* ActionHintsStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ActionHintsStack"));
	ItemNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemNameText"));
	ItemWeightText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemWeightText"));
	ItemDescriptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemDescriptionText"));
	UHorizontalBox* ItemPriceRowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ItemPriceRow"));
	USizeBox* ItemPriceCoinSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ItemPriceCoinSizeBox"));
	ItemPriceCoinImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ItemPriceCoinImage"));
	ItemPriceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ItemPriceText"));

	if (!RootSizeBox || !PromptRootRow || !InfoSizeBox || !ItemInfoBackground || !ItemInfoStack ||
		!ActionSizeBox || !ActionHintsBackground || !ActionHintsStack ||
		!ItemNameText || !ItemWeightText || !ItemDescriptionText ||
		!ItemPriceRowBox || !ItemPriceCoinSizeBox || !ItemPriceCoinImage || !ItemPriceText)
	{
		return;
	}
	ItemPriceRow = ItemPriceRowBox;

	WidgetTree->RootWidget = RootSizeBox;
	RootSizeBox->SetWidthOverride(TunaSweeperItemHoverPrompt::PromptWidth);
	RootSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	RootSizeBox->SetContent(PromptRootRow);

	InfoSizeBox->SetWidthOverride(TunaSweeperItemHoverPrompt::InfoBoxWidth);
	InfoSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	InfoSizeBox->SetContent(ItemInfoBackground);
	ItemInfoBackground->SetPadding(FMargin(16.0f, 10.0f));
	ItemInfoBackground->SetBrush(TunaSweeperItemHoverPrompt::MakeRoundedBoxBrush(
		FVector2D(TunaSweeperItemHoverPrompt::InfoBoxWidth, TunaSweeperItemHoverPrompt::MinPromptHeight),
		FLinearColor(0.0f, 0.0f, 0.0f, 0.82f),
		FLinearColor(0.10f, 0.12f, 0.14f, 0.72f),
		1.0f));
	ItemInfoBackground->SetContent(ItemInfoStack);

	TunaSweeperItemHoverPrompt::ConfigureTextBlock(ItemNameText, FText::GetEmpty(), FLinearColor::White, 18);
	TunaSweeperItemHoverPrompt::ConfigureTextBlock(ItemWeightText, FText::GetEmpty(), FLinearColor(0.92f, 0.94f, 0.96f, 1.0f), 16);
	TunaSweeperItemHoverPrompt::ConfigureTextBlock(ItemDescriptionText, FText::GetEmpty(), FLinearColor(0.88f, 0.90f, 0.92f, 1.0f), 15);
	TunaSweeperItemHoverPrompt::ConfigureTextBlock(ItemPriceText, FText::GetEmpty(), FLinearColor(0.98f, 0.98f, 0.98f, 1.0f), 17);
	ItemNameText->SetAutoWrapText(false);
	ItemWeightText->SetAutoWrapText(false);
	ItemDescriptionText->SetAutoWrapText(true);
	ItemDescriptionText->SetWrapTextAt(TunaSweeperItemHoverPrompt::DescriptionWrapWidth);
	ItemPriceText->SetAutoWrapText(false);
	TunaSweeperItemHoverPrompt::AddTextLine(ItemInfoStack, ItemNameText, 8.0f);
	TunaSweeperItemHoverPrompt::AddTextLine(ItemInfoStack, ItemWeightText, 8.0f);
	TunaSweeperItemHoverPrompt::AddTextLine(ItemInfoStack, ItemDescriptionText, 8.0f);

	ItemPriceCoinSizeBox->SetWidthOverride(18.0f);
	ItemPriceCoinSizeBox->SetHeightOverride(18.0f);
	ItemPriceCoinSizeBox->SetContent(ItemPriceCoinImage);
	UHorizontalBoxSlot* PriceIconSlot = ItemPriceRowBox->AddChildToHorizontalBox(ItemPriceCoinSizeBox);
	if (PriceIconSlot)
	{
		PriceIconSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		PriceIconSlot->SetVerticalAlignment(VAlign_Center);
	}
	UHorizontalBoxSlot* PriceTextSlot = ItemPriceRowBox->AddChildToHorizontalBox(ItemPriceText);
	if (PriceTextSlot)
	{
		PriceTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PriceTextSlot->SetVerticalAlignment(VAlign_Center);
		PriceTextSlot->SetPadding(FMargin(7.0f, 0.0f, 0.0f, 0.0f));
	}
	UVerticalBoxSlot* PriceRowSlot = ItemInfoStack->AddChildToVerticalBox(ItemPriceRowBox);
	if (PriceRowSlot)
	{
		PriceRowSlot->SetHorizontalAlignment(HAlign_Fill);
		PriceRowSlot->SetVerticalAlignment(VAlign_Top);
	}

	ActionSizeBox->SetWidthOverride(TunaSweeperItemHoverPrompt::ActionBoxWidth);
	ActionSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	ActionSizeBox->SetContent(ActionHintsBackground);
	ActionHintsBackground->SetPadding(FMargin(10.0f, 12.0f));
	ActionHintsBackground->SetBrush(TunaSweeperItemHoverPrompt::MakeRoundedBoxBrush(
		FVector2D(TunaSweeperItemHoverPrompt::ActionBoxWidth, TunaSweeperItemHoverPrompt::MinPromptHeight),
		FLinearColor(0.0f, 0.0f, 0.0f, 0.82f),
		FLinearColor(0.10f, 0.12f, 0.14f, 0.72f),
		1.0f));
	ActionHintsBackground->SetContent(ActionHintsStack);

	UTextBlock* RawTakeKeyText = nullptr;
	UTextBlock* RawTakeActionText = nullptr;
	TunaSweeperItemHoverPrompt::AddActionRow(
		WidgetTree,
		ActionHintsStack,
		TEXT("Take"),
		FText::FromString(TEXT("F")),
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.take"),
			TEXT("\uC90D\uAE30/\uBC30\uCE58")),
		RawTakeKeyText,
		RawTakeActionText);
	TakeKeyText = RawTakeKeyText;
	TakeActionText = RawTakeActionText;

	UTextBlock* RawUseKeyText = nullptr;
	UTextBlock* RawUseActionText = nullptr;
	UseActionRow = TunaSweeperItemHoverPrompt::AddActionRow(
		WidgetTree,
		ActionHintsStack,
		TEXT("Use"),
		FText::FromString(TEXT("U")),
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.use"),
			TEXT("\uC0AC\uC6A9")),
		RawUseKeyText,
		RawUseActionText);
	UseKeyText = RawUseKeyText;
	UseActionText = RawUseActionText;

	UTextBlock* RawSortLockKeyText = nullptr;
	UTextBlock* RawSortLockActionText = nullptr;
	SortLockActionRow = TunaSweeperItemHoverPrompt::AddActionRow(
		WidgetTree,
		ActionHintsStack,
		TEXT("SortLock"),
		FText::FromString(TEXT("L")),
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.sort_lock"),
			TEXT("\uC815\uB82C \uC7A0\uAE08")),
		RawSortLockKeyText,
		RawSortLockActionText);
	SortLockKeyText = RawSortLockKeyText;
	SortLockActionText = RawSortLockActionText;

	UTextBlock* RawDropKeyText = nullptr;
	UTextBlock* RawDropActionText = nullptr;
	DropActionRow = TunaSweeperItemHoverPrompt::AddActionRow(
		WidgetTree,
		ActionHintsStack,
		TEXT("Drop"),
		FText::FromString(TEXT("X")),
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.drop"),
			TEXT("\uBC84\uB9AC\uAE30")),
		RawDropKeyText,
		RawDropActionText);
	DropKeyText = RawDropKeyText;
	DropActionText = RawDropActionText;

	UTextBlock* RawSplitDragKeyText = nullptr;
	UTextBlock* RawSplitDragActionText = nullptr;
	SplitDragActionRow = TunaSweeperItemHoverPrompt::AddActionRow(
		WidgetTree,
		ActionHintsStack,
		TEXT("SplitDrag"),
		FText::FromString(TEXT("Ctrl")),
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.split_drag"),
			TEXT("+ \uB4DC\uB798\uADF8 : \uBD84\uD560")),
		RawSplitDragKeyText,
		RawSplitDragActionText);
	SplitDragKeyText = RawSplitDragKeyText;
	SplitDragActionText = RawSplitDragActionText;

	UHorizontalBoxSlot* InfoSlot = PromptRootRow->AddChildToHorizontalBox(InfoSizeBox);
	if (InfoSlot)
	{
		InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		InfoSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UHorizontalBoxSlot* ActionSlot = PromptRootRow->AddChildToHorizontalBox(ActionSizeBox);
	if (ActionSlot)
	{
		ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		ActionSlot->SetVerticalAlignment(VAlign_Fill);
		ActionSlot->SetPadding(FMargin(TunaSweeperItemHoverPrompt::PromptGap, 0.0f, 0.0f, 0.0f));
	}
}

void UTunaSweeperItemHoverPromptWidget::CacheNamedWidgets()
{
	if (!WidgetTree)
	{
		return;
	}

	if (!RootSizeBox)
	{
		RootSizeBox = Cast<USizeBox>(WidgetTree->FindWidget(FName(TEXT("RootSizeBox"))));
	}
	if (!ItemInfoBackground)
	{
		ItemInfoBackground = Cast<UBorder>(WidgetTree->FindWidget(FName(TEXT("ItemInfoBackground"))));
	}
	if (!ActionHintsBackground)
	{
		ActionHintsBackground = Cast<UBorder>(WidgetTree->FindWidget(FName(TEXT("ActionHintsBackground"))));
	}
	if (!ItemNameText)
	{
		ItemNameText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("ItemNameText"))));
	}
	if (!ItemWeightText)
	{
		ItemWeightText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("ItemWeightText"))));
	}
	if (!ItemDescriptionText)
	{
		ItemDescriptionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("ItemDescriptionText"))));
	}
	if (!VolatileNoticeText && ItemDescriptionText)
	{
		if (UVerticalBox* InfoStack = Cast<UVerticalBox>(ItemDescriptionText->GetParent()))
		{
			VolatileNoticeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VolatileNoticeText"));
			TunaSweeperItemHoverPrompt::ConfigureTextBlock(VolatileNoticeText, FText::GetEmpty(), FLinearColor(1.0f, 0.2f, 0.2f, 1.0f), 15);
			VolatileNoticeText->SetAutoWrapText(true);
			VolatileNoticeText->SetWrapTextAt(TunaSweeperItemHoverPrompt::DescriptionWrapWidth);
			VolatileNoticeText->SetVisibility(ESlateVisibility::Collapsed);
			if (UVerticalBoxSlot* NoticeSlot = Cast<UVerticalBoxSlot>(InfoStack->InsertChildAt(
				InfoStack->GetChildIndex(ItemDescriptionText) + 1, VolatileNoticeText)))
			{
				NoticeSlot->SetHorizontalAlignment(HAlign_Fill);
				NoticeSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
			}
		}
	}
	if (!ItemPriceText)
	{
		ItemPriceText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("ItemPriceText"))));
	}
	if (!ItemPriceRow)
	{
		ItemPriceRow = WidgetTree->FindWidget(FName(TEXT("ItemPriceRow")));
	}
	if (!ItemPriceCoinImage)
	{
		ItemPriceCoinImage = Cast<UImage>(WidgetTree->FindWidget(FName(TEXT("ItemPriceCoinImage"))));
	}
	if (!TakeKeyText)
	{
		TakeKeyText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("TakeKeyText"))));
	}
	if (!TakeActionText)
	{
		TakeActionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("TakeActionText"))));
	}
	if (!DropKeyText)
	{
		DropKeyText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("DropKeyText"))));
	}
	if (!DropActionText)
	{
		DropActionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("DropActionText"))));
	}
	if (!DropActionRow)
	{
		DropActionRow = WidgetTree->FindWidget(FName(TEXT("DropActionRow")));
	}
	if (!UseActionRow)
	{
		UseActionRow = WidgetTree->FindWidget(FName(TEXT("UseActionRow")));
	}
	if (!UseKeyText)
	{
		UseKeyText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("UseKeyText"))));
	}
	if (!UseActionText)
	{
		UseActionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("UseActionText"))));
	}
	if (!SortLockActionRow)
	{
		SortLockActionRow = WidgetTree->FindWidget(FName(TEXT("SortLockActionRow")));
	}
	if (!SortLockKeyText)
	{
		SortLockKeyText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("SortLockKeyText"))));
	}
	if (!SortLockActionText)
	{
		SortLockActionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("SortLockActionText"))));
	}
	if (!SplitDragActionRow)
	{
		SplitDragActionRow = WidgetTree->FindWidget(FName(TEXT("SplitDragActionRow")));
	}
	if (!SplitDragKeyText)
	{
		SplitDragKeyText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("SplitDragKeyText"))));
	}
	if (!SplitDragActionText)
	{
		SplitDragActionText = Cast<UTextBlock>(WidgetTree->FindWidget(FName(TEXT("SplitDragActionText"))));
	}
}

void UTunaSweeperItemHoverPromptWidget::ApplyTileData()
{
	if (VolatileNoticeText)
	{
		const bool bVolatile = !CachedTileData.bIsEmpty && CachedTileData.ItemDefinition.IsVolatile();
		VolatileNoticeText->SetText(bVolatile
			? TunaSweeperUiText::ResolveUiText(GetGameInstance<UTunaSweeperGameInstance>(), TEXT("ui.item_info.volatile_warning"), TEXT(""))
			: FText::GetEmpty());
		VolatileNoticeText->SetVisibility(bVolatile ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (CachedTileData.bIsEmpty)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (ItemNameText)
	{
		ItemNameText->SetText(BuildNameText());
	}
	if (ItemWeightText)
	{
		ItemWeightText->SetText(BuildWeightText());
	}
	if (ItemDescriptionText)
	{
		ItemDescriptionText->SetText(CachedTileData.DescriptionText);
		ItemDescriptionText->SetWrapTextAt(TunaSweeperItemHoverPrompt::DescriptionWrapWidth);
	}
	if (ItemPriceText)
	{
		const FText PriceText = BuildPriceText();
		ItemPriceText->SetText(PriceText);
		if (ItemPriceRow)
		{
			ItemPriceRow->SetVisibility(PriceText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
		if (ItemPriceCoinImage)
		{
			ItemPriceCoinImage->SetBrushFromTexture(UTunaSweeperCurrencyDisplayWidget::LoadCurrencyCoinIconTexture(), true);
			ItemPriceCoinImage->SetBrushTintColor(FSlateColor(FLinearColor::White));
			ItemPriceCoinImage->SetVisibility(
				!PriceText.IsEmpty() && ShouldShowCurrencyIconForPrice()
					? ESlateVisibility::HitTestInvisible
					: ESlateVisibility::Collapsed);
		}
	}
	if (TakeKeyText)
	{
		TakeKeyText->SetText(FText::FromString(TEXT("F")));
	}
	if (TakeActionText)
	{
		const bool bShopItem = CachedTileData.Source == ETunaSweeperItemSlotSource::Shop;
		const bool bWorkbenchRecipe = CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchRecipe;
		const bool bWorkbenchDismantleItem = CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchDismantleItem;
		const bool bWorkbenchBlueprintItem = CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchBlueprintItem;
		FText ActionText = TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.take"),
			TEXT("\uC90D\uAE30/\uBC30\uCE58"));
		if (bShopItem)
		{
			ActionText = TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.buy"),
				TEXT("F\ub85c \uad6c\ub9e4"));
		}
		else if (bWorkbenchRecipe)
		{
			ActionText = TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.craft"),
				TEXT("Craft"));
		}
		else if (bWorkbenchDismantleItem)
		{
			ActionText = TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.assign_dismantle_target"),
				TEXT("\uBD84\uD574 \uC2AC\uB86F \uC9C0\uC815"));
		}
		else if (bWorkbenchBlueprintItem)
		{
			ActionText = TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.assign_blueprint_target"),
				TEXT("\uC124\uACC4\uB3C4 \uC2AC\uB86F \uC9C0\uC815"));
		}
		TakeActionText->SetText(ActionText);
	}
	if (DropKeyText)
	{
		DropKeyText->SetText(FText::FromString(TEXT("X")));
	}
	if (DropActionText)
	{
		DropActionText->SetText(TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.drop"),
			TEXT("\uBC84\uB9AC\uAE30")));
	}
	if (DropActionRow)
	{
		DropActionRow->SetVisibility(
			CachedTileData.Source == ETunaSweeperItemSlotSource::Shop ||
			CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchRecipe ||
			CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchDismantleItem ||
			CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchBlueprintItem
				? ESlateVisibility::Collapsed
				: ESlateVisibility::HitTestInvisible);
	}
	if (SplitDragActionRow)
	{
		SplitDragActionRow->SetVisibility(
			CanSplitDragCachedItem()
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	if (SplitDragKeyText)
	{
		SplitDragKeyText->SetText(FText::FromString(TEXT("Ctrl")));
	}
	if (SplitDragActionText)
	{
		SplitDragActionText->SetText(TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.split_drag"),
			TEXT("+ \uB4DC\uB798\uADF8 : \uBD84\uD560")));
	}
	if (UseActionRow)
	{
		UseActionRow->SetVisibility(
			CachedTileData.Source != ETunaSweeperItemSlotSource::Shop &&
			CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchRecipe &&
			CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchDismantleItem &&
			CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchBlueprintItem &&
			CanUseCachedItem()
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	if (UseKeyText)
	{
		UseKeyText->SetText(FText::FromString(TEXT("U")));
	}
	if (UseActionText)
	{
		UseActionText->SetText(TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.use"),
			TEXT("\uC0AC\uC6A9")));
	}
	if (SortLockActionRow)
	{
		SortLockActionRow->SetVisibility(
			CachedTileData.Source == ETunaSweeperItemSlotSource::Inventory
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	if (SortLockKeyText)
	{
		SortLockKeyText->SetText(FText::FromString(TEXT("L")));
	}
	if (SortLockActionText)
	{
		SortLockActionText->SetText(CachedTileData.bSortLocked
			? TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.sort_unlock"),
				TEXT("\uC815\uB82C\uD574\uC81C"))
			: TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.sort_lock"),
				TEXT("\uC815\uB82C \uC7A0\uAE08")));
	}

	RefreshPromptHeight();
}

void UTunaSweeperItemHoverPromptWidget::RefreshPromptHeight()
{
	if (!WidgetTree)
	{
		return;
	}

	if (RootSizeBox)
	{
		RootSizeBox->ClearHeightOverride();
		RootSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	}

	if (USizeBox* InfoSizeBox = Cast<USizeBox>(WidgetTree->FindWidget(FName(TEXT("InfoSizeBox")))))
	{
		InfoSizeBox->ClearHeightOverride();
		InfoSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	}

	if (USizeBox* ActionSizeBox = Cast<USizeBox>(WidgetTree->FindWidget(FName(TEXT("ActionSizeBox")))))
	{
		ActionSizeBox->ClearHeightOverride();
		ActionSizeBox->SetMinDesiredHeight(TunaSweeperItemHoverPrompt::MinPromptHeight);
	}

	InvalidateLayoutAndVolatility();
}

FText UTunaSweeperItemHoverPromptWidget::BuildNameText() const
{
	const int32 ItemId = CachedTileData.bHasItemDefinition
		? CachedTileData.ItemDefinition.Id
		: CachedTileData.ItemInstance.ItemId;
	const UTunaSweeperGameInstance* TunaGameInstance = GetGameInstance<UTunaSweeperGameInstance>();
	const FText DisplayName = CachedTileData.DisplayName.IsEmpty()
		? FText::Format(
			TunaSweeperItemHoverPrompt::ResolveUiText(
				TunaGameInstance,
				TEXT("ui.common.item_fallback"),
				TEXT("Item {0}")),
			FText::AsNumber(ItemId))
		: CachedTileData.DisplayName;

	return FText::Format(
		TunaSweeperItemHoverPrompt::ResolveUiText(
			TunaGameInstance,
			TEXT("ui.item_hover.name_pattern"),
			TEXT("{0} #{1}")),
		DisplayName,
		FText::AsNumber(ItemId));
}

FText UTunaSweeperItemHoverPromptWidget::BuildWeightText() const
{
	const float WeightKg = CachedTileData.bHasItemDefinition
		? FMath::Max(0.0f, CachedTileData.ItemDefinition.WeightKg)
		: 0.0f;

	if (FMath::IsNearlyEqual(WeightKg, FMath::RoundToFloat(WeightKg), 0.01f))
	{
		return FText::Format(
			TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.item_hover.weight_kg_pattern"),
				TEXT("{0} kg")),
			FText::AsNumber(FMath::RoundToInt(WeightKg)));
	}

	FNumberFormattingOptions NumberFormat;
	NumberFormat.MinimumFractionalDigits = 1;
	NumberFormat.MaximumFractionalDigits = 1;
	return FText::Format(
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.weight_kg_pattern"),
			TEXT("{0} kg")),
		FText::AsNumber(WeightKg, &NumberFormat));
}

FText UTunaSweeperItemHoverPromptWidget::BuildPriceText() const
{
	if (CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchRecipe)
	{
		return CachedTileData.WorkbenchIngredientText.IsEmpty()
			? TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.workbench.no_ingredients"),
				TEXT("No materials"))
			: CachedTileData.WorkbenchIngredientText;
	}
	if (CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchDismantleItem)
	{
		return CachedTileData.WorkbenchDismantleResultText.IsEmpty()
			? TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.workbench.no_dismantle_results"),
				TEXT("No dismantle results"))
			: CachedTileData.WorkbenchDismantleResultText;
	}
	if (CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchBlueprintItem)
	{
		return CachedTileData.bCanRegisterWorkbenchBlueprint
			? FText::FromName(CachedTileData.WorkbenchBlueprintRecipeId)
			: TunaSweeperItemHoverPrompt::ResolveUiText(
				GetGameInstance<UTunaSweeperGameInstance>(),
				TEXT("ui.workbench.blueprint_already_known"),
				TEXT("Already registered"));
	}

	const int32 Price = CachedTileData.bHasItemDefinition
		? (CachedTileData.Source == ETunaSweeperItemSlotSource::Shop
			? FMath::Max(0, CachedTileData.ShopPrice)
			: FMath::Max(0, CachedTileData.ItemDefinition.ShopSellPrice))
		: 0;
	return FText::Format(
		TunaSweeperItemHoverPrompt::ResolveUiText(
			GetGameInstance<UTunaSweeperGameInstance>(),
			TEXT("ui.item_hover.price_pattern"),
			TEXT("{0}")),
		FText::AsNumber(Price));
}

bool UTunaSweeperItemHoverPromptWidget::ShouldShowCurrencyIconForPrice() const
{
	return CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchRecipe &&
		CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchDismantleItem &&
		CachedTileData.Source != ETunaSweeperItemSlotSource::WorkbenchBlueprintItem;
}

bool UTunaSweeperItemHoverPromptWidget::CanUseCachedItem() const
{
	if (!CachedTileData.bHasItemDefinition)
	{
		return false;
	}

	return CachedTileData.ItemInstance.ItemId == ATunaSweeperTopAttackRocket::ItemId ||
		!FMath::IsNearlyZero(CachedTileData.ItemDefinition.UseHealthDelta) ||
		!FMath::IsNearlyZero(CachedTileData.ItemDefinition.UseFoodDelta) ||
		!FMath::IsNearlyZero(CachedTileData.ItemDefinition.UseHydrationDelta);
}

bool UTunaSweeperItemHoverPromptWidget::CanSplitDragCachedItem() const
{
	if (CachedTileData.bIsEmpty ||
		CachedTileData.Source == ETunaSweeperItemSlotSource::Shop ||
		CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchRecipe ||
		CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchDismantleItem ||
		CachedTileData.Source == ETunaSweeperItemSlotSource::WorkbenchBlueprintItem ||
		CachedTileData.ItemInstance.Quantity <= 1)
	{
		return false;
	}

	return CachedTileData.ItemInstance.AttachmentSlots.IsEmpty() &&
		CachedTileData.ItemInstance.LoadedAmmoItemId == INDEX_NONE &&
		CachedTileData.ItemInstance.LoadedAmmoCount <= 0 &&
		CachedTileData.ItemInstance.SelectedAmmoItemId == INDEX_NONE;
}
