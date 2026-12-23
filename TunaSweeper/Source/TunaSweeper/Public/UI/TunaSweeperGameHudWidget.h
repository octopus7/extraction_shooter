#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Inventory/TunaSweeperInventoryTypes.h"
#include "Subsystem/TunaSweeperItemDataSubsystem.h"
#include "UI/TunaSweeperHudTypes.h"
#include "Widgets/Layout/Anchors.h"
#include "TunaSweeperGameHudWidget.generated.h"

class AActor;
class AVRTutorialDirector;
class UImage;
class UTunaSweeperScreenSpaceSpeechBubbleWidget;
class ATunaSweeperDeliveryDestinationActor;
class UProceduralMeshComponent;
class UTexture2D;
class ATunaSweeperTopDownCharacter;
struct FGeometry;
class UTunaSweeperHudBottomStatusWidget;
class UTunaSweeperHudDebuffBarWidget;
class UTunaSweeperHudExternalPanelWidget;
class UTunaSweeperHousingPanelWidget;
class UTunaSweeperHudInventoryAreaWidget;
class UTunaSweeperHudItemInfoPanelWidget;
class UTunaSweeperHudQuickSlotBarWidget;
class UTunaSweeperHudTopReserveWidget;
class UTunaSweeperShopSellPanelWidget;
class UTunaSweeperExtractionProgressWidget;
class UTunaSweeperItemThumbnailSlotWidget;
class UTunaSweeperMapWidget;
class UTunaSweeperMemoWidget;
class UTunaSweeperQuestWidget;
class UTunaSweeperResearchTreeWidget;
class UWardrobeGPT63Astra;
class UTunaSweeperQuestRewardLockerPanelWidget;
class UTunaSweeperDebugArmoryPanelWidget;
class UTunaSweeperReloadRingWidget;
class UBorder;
class UButton;
class UHorizontalBox;
class UProgressBar;
class UTextBlock;
class UWidget;
struct FTunaSweeperPlayerHudState;

UENUM(BlueprintType)
enum class ETunaSweeperHudTransitionEdge : uint8
{
	Auto UMETA(DisplayName = "Auto"),
	FadeOnly UMETA(DisplayName = "Fade Only"),
	Left UMETA(DisplayName = "Left Edge"),
	Right UMETA(DisplayName = "Right Edge"),
	Top UMETA(DisplayName = "Top Edge"),
	Bottom UMETA(DisplayName = "Bottom Edge")
};

UENUM(BlueprintType)
enum class ETunaSweeperDamageNumberType : uint8
{
	Normal = 0 UMETA(DisplayName = "Normal"),
	// Preserve the serialized value used by existing Blueprint assets.
	Headshot = 2 UMETA(DisplayName = "Headshot")
};

UCLASS(BlueprintType, Blueprintable)
class TUNASWEEPER_API UTunaSweeperGameHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void SetCenterPanelsVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void SetInventoryAreaVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void SetItemInfoPanelVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowExternalPanel(ETunaSweeperHudExternalPanelMode PanelMode);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowInventoryOnlyPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ToggleInventoryOnlyPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowLootContainerPanel(const FTunaSweeperLootContainerInstance& ContainerInstance);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowStoragePanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowShopPanel(int32 ShopId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowWorkbenchPanel(
		int32 WorkbenchId,
		ETunaSweeperWorkbenchMode WorkbenchMode = ETunaSweeperWorkbenchMode::Craft);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowMemoPanel(int32 MemoId);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	bool ShowWardrobePanel();
	bool ShowQuestRewardLockerPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|DebugArmory")
	bool ShowDebugArmoryPanel();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowQuestPanel(int32 QuestId, FName InteractionProviderId = NAME_None);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void ShowMenuQuestPanel(int32 QuestId = 0);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD")
	void SetHudMode(ETunaSweeperHudMode InHudMode);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Extraction")
	void SetExtractionProgress(float CurrentSeconds, float RequiredSeconds, bool bActive);

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	ETunaSweeperHudMode GetHudMode() const { return ActiveHudMode; }

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	bool IsInventoryUiOpen() const;
	bool IsInventoryOnlyPanelOpen() const;
	bool IsWorldLootPanelOpen() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	bool IsShopPanelOpen() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	bool IsStoragePanelOpen() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	bool IsWorkbenchPanelOpen() const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	ETunaSweeperWorkbenchMode GetWorkbenchPanelMode() const;

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Workbench")
	bool TryAssignWorkbenchDismantleCandidateToTarget(const FTunaSweeperItemSlotReference& SlotReference);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Workbench")
	bool TryAssignFocusedWorkbenchDismantleCandidateToTarget();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Workbench")
	bool TryAssignWorkbenchBlueprintItemToTarget(const FTunaSweeperItemSlotReference& SlotReference);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Workbench")
	bool TryAssignFocusedWorkbenchBlueprintItemToTarget();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|Shop")
	bool TrySellSelectedShopItem();

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Damage")
	void ShowDamageNumber(float DamageAmount, FVector WorldLocation, ETunaSweeperDamageNumberType DamageNumberType);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Noise")
	void AddHeadphoneNoiseRipple(const FVector& DirectionFromListener, float Strength);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Noise")
	void AddHeadphoneNoiseRippleFromSource(
		const FVector& SourceLocation,
		AActor* SourceActor,
		const FVector& DirectionFromListener,
		float Strength);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Enemy Combat Debug")
	void SetEnemyCombatDebugVisible(bool bVisible) { bShowEnemyCombatDebug = bVisible; }

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD|Enemy Combat Debug")
	bool IsEnemyCombatDebugVisible() const { return bShowEnemyCombatDebug; }

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	UTunaSweeperHudQuickSlotBarWidget* GetQuickSlotBarWidget() const { return QuickSlotBarWidget; }

	UTunaSweeperItemThumbnailSlotWidget* FindTrainingSlotWidget(const FTunaSweeperItemSlotReference& SlotRef) const;
	FText GetHudKeyText(const FKey& Key) const;

	UFUNCTION(BlueprintPure, Category = "TunaSweeper|HUD")
	UTunaSweeperHudBottomStatusWidget* GetBottomStatusWidget() const { return BottomStatusWidget; }

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Housing")
	void ShowHousingFacilityContextMenu(FGuid InstanceId, FVector2D ScreenPosition);

	UFUNCTION(BlueprintCallable, Category = "TunaSweeper|HUD|Housing")
	void HideHousingFacilityContextMenu();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudTopReserveWidget> TopStatusReserveWidget;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TrackedQuestPanel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TrackedQuestTitle;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TrackedQuestObjective;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TrackedQuestMapButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TrackedQuestMapKey;

	bool bHasTrackedQuest = false;
	void RefreshTrackedQuest();

	UFUNCTION()
	void HandleTrackedQuestMapClicked();

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudBottomStatusWidget> BottomStatusWidget;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudQuickSlotBarWidget> QuickSlotBarWidget;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> CenterContentPanel;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudInventoryAreaWidget> InventoryAreaWidget;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudItemInfoPanelWidget> ItemInfoPanelWidget;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperHudExternalPanelWidget> ExternalPanelWidget;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> UnsupportedModePanel;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> UnsupportedModeText;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeTitleText;

	UPROPERTY(BlueprintReadOnly, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTunaSweeperResearchTreeWidget> ResearchPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWardrobeGPT63Astra> WardrobePanelWidget;
	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperQuestRewardLockerPanelWidget> QuestRewardLockerPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperDebugArmoryPanelWidget> DebugArmoryPanelWidget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Top Status Direction Override"))
	ETunaSweeperHudTransitionEdge TopStatusReserveTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Mode Title Direction Override"))
	ETunaSweeperHudTransitionEdge ModeTitleTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Inventory Area Direction Override"))
	ETunaSweeperHudTransitionEdge InventoryAreaTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Item Info Direction Override"))
	ETunaSweeperHudTransitionEdge ItemInfoPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "External Panel Direction Override"))
	ETunaSweeperHudTransitionEdge ExternalPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Unsupported Mode Direction Override"))
	ETunaSweeperHudTransitionEdge UnsupportedModePanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Inventory Quick Slot Direction Override"))
	ETunaSweeperHudTransitionEdge InventoryQuickSlotPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Map Panel Direction Override"))
	ETunaSweeperHudTransitionEdge MapPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Memo Panel Direction Override"))
	ETunaSweeperHudTransitionEdge MemoPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Quest Panel Direction Override"))
	ETunaSweeperHudTransitionEdge QuestPanelTransitionEdge = ETunaSweeperHudTransitionEdge::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Bottom Status Direction Override"))
	ETunaSweeperHudTransitionEdge BottomStatusTransitionEdge = ETunaSweeperHudTransitionEdge::Bottom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Debuff Bar Direction Override"))
	ETunaSweeperHudTransitionEdge DebuffBarTransitionEdge = ETunaSweeperHudTransitionEdge::Bottom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Quick Slot Bar Direction Override"))
	ETunaSweeperHudTransitionEdge QuickSlotBarTransitionEdge = ETunaSweeperHudTransitionEdge::Bottom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Transitions", meta = (DisplayName = "Cursor Distance Direction Override"))
	ETunaSweeperHudTransitionEdge CursorDistanceTransitionEdge = ETunaSweeperHudTransitionEdge::Right;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float ShotgunCrosshairRadius = 44.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float ShotgunCrosshairThickness = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "8", UIMin = "8"))
	int32 ShotgunCrosshairSegmentCount = 64;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair")
	FLinearColor ShotgunCrosshairColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.78f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float PrecisionCrosshairThickness = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float PrecisionCrosshairAimBarLength = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0", DisplayName = "Precision Crosshair Hip Fire Bar Distance"))
	float PrecisionCrosshairAimBarStartDistance = 54.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0", DisplayName = "Precision Crosshair Aimed Bar Distance"))
	float PrecisionCrosshairAimBarEndDistance = 24.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PrecisionCrosshairAimInterpSpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair")
	FLinearColor PrecisionCrosshairColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.82f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float PrecisionCrosshairCenterDotDiameter = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Crosshair")
	FLinearColor PrecisionCrosshairCenterDotColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug")
	bool bShowHeadphoneDebugIdleRing = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug", meta = (ClampMin = "8", UIMin = "8"))
	int32 HeadphoneDebugIdleRingParticleCount = 72;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug", meta = (ClampMin = "16.0", UIMin = "16.0"))
	float HeadphoneDebugIdleRingRadius = 244.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug", meta = (ClampMin = "0.5", UIMin = "0.5"))
	float HeadphoneDebugIdleRingParticleSize = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug")
	FLinearColor HeadphoneDebugIdleRingColor = FLinearColor(1.0f, 0.82f, 0.34f, 0.88f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug")
	bool bShowHeadphoneDebugNoiseDirectionSolidCircle = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float HeadphoneDebugNoiseDirectionSolidCircleDiameter = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug", meta = (ClampMin = "0.05", UIMin = "0.05"))
	float HeadphoneDebugNoiseDirectionSolidCircleFadeSeconds = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise Debug")
	FLinearColor HeadphoneDebugNoiseDirectionSolidCircleColor = FLinearColor(1.0f, 0.02f, 0.01f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Enemy Combat Debug")
	bool bShowEnemyCombatDebug = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Enemy Combat Debug", meta = (ClampMin = "32.0", UIMin = "32.0"))
	float EnemyCombatDebugOrbitRadius = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "16.0", UIMin = "16.0"))
	float HeadphoneNoiseRingRadius = 244.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "0.25", UIMin = "0.25"))
	float HeadphoneNoiseParticleSize = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "1.0", ClampMax = "90.0", UIMin = "1.0", UIMax = "90.0"))
	float HeadphoneNoiseSectorHalfAngleDegrees = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "0.05", UIMin = "0.05"))
	float HeadphoneNoiseRippleLifetimeSeconds = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "0", UIMin = "0"))
	int32 HeadphoneNoiseBaseRingParticleCount = 112;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "0", UIMin = "0"))
	int32 HeadphoneNoiseMinSectorParticleCount = 128;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise", meta = (ClampMin = "1", UIMin = "1"))
	int32 HeadphoneNoiseMaxSectorParticleCount = 480;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Noise")
	FLinearColor HeadphoneNoiseParticleColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Extraction", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ExtractionProgressTopOffset = 72.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TunaSweeper|HUD|Extraction")
	FVector2D ExtractionProgressWidgetSize = FVector2D(180.0f, 36.0f);

private:
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UHorizontalBox> TrainingRadioRow;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> TrainingRadioPortrait;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UBorder> TrainingRadioScan;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> TrainingRadioSpeaker;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTunaSweeperScreenSpaceSpeechBubbleWidget> TrainingRadioBubble;
	TWeakObjectPtr<AVRTutorialDirector> TrainingRadioDirector;
	FName TrainingRadioKey;
	float RadioBurstTime = 0.f;
	float RadioBindDelay = 0.f;
	bool bTrainingRadioWorld = false;
	UFUNCTION() void ShowTrainingRadio(FName Key);
	void RefreshTrainingRadioText();
	bool UpdateTrainingCombatRadioKeys();
	void TickTrainingRadio(float DeltaSeconds);
	void DetachTrainingRadio();
	FKey TrainingRadioFoodKey;
	FKey TrainingRadioAimKey;
	FKey TrainingRadioFireKey;
	UFUNCTION() void RefreshWeaponKeyLabels();
	void RevealTrainingDragSource() const;
	void UpdateTrainingRadioPosition() const;
	void DrawTrainingInput(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32& Layer) const;
	struct FDeliveryIndicatorTarget
	{
		TWeakObjectPtr<ATunaSweeperDeliveryDestinationActor> Destination;
		int32 ItemId = 0;
	};
	void RefreshDeliveryIndicators(float DeltaTime);
	void DrawDeliveryIndicators(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32& Layer) const;
	TArray<TWeakObjectPtr<ATunaSweeperDeliveryDestinationActor>> DeliveryDestinations;
	TArray<FDeliveryIndicatorTarget> DeliveryIndicatorTargets;
	float DeliveryIndicatorScanCountdown = 0.f;
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UTexture2D>> DeliveryIndicatorIcons;
	void RefreshQuestGuidance(float DeltaTime);
	void ResetQuestGuidance();
	TWeakObjectPtr<UProceduralMeshComponent> QuestGuidanceTrail;
	UPROPERTY(Transient)
	TObjectPtr<class UNavigationPath> QuestTrailNavPath;
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> QuestTrailMaterial;
	TArray<FVector> QuestTrailPoints;
	TArray<double> QuestTrailDistances;
	TMap<int32, FHitResult> QuestTrailGround;
	int32 QuestTrailSegment = 0;
	int32 QuestTrailWindow = INDEX_NONE;
	double QuestTrailRetryAt = 0.0;
	FVector QuestTrailLastQuery = FVector::ZeroVector;
	bool bQuestTrailFallback = false;
	void ClearQuestTrailRoute();
	TWeakObjectPtr<APawn> QuestGuidancePawn;
	TOptional<FVector> QuestGuidanceTarget;
	FVector QuestTrailTarget = FVector::ZeroVector;
	float QuestGuidanceScanCountdown = 0.0f;
	bool bQuestGuidanceIconLoadAttempted = false;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> QuestGuidanceIcon;
	friend class FTunaSweeperPauseHudTransitionTest;
	friend class FTunaRocketItemUseTest;
	friend class FTunaLootWalkTest;
	friend class FTunaSweeperHeadshotFeedbackTest;
	friend class FTunaSweeperWardrobePanelTest;
	struct FDamageNumberPopup
	{
		TWeakObjectPtr<UTextBlock> TextWidget;
		TWeakObjectPtr<UUserWidget> BurstWidget;
		FVector WorldLocation = FVector::ZeroVector;
		FVector2D ScreenDrift = FVector2D::ZeroVector;
		float ElapsedSeconds = 0.0f;
		float DurationSeconds = 0.75f;
		float RiseDistance = 48.0f;
		float PeakScale = 1.25f;
		float SettleScale = 1.0f;
		float FadeStartAlpha = 0.5f;
		ETunaSweeperDamageNumberType DamageNumberType = ETunaSweeperDamageNumberType::Normal;
	};

	struct FHudWidgetTransition
	{
		TWeakObjectPtr<UWidget> Widget;
		FWidgetTransform StartTransform;
		FWidgetTransform EndTransform;
		float StartOpacity = 1.0f;
		float EndOpacity = 1.0f;
		float ElapsedSeconds = 0.0f;
		float DurationSeconds = 0.0f;
		ESlateVisibility FinalVisibility = ESlateVisibility::Collapsed;
		bool bShow = false;
	};

	struct FHeadphoneNoiseRipple
	{
		FVector DirectionFromListener = FVector::ForwardVector;
		FVector SourceLocation = FVector::ZeroVector;
		TWeakObjectPtr<AActor> SourceActor;
		float Strength = 1.0f;
		float ElapsedSeconds = 0.0f;
		int32 Seed = 1;
		bool bTrackSourceLocation = false;
	};

	void ApplyHudModeVisibility();
	void CacheHudTransitionBaseline(UWidget* Widget);
	void CloseLootContainerPanelIfOpen();
	void EnsureExtractionProgressWidget();
	void EnsureCursorDistanceWidget();
	void EnsureDebuffBarWidget();
	void EnsureInventoryWeightPanelWidget();
	void EnsureInventoryQuickSlotPanelWidget();
	void EnsureHousingPanelWidget();
	void EnsureHousingFacilityContextMenuWidget();
	void EnsureMapPanelWidget();
	void EnsureMemoPanelWidget();
	void EnsureWardrobePanelWidget();
	void EnsureQuestRewardLockerPanelWidget();
	void EnsureDebugArmoryPanelWidget();
	void EnsureQuestPanelWidgets();
	void EnsureShopSellPanelWidget();
	void SetShopSellPanelVisible(bool bVisible);
	ETunaSweeperHudTransitionEdge ResolveHudTransitionEdge(const UWidget* Widget, ETunaSweeperHudTransitionEdge DirectionOverride) const;
	void RefreshBottomStatusFromGameInstance();
	void RefreshInventoryWeightPanelFromHudState(const FTunaSweeperPlayerHudState& HudState);
	void RefreshDebuffBarFromPlayer();
	void RefreshQuickSlotsFromGameState();
	void RefreshInventoryQuickSlotPanel();
	void RefreshLocalizedTexts();
	void NormalizeTopModeDockLayout();
	void NormalizeCenterContentPanelLayout();
	void RefreshCancelableActionWidgets(const FGeometry* GeometryForPlacement = nullptr);
	void RefreshDialogueHudVisibility();
	void RefreshExtractionProgressWidget();
	void RefreshCursorDistanceWidget();
	void ForceCollapseHudWidget(UWidget* Widget);
	FVector2D GetHudTransitionHiddenTranslation(const UWidget* Widget, ETunaSweeperHudTransitionEdge Edge) const;
	bool HasActiveHudTransition(const UWidget* Widget) const;
	void SetTransitionedWidgetVisibility(UWidget* Widget, ESlateVisibility TargetVisibility, ETunaSweeperHudTransitionEdge DirectionOverride);
	void SetTransitionedWidgetVisibilityFromTranslation(UWidget* Widget, ESlateVisibility TargetVisibility, const FVector2D& HiddenTranslation);
	void TickHudTransitions(float InDeltaTime);
	void CacheAmmoCancelableActionWidgets();
	void BuildAmmoSelectorOptionTexts(TArray<FText>& OutOptionTexts, int32& OutFocusedIndex) const;
	void HandleSelectedInventoryItemChanged();
	void HandleQuestProgressChanged();
	void HandleHousingStateChanged();
	void HandleLanguageChanged();
	bool IsDialogueSequenceActive() const;
	bool IsPauseMenuOpen() const;
	bool IsHousingModeActive() const;
	bool IsGameplayBottomHudSuppressed() const;
	bool IsBunkerMap() const;
	FName GetSelectedWeaponTypeTag() const;
	bool IsWeaponCrosshairSuppressed() const;
	bool IsReloadGaugeReplacingCrosshair(const ATunaSweeperTopDownCharacter* TunaCharacter = nullptr) const;
	bool TryGetWeaponCrosshairLocalPosition(const FGeometry& AllottedGeometry, FVector2D& OutLocalPosition) const;
	void UpdateCenterCancelableActionGaugePlacement(const FGeometry& AllottedGeometry, bool bUseCrosshairPosition);
	void UpdateMouseCursorForReloadGauge(bool bShouldHideCursor);
	void UpdateCrosshairState(float InDeltaTime);
	void QueueHeadphoneNoiseRipple(
		const FVector& DirectionFromListener,
		float Strength,
		const FVector& SourceLocation,
		AActor* SourceActor,
		bool bTrackSourceLocation);
	void TickHeadphoneNoiseRipples(float InDeltaTime);
	void DrawHeadphoneNoiseRipples(
		const FGeometry& AllottedGeometry,
		FSlateWindowElementList& OutDrawElements,
		int32& InOutLayerId) const;
	void DrawEnemyCombatDebugOverlay(
		const FGeometry& AllottedGeometry,
		FSlateWindowElementList& OutDrawElements,
		int32& InOutLayerId) const;
	void TickDamageNumberPopups(float InDeltaTime);
	void UpdateDamageNumberPresentation(FDamageNumberPopup& Popup, const FVector2D& ScreenPosition);
	void RemoveDamageNumberPopupAt(int32 PopupIndex);

	UFUNCTION()
	void HandleHudModeTabSelected(ETunaSweeperHudMode SelectedMode);

	UFUNCTION()
	void HandleHousingContextStoreClicked();

	UPROPERTY(Transient)
	ETunaSweeperHudMode ActiveHudMode = ETunaSweeperHudMode::None;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UWidget> CenterCancelableActionGaugeRoot;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTunaSweeperReloadRingWidget> CenterCancelableActionRingWidget;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UWidget> CenterReloadPromptRoot;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> CenterReloadPromptText;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> CenterCancelableActionPercentText;

	bool bReloadGaugeHidMouseCursor = false;
	bool bCenterCancelableActionGaugeSlotLayoutCached = false;
	FAnchors DefaultCenterCancelableActionGaugeAnchors;
	FVector2D DefaultCenterCancelableActionGaugeAlignment = FVector2D(0.5f, 0.5f);
	FVector2D DefaultCenterCancelableActionGaugePosition = FVector2D::ZeroVector;
	FVector2D DefaultCenterCancelableActionGaugeSize = FVector2D(96.0f, 96.0f);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InventoryQuickSlotPanel;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> InventoryQuickSlotRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InventoryQuickSlotGuideText;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperExtractionProgressWidget> ExtractionProgressWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CursorDistancePanel;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "TunaSweeper|HUD", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTunaSweeperHudDebuffBarWidget> DebuffBarWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InventoryWeightPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InventoryWeightLabelText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> InventoryWeightGauge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InventoryWeightText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InventoryWeightWarningText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CursorDistanceText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTunaSweeperItemThumbnailSlotWidget>> InventoryQuickSlotWidgets;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperHousingPanelWidget> HousingPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HousingContextMenuPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> HousingContextStoreButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HousingContextStoreText;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperMapWidget> MapPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperMemoWidget> MemoPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperQuestWidget> MenuQuestPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperQuestWidget> InteractionQuestPanelWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTunaSweeperShopSellPanelWidget> ShopSellPanelWidget;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> CenterCancelableActionSegments;

	bool bClearExternalPanelModeAfterHide = false;
	float ExtractionProgressCurrentSeconds = 0.0f;
	float ExtractionProgressRequiredSeconds = 4.0f;
	bool bExtractionProgressActive = false;
	float PrecisionCrosshairAimAlpha = 0.0f;
	int32 LastCursorDistanceMeters = INDEX_NONE;
	bool bDebuffBarHasActiveDebuffs = false;
	TArray<FDamageNumberPopup> DamageNumberPopups;
	TArray<FHeadphoneNoiseRipple> HeadphoneNoiseRipples;
	TArray<FHudWidgetTransition> ActiveHudTransitions;
	TMap<TWeakObjectPtr<UWidget>, FWidgetTransform> HudTransitionBaseTransforms;
	TMap<TWeakObjectPtr<UWidget>, float> HudTransitionBaseOpacities;
	bool bQuestPanelOpenedFromInteraction = false;
	FGuid HousingContextMenuInstanceId;
	int32 NextHeadphoneNoiseRippleSeed = 1;
};
