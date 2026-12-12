#pragma once

// Authored by gpt-6.3-astra with max reasoning effort.
#include "Blueprint/UserWidget.h"
#include "WardrobeGPT63Astra.generated.h"

class UButton;
class UImage;
class UOverlay;
class UTextBlock;
class UTexture2D;
class UUniformGridPanel;
struct FTunaSweeperOutfitDefinition;
struct FWardrobePreview;

UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API UOutfitCardGPT63Astra : public UUserWidget
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnSelected, FName);
	FOnSelected OnSelected;

	void ShowOutfit(FName Id, UTexture2D* Icon, const FText& Label, const FText& Status,
		bool bSelected, bool bUnlocked);
	FName GetOutfitId() const { return OutfitId; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;

private:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OutfitCardButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> OutfitCardPortrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> OutfitCardSelection;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OutfitCardName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UOverlay> OutfitCardBadge;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> OutfitCardBadgeFill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OutfitCardStatus;

	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();
	FName OutfitId;
};

UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API UWardrobeGPT63Astra : public UUserWidget
{
	GENERATED_BODY()

public:
	static TSubclassOf<UWardrobeGPT63Astra> LoadWidgetClass();

	UFUNCTION(BlueprintCallable, Category = "Wardrobe")
	void OpenWardrobe();

	UFUNCTION(BlueprintCallable, Category = "Wardrobe")
	void RefreshWardrobe();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event,
		const FNavigationReply& DefaultReply) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> WardrobePreviewImage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UUniformGridPanel> WardrobeOutfitGrid;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeSubtitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeSelectedName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeStatus;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WardrobeEquipButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeEquipText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WardrobeCloseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WardrobeCloseText;

	void SelectOutfit(FName Id);
	void RefreshPreview(const FTunaSweeperOutfitDefinition* Outfit);
	void ReleasePreview();
	TSharedPtr<FWardrobePreview> Preview;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FTunaSweeperWardrobePanelTest;
#endif
	bool NavigateOutfits(EUINavigation Direction);
	UFUNCTION() void HandleEquip();
	UFUNCTION() void HandleClose();
	FName SelectedOutfitId;
	bool bApplyFailed = false;
};
