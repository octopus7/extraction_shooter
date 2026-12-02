#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/DragDropOperation.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "Misc/AutomationTest.h"
#include "Slate/UMGDragDropOp.h"
#include "UI/TunaSweeperItemThumbnailSlotWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemDragPreviewTest, "TunaSweeper.Inventory.DragPreviewFollowsCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FItemDragPreviewTest::RunTest(const FString&)
{
	auto* TileClass = LoadClass<UTunaSweeperItemThumbnailSlotWidget>(nullptr,
		TEXT("/Game/UI/WBP_ItemThumbnailSlot.WBP_ItemThumbnailSlot_C"));
	auto* Source = CreateWidget<UTunaSweeperItemThumbnailSlotWidget>(GEditor->GetEditorWorldContext().World(), TileClass);
	if (!TestNotNull(TEXT("Inventory tile blueprint"), Source)) return false;

	FTunaSweeperItemStackTileData Ammo;
	Ammo.bIsEmpty = false;
	Ammo.ItemStack.Quantity = 48;
	Source->SetTileData(Ammo);
	const auto Tile = Source->TakeWidget();
	Tile->SlatePrepass();
	const auto Geometry = FGeometry::MakeRoot(Tile->GetDesiredSize(), FSlateLayoutTransform(FVector2f(200, 150)));
	const FVector2D GrabPoint = Geometry.LocalToAbsolute(FVector2D(8, 12));
	const TSet<FKey> Held{ EKeys::LeftMouseButton };
	const FPointerEvent Press(FSlateApplication::CursorPointerIndex, GrabPoint, GrabPoint, Held,
		EKeys::LeftMouseButton, 0, FModifierKeysState());
	const auto Drag = Tile->OnDragDetected(Geometry, Press).GetDragDropContent();
	if (!TestTrue(TEXT("A regular inventory drag starts"), Drag.IsValid() && Drag->IsOfType<FUMGDragDropOp>())) return false;
	const auto* Operation = StaticCastSharedPtr<FUMGDragDropOp>(Drag)->GetOperation();
	auto* Preview = Cast<UUserWidget>(Operation->DefaultDragVisual);
	if (!TestNotNull(TEXT("Drag preview tile"), Preview)) return false;
	TestTrue(TEXT("The preview is separate from the inventory entry"), Preview != Source);
	auto* Background = Preview->GetWidgetFromName(TEXT("SlotBackground"));
	if (!TestNotNull(TEXT("Visible tile background"), Background)) return false;
	const auto Frame = Background->TakeWidget();

	// Slate interpolates the initial pickup for 150 ms before tracking the pointer.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(([this, Drag, Frame, Held]()
	{
		const FVector2D Cursor(620, 480);
		const FPointerEvent Move(FSlateApplication::CursorPointerIndex, Cursor, Cursor, Held,
			EKeys::Invalid, 0, FModifierKeysState());
		Drag->OnDragged(FDragDropEvent(Move, Drag));
		const auto Decorator = Drag->GetDefaultDecorator();
		const auto Root = FGeometry::MakeRoot(Decorator->GetDesiredSize(), FSlateLayoutTransform(FVector2f(Drag->GetDecoratorPosition())));
		const auto Path = FWidgetPath().GeneratePathToWidget(FWidgetMatcher(Frame), FArrangedWidget(Decorator.ToSharedRef(), Root));
		if (!TestTrue(TEXT("The preview contains the visible tile"), Path.Num() > 0)) return;
		const auto Center = Path.Last().Geometry.GetRenderBoundingRect().GetCenter();
		TestTrue(FString::Printf(TEXT("Visible drag tile center %s follows cursor %s"), *Center.ToString(), *Cursor.ToString()),
			FVector2D(Center).Equals(Cursor, 1.0));
	}), 0.2f));
	return true;
}
#endif
