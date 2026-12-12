#if WITH_DEV_AUTOMATION_TESTS
#include "UI/Astra/WardrobeGPT63Astra.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Character/TunaSweeperOutfitCatalog.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Crc.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RHIGlobals.h"
#include "Slate/WidgetRenderer.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace TunaWardrobePanelTests
{
	struct FContextAccess : UGameInstance
	{
		static void Attach(UGameInstance* Game, FWorldContext* Context)
		{
			auto Member = &FContextAccess::WorldContext;
			Game->*Member = Context;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaSweeperWardrobePanelTest,
	"TunaSweeper.Wardrobe.Panel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaSweeperWardrobePanelTest::RunTest(const FString&)
{
	using namespace TunaWardrobePanelTests;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	TStrongObjectPtr<UTunaSweeperGameInstance> Game(NewObject<UTunaSweeperGameInstance>(GEngine));
	FContextAccess::Attach(Game.Get(), &Context);
	Context.OwningGameInstance = Game.Get(); World->SetGameInstance(Game.Get());
	Game->bInventoryStateInitialized = true;
	Game->bOutfitUnlocksLoaded = true;
	Game->UnlockedOutfitIds.Add(TEXT("Maid"));
	Game->bUnlockAllOutfitsOverride = true;
	Game->UGameInstance::Init();
	ON_SCOPE_EXIT
	{
		Game->UGameInstance::Shutdown(); World->SetGameInstance(nullptr);
		Context.OwningGameInstance = nullptr; FContextAccess::Attach(Game.Get(),nullptr);
		World->DestroyWorld(false); GEngine->DestroyWorldContext(World); World->RemoveFromRoot();
	};
	World->InitializeActorsForPlay(FURL());
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->SetPlayer(LocalPlayer);
	auto* Strings = Game->GetSubsystem<UTunaSweeperTextSubsystem>();
	if (!TestNotNull(TEXT("Real localization subsystem exists"), Strings) ||
		!TestTrue(TEXT("Localization data loads"), Strings->LoadTextData())) return false;
	TStrongObjectPtr<UTunaSweeperGameHudWidget> Hud(CreateWidget<UTunaSweeperGameHudWidget>(Controller));
	if (!Hud->WidgetTree) Hud->WidgetTree = NewObject<UWidgetTree>(Hud.Get());
	auto* HudCanvas = Hud->WidgetTree->ConstructWidget<UCanvasPanel>();
	Hud->WidgetTree->RootWidget = HudCanvas;
	Hud->EnsureWardrobePanelWidget();
	TStrongObjectPtr<UWardrobeGPT63Astra> Panel(Hud->WardrobePanelWidget.Get());
	if (!TestNotNull(TEXT("HUD creates wardrobe screen"), Panel.Get())) return false;
	Panel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Panel->TakeWidget();
	TSharedRef<SWidget> Slate = HudCanvas->TakeWidget();
	if (!TestNotNull(TEXT("Wardrobe attaches directly to viewport canvas"), Cast<UCanvasPanelSlot>(Panel->Slot))) return false;
	Panel->OpenWardrobe();
	Panel->ForceLayoutPrepass();
	auto* Grid = Cast<UUniformGridPanel>(Panel->WidgetTree->FindWidget(TEXT("WardrobeOutfitGrid")));
	auto* Equip = Cast<UButton>(Panel->WidgetTree->FindWidget(TEXT("WardrobeEquipButton")));
	auto* SelectedName = Cast<UTextBlock>(Panel->WidgetTree->FindWidget(TEXT("WardrobeSelectedName")));
	auto* Status = Cast<UTextBlock>(Panel->WidgetTree->FindWidget(TEXT("WardrobeStatus")));
	if (!TestNotNull(TEXT("Grid exists"), Grid) || !TestNotNull(TEXT("Equip button exists"), Equip) ||
		!TestNotNull(TEXT("Selected name exists"), SelectedName) || !TestNotNull(TEXT("Status exists"), Status)) return false;
	const bool bRender = FApp::CanEverRender() && !GUsingNullRHI;
	auto* Portrait = Panel->WidgetTree->FindWidget<UImage>(TEXT("WardrobePreviewImage"));
	if (!TestNotNull(TEXT("The blueprint owns the preview image"), Portrait)) return false;
	const auto PreviewTexture = [Portrait]()
	{
		auto* Material = Cast<UMaterialInstanceDynamic>(Portrait->GetBrush().GetResourceObject());
		return Material ? Cast<UTextureRenderTarget2D>(Material->K2_GetTextureParameterValue(TEXT("Portrait"))) : nullptr;
	};
	// The synchronous automation test does not yield to the editor tick between selections.
	const auto FinishPreview = [&]()
	{
#if WITH_EDITOR
		if (bRender && !Portrait->IsVisible() && GShaderCompilingManager)
		{
			GShaderCompilingManager->FinishAllCompilation();
			Panel->RefreshWardrobe();
		}
#endif
	};
	if (bRender)
	{
		FinishPreview();
		if (!TestNotNull(TEXT("Opening shows an actual scene capture"), PreviewTexture())) return false;
		TestTrue(TEXT("The preview image cannot intercept input"), Portrait->GetVisibility() == ESlateVisibility::HitTestInvisible);
		const auto* Catalog = Game->GetOutfitCatalog();
		const auto* Equipped = Catalog ? Catalog->FindOutfit(Game->SelectedOutfitId) : nullptr;
		if (!TestNotNull(TEXT("The initial outfit exists"), Equipped)) return false;
		FTunaSweeperOutfitDefinition Broken = *Equipped;
		Broken.ClothingMesh.Reset();
		Panel->RefreshPreview(&Broken);
		TestFalse(TEXT("A missing garment hides the last pose"), Portrait->IsVisible());
		TestNull(TEXT("A failed preview drops its target"), PreviewTexture());
		Panel->RefreshWardrobe();
		TestNotNull(TEXT("A valid selection recovers the preview"), PreviewTexture());
	}
	if (!TestEqual(TEXT("All eleven cards are available"), Grid->GetChildrenCount(), 11)) return false;
	auto* ListScroll = Cast<UScrollBox>(Grid->GetParent());
	if (!TestNotNull(TEXT("The complete outfit grid is scrollable"), ListScroll)) return false;
	auto* Room = Cast<UImage>(Panel->WidgetTree->FindWidget(TEXT("WardrobeBackground")));
	TestTrue(TEXT("Dressing room artwork is set in the Widget Blueprint"), Room && Room->GetBrush().GetResourceObject() &&
		Room->GetBrush().GetResourceObject()->GetFName() == TEXT("T_Wardrobe_DressingRoom"));
	auto* RaincoatCard = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(6));
	if (!TestNotNull(TEXT("Seventh raincoat card exists"), RaincoatCard)) return false;
	auto* RaincoatSlot = Cast<UUniformGridSlot>(RaincoatCard->Slot);
	if (!TestNotNull(TEXT("Raincoat has a grid slot"), RaincoatSlot)) return false;
	TestEqual(TEXT("Raincoat is in the second row"), RaincoatSlot->GetRow(), 1);
	TestEqual(TEXT("Raincoat is in the third column"), RaincoatSlot->GetColumn(), 2);
	RaincoatCard->TakeWidget();
	auto* RaincoatButton = Cast<UButton>(RaincoatCard->WidgetTree->FindWidget(TEXT("OutfitCardButton")));
	if (!TestNotNull(TEXT("Raincoat is selectable"), RaincoatButton)) return false;
	auto* SciFiSuitCard = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(7));
	if (!TestNotNull(TEXT("Eighth sci-fi suit card exists"), SciFiSuitCard)) return false;
	auto* SciFiSuitSlot = Cast<UUniformGridSlot>(SciFiSuitCard->Slot);
	if (!TestNotNull(TEXT("Sci-fi suit has a grid slot"), SciFiSuitSlot)) return false;
	TestEqual(TEXT("Sci-fi suit shares the second row"), SciFiSuitSlot->GetRow(), 1);
	TestEqual(TEXT("Sci-fi suit uses the fourth column"), SciFiSuitSlot->GetColumn(), 3);
	SciFiSuitCard->TakeWidget();
	auto* SciFiSuitButton = Cast<UButton>(SciFiSuitCard->WidgetTree->FindWidget(TEXT("OutfitCardButton")));
	if (!TestNotNull(TEXT("Sci-fi suit is selectable"), SciFiSuitButton)) return false;
	TestFalse(TEXT("Current outfit cannot be redundantly equipped"), Equip->GetIsEnabled());
	auto* SchoolCard = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(1));
	if (!TestNotNull(TEXT("School card exists"), SchoolCard)) return false;
	SchoolCard->TakeWidget();
	auto* CardButton = Cast<UButton>(SchoolCard->WidgetTree->FindWidget(TEXT("OutfitCardButton")));
	if (!TestNotNull(TEXT("Card button exists"), CardButton)) return false;
	CardButton->OnClicked.Broadcast();
	TestTrue(TEXT("Different unlocked outfit enables equip"), Equip->GetIsEnabled());
	TestEqual(TEXT("Selection preserves card widgets and keyboard focus targets"), Grid->GetChildAt(1), static_cast<UWidget*>(SchoolCard));
	TestEqual(TEXT("School selection updates the outfit name"), SelectedName->GetText().ToString(),
		Game->ResolveLocalizedText(TEXT("ui.wardrobe.outfit.school_uniform"), FText::GetEmpty()).ToString());
	Game->bUnlockAllOutfitsOverride = false;
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestFalse(TEXT("Locked selection cannot be equipped"), Equip->GetIsEnabled());
	TestTrue(TEXT("Locked state has localized explanation"), !Status->GetText().IsEmpty());
	if (bRender) TestNotNull(TEXT("A locked outfit may still be tried on"), PreviewTexture());
	TestEqual(TEXT("Previewing a locked outfit leaves the save untouched"), Game->SelectedOutfitId, FName(TEXT("Maid")));
	Game->UnlockedOutfitIds.Add(TEXT("SchoolUniform"));
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestTrue(TEXT("New unlock enables equip without reopening"), Equip->GetIsEnabled());
	// Generic controller has no wardrobe session: failed apply must be visible and reset on reopening.
	Equip->OnClicked.Broadcast();
	TestEqual(TEXT("Rejected apply reports localized failure"), Status->GetText().ToString(),
		Game->ResolveLocalizedText(TEXT("ui.wardrobe.apply_failed"), FText::GetEmpty()).ToString());
	Panel->OpenWardrobe();
	TestEqual(TEXT("Reopening clears prior failure"), Status->GetText().ToString(),
		Game->ResolveLocalizedText(TEXT("ui.wardrobe.equipped"), FText::GetEmpty()).ToString());
	Game->bUnlockAllOutfitsOverride = true;
	Panel->RefreshWardrobe();
	RaincoatButton->OnClicked.Broadcast();
	TestTrue(TEXT("Seventh outfit enables equip"), Equip->GetIsEnabled());
	TestEqual(TEXT("Raincoat selection updates the outfit name"), SelectedName->GetText().ToString(),
		Game->ResolveLocalizedText(TEXT("ui.wardrobe.outfit.raincoat"), FText::GetEmpty()).ToString());
	Game->bUnlockAllOutfitsOverride = false;
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestFalse(TEXT("An unowned raincoat cannot be equipped"), Equip->GetIsEnabled());
	Game->UnlockedOutfitIds.Add(TEXT("Raincoat"));
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestTrue(TEXT("Raincoat unlock enables equip without reopening"), Equip->GetIsEnabled());
	Game->bUnlockAllOutfitsOverride = true;
	Panel->RefreshWardrobe();
	SciFiSuitButton->OnClicked.Broadcast();
	TestTrue(TEXT("Eighth outfit enables equip"), Equip->GetIsEnabled());
	TestEqual(TEXT("Sci-fi suit selection updates the outfit name"), SelectedName->GetText().ToString(),
		Game->ResolveLocalizedText(TEXT("ui.wardrobe.outfit.scifi_suit"), FText::GetEmpty()).ToString());
	// WidgetTree stops at nested user widgets. Outfit textures belong inside the individual cards only.
	Panel->WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		const auto* Image = Cast<UImage>(Widget);
		const UObject* Texture = Image ? Image->GetBrush().GetResourceObject() : nullptr;
		TestFalse(TEXT("No duplicate outfit illustration outside the grid cards"),
			Texture && Texture->GetName().StartsWith(TEXT("T_UIOutfit_")));
	});
	Game->bUnlockAllOutfitsOverride = false;
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestFalse(TEXT("An unowned sci-fi suit cannot be equipped"), Equip->GetIsEnabled());
	Game->UnlockedOutfitIds.Add(TEXT("SciFiSuit"));
	Game->OnOutfitUnlocksChanged.Broadcast();
	TestTrue(TEXT("Sci-fi suit unlock enables equip without reopening"), Equip->GetIsEnabled());
	Game->bUnlockAllOutfitsOverride = true;
	Panel->RefreshWardrobe();
	const FName ThirdRow[] = {TEXT("SeaplanePilot"), TEXT("StarWitch"), TEXT("DeepSeaDiver")};
	const FName ThirdRowKeys[] = {TEXT("ui.wardrobe.outfit.seaplane_pilot"), TEXT("ui.wardrobe.outfit.star_witch"),
		TEXT("ui.wardrobe.outfit.deep_sea_diver")};
	for (int32 Column = 0; Column < UE_ARRAY_COUNT(ThirdRow); ++Column)
	{
		auto* Card = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(8 + Column));
		if (!TestNotNull(TEXT("Third row has a card"), Card)) return false;
		auto* Slot = Cast<UUniformGridSlot>(Card->Slot);
		if (!TestNotNull(TEXT("Third row has a grid slot"), Slot)) return false;
		TestEqual(TEXT("New outfits are in row three"), Slot->GetRow(), 2);
		TestEqual(TEXT("New outfits follow concept order"), Slot->GetColumn(), Column);
		TestEqual(TEXT("Card shows the intended outfit"), Card->GetOutfitId(), ThirdRow[Column]);
		Card->TakeWidget();
		auto* Button = Card->WidgetTree->FindWidget<UButton>(TEXT("OutfitCardButton"));
		if (!TestNotNull(TEXT("Third row is selectable"), Button)) return false;
		Button->OnClicked.Broadcast();
		TestTrue(TEXT("New outfit can be equipped with the override"), Equip->GetIsEnabled());
		TestEqual(TEXT("Selected outfit uses its own name"), SelectedName->GetText().ToString(),
			Game->ResolveLocalizedText(ThirdRowKeys[Column], FText::GetEmpty()).ToString());
		Game->bUnlockAllOutfitsOverride = false;
		Game->OnOutfitUnlocksChanged.Broadcast();
		TestFalse(TEXT("Without the override, unowned outfits cannot be equipped"), Equip->GetIsEnabled());
		Game->bUnlockAllOutfitsOverride = true;
		Game->OnOutfitUnlocksChanged.Broadcast();
	}
	auto* DiverCard = CastChecked<UOutfitCardGPT63Astra>(Grid->GetChildAt(10));
	TestEqual(TEXT("Trying on clothes has not equipped any outfit"), Game->SelectedOutfitId, FName(TEXT("Maid")));
	Panel->SetVisibility(ESlateVisibility::Collapsed);
	TestFalse(TEXT("Closing drops the preview world"), Panel->Preview.IsValid());
	TestNull(TEXT("Closing releases the render target"), PreviewTexture());
	Panel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Panel->OpenWardrobe();
	TestEqual(TEXT("Reopening selects the equipped outfit"), Panel->SelectedOutfitId, FName(TEXT("Maid")));
	if (bRender) TestNotNull(TEXT("Reopening recreates the preview"), PreviewTexture());
	DiverCard->WidgetTree->FindWidget<UButton>(TEXT("OutfitCardButton"))->OnClicked.Broadcast();
	FinishPreview();
	for (const ETunaSweeperItemTextLanguage Language : {
		ETunaSweeperItemTextLanguage::Korean, ETunaSweeperItemTextLanguage::English, ETunaSweeperItemTextLanguage::Japanese,
		ETunaSweeperItemTextLanguage::SimplifiedChinese, ETunaSweeperItemTextLanguage::TraditionalChinese, ETunaSweeperItemTextLanguage::Russian})
	{
		Game->SetCurrentTextLanguage(Language,false);
		auto* Title = Cast<UTextBlock>(Panel->WidgetTree->FindWidget(TEXT("WardrobeTitle")));
		TestEqual(TEXT("Title refreshes with language changes"), Title->GetText().ToString(),
			Game->ResolveLocalizedText(TEXT("ui.wardrobe.title"),FText::GetEmpty()).ToString());
		for (int32 Index=0; Index<Grid->GetChildrenCount(); ++Index)
		{
			auto* Card = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(Index));
			if (!TestNotNull(TEXT("Every slot has an outfit card"), Card)) return false;
			Card->TakeWidget();
			auto* Name = Cast<UTextBlock>(Card->WidgetTree->FindWidget(TEXT("OutfitCardName")));
			TestTrue(TEXT("Every outfit name is translated"), Name && !Name->GetText().IsEmpty());
			auto* Icon = Card->WidgetTree->FindWidget<UImage>(TEXT("OutfitCardPortrait"));
			const UObject* Texture = Icon ? Icon->GetBrush().GetResourceObject() : nullptr;
			if (!TestTrue(TEXT("Each garment card displays its own icon"), Texture &&
				Icon->GetVisibility() == ESlateVisibility::HitTestInvisible &&
				Texture->GetName() == FString(TEXT("T_UIOutfit_")) + Card->GetOutfitId().ToString())) return false;
			auto* IconSlot = Cast<UCanvasPanelSlot>(Icon->Slot);
			TestTrue(TEXT("Each icon has a square slot in the editable card"), IconSlot &&
				IconSlot->GetSize().X > 0 && IconSlot->GetSize().X == IconSlot->GetSize().Y);
			auto* Selection = Cast<UImage>(Card->WidgetTree->FindWidget(TEXT("OutfitCardSelection")));
			TestTrue(TEXT("Only the selected outfit is highlighted"), Selection &&
				Selection->GetVisibility() == (Card == DiverCard ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden));
			if (Index >= 8 && Name)
			{
				TestEqual(TEXT("Third row names resolve in every supported language"), Name->GetText().ToString(),
					Game->ResolveLocalizedText(ThirdRowKeys[Index - 8], FText::GetEmpty()).ToString());
			}
		}
		auto* RaincoatName = Cast<UTextBlock>(RaincoatCard->WidgetTree->FindWidget(TEXT("OutfitCardName")));
		if (!TestNotNull(TEXT("Raincoat name label exists"), RaincoatName)) return false;
		TestEqual(TEXT("Raincoat label resolves in each supported language"), RaincoatName->GetText().ToString(),
			Game->ResolveLocalizedText(TEXT("ui.wardrobe.outfit.raincoat"), FText::GetEmpty()).ToString());
		auto* SciFiSuitName = Cast<UTextBlock>(SciFiSuitCard->WidgetTree->FindWidget(TEXT("OutfitCardName")));
		if (!TestNotNull(TEXT("Sci-fi suit name label exists"), SciFiSuitName)) return false;
		TestEqual(TEXT("Sci-fi suit label resolves in each supported language"), SciFiSuitName->GetText().ToString(),
			Game->ResolveLocalizedText(TEXT("ui.wardrobe.outfit.scifi_suit"), FText::GetEmpty()).ToString());
		TestEqual(TEXT("The selected name follows language changes"), SelectedName->GetText().ToString(),
			Game->ResolveLocalizedText(ThirdRowKeys[2], FText::GetEmpty()).ToString());
		if (bRender && FParse::Param(FCommandLine::Get(), TEXT("WardrobeUIPreview")))
		{
#if WITH_EDITOR
			FAssetCompilingManager::Get().FinishAllCompilation();
#endif
			const FString Directory = FPaths::ProjectSavedDir() / TEXT("WardrobePreview");
			IFileManager::Get().MakeDirectory(*Directory,true);
			FWidgetRenderer Renderer(true);
			for (FIntPoint Size : {FIntPoint(1280,720), FIntPoint(1920,1080), FIntPoint(2560,1080), FIntPoint(960,540)})
			{
				ListScroll->SetScrollOffset(0.0f);
				// Slate handles gamma. Reuse a linear target for the ScaleBox layout passes.
				const FVector2D DrawSize(Size.X, Size.Y);
				auto* Target = FWidgetRenderer::CreateTargetFor(DrawSize, TF_Bilinear, false);
				if (!TestNotNull(TEXT("Panel render target exists"),Target)) return false;
				for (int32 Frame = 0; Frame < 3; ++Frame)
					Renderer.DrawWidget(Target, Slate, DrawSize, 0.f);
				const FVector2D PanelSize = Panel->GetCachedGeometry().GetAbsoluteSize();
				TestTrue(TEXT("Wardrobe fills both dimensions of the viewport"),
					FMath::IsNearlyEqual(PanelSize.X, static_cast<double>(Size.X), 1.0) &&
					FMath::IsNearlyEqual(PanelSize.Y, static_cast<double>(Size.Y), 1.0));
				TestTrue(TEXT("Wardrobe begins at the viewport origin"), Panel->GetCachedGeometry().GetAbsolutePosition().IsNearlyZero(1.0));
				const auto& PreviewGeometry = Portrait->GetCachedGeometry();
				const FVector2D PreviewSize = PreviewGeometry.GetAbsoluteSize();
				const FVector2D PreviewTop = PreviewGeometry.GetAbsolutePosition();
				TestTrue(TEXT("The full portrait sits to the right of the grid at its original aspect ratio"),
					PreviewSize.Y > Size.Y * .8 && FMath::IsNearlyEqual(PreviewSize.X, PreviewSize.Y * 9.0 / 16.0, 1.0) &&
					PreviewTop.X > Size.X * .56 && PreviewTop.Y >= -1.0 && PreviewTop.Y + PreviewSize.Y <= Size.Y + 1.0);
				const FGeometry& ScrollGeometry = ListScroll->GetCachedGeometry();
				for (int32 Index = 0; Index < Grid->GetChildrenCount(); ++Index)
				{
					auto* Card = Cast<UOutfitCardGPT63Astra>(Grid->GetChildAt(Index));
					auto* Icon = Card->WidgetTree->FindWidget<UImage>(TEXT("OutfitCardPortrait"));
					const FGeometry& CardGeometry = Card->GetCachedGeometry();
					const FVector2D CardTop = ScrollGeometry.AbsoluteToLocal(CardGeometry.GetAbsolutePosition());
					const FVector2D CardBottom = ScrollGeometry.AbsoluteToLocal(CardGeometry.LocalToAbsolute(CardGeometry.GetLocalSize()));
					TestTrue(TEXT("The entire collection is visible without scrolling"),
						CardTop.Y >= -1.0f && CardBottom.Y <= ScrollGeometry.GetLocalSize().Y + 1.0f);
					const FGeometry& IconGeometry = Icon->GetCachedGeometry();
					const FVector2D IconSize = IconGeometry.GetAbsoluteSize();
					TestTrue(TEXT("Every garment renders as a square"), IconSize.X > 0 && FMath::IsNearlyEqual(IconSize.X, IconSize.Y, 1.0));
					const FVector2D IconBottom = IconGeometry.LocalToAbsolute(IconGeometry.GetLocalSize());
					TestTrue(TEXT("The right side of the room stays clear of clothing icons"), IconBottom.X <= Size.X * .60);
					auto* Label = Cast<UTextBlock>(Card->WidgetTree->FindWidget(TEXT("OutfitCardName")));
					TestTrue(TEXT("Localized outfit names fit their own card width"), Label &&
						Label->GetDesiredSize().X <= Card->GetCachedGeometry().GetLocalSize().X + 1.0f);
					TestTrue(TEXT("Outfit labels sit below their garment"), Label &&
						IconBottom.Y <= Label->GetCachedGeometry().GetAbsolutePosition().Y + 1.0);
				}
				for (UWidget* Control : {static_cast<UWidget*>(SelectedName), static_cast<UWidget*>(Equip),
					Panel->WidgetTree->FindWidget(TEXT("WardrobeCloseButton"))})
				{
					if (!TestNotNull(TEXT("Fullscreen control exists"), Control)) return false;
					const FGeometry& Geometry = Control->GetCachedGeometry();
					const FVector2D Top = Geometry.GetAbsolutePosition();
					const FVector2D Bottom = Geometry.LocalToAbsolute(Geometry.GetLocalSize());
					TestTrue(TEXT("Selected name and actions remain inside the viewport"), Top.X >= -1 && Top.Y >= -1 &&
						Bottom.X <= Size.X + 1 && Bottom.Y <= Size.Y + 1);
				}
				const auto ReadPanel = [&](TArray<FColor>& Pixels)
				{
					Renderer.DrawWidget(Target, Slate, DrawSize, 0.f);
					FlushRenderingCommands();
					FReadSurfaceDataFlags Flags;
					Flags.SetLinearToGamma(false);
					return Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags) && Pixels.Num() == Size.X * Size.Y;
				};
				const auto SavePanel = [&](const FString& File, const TArray<FColor>& Pixels)
				{
					TArray64<uint8> Png;
					FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
					return FFileHelper::SaveArrayToFile(Png, *(Directory / File));
				};
				TArray<FColor> PanelPixels;
				if (Language == ETunaSweeperItemTextLanguage::Korean && Size == FIntPoint(1280,720))
				{
					// Verify compositing in Slate as well as the underlying scene capture.
					TArray<FColor> RoomOnly;
					Portrait->SetVisibility(ESlateVisibility::Hidden);
					if (!TestTrue(TEXT("Room reference reads"), ReadPanel(RoomOnly))) return false;
					Portrait->SetVisibility(ESlateVisibility::HitTestInvisible);
					TSet<uint32> Captures;
					for (UWidget* Child : Grid->GetAllChildren())
					{
						auto* Card = CastChecked<UOutfitCardGPT63Astra>(Child);
						Card->WidgetTree->FindWidget<UButton>(TEXT("OutfitCardButton"))->OnClicked.Broadcast();
						FinishPreview();
						const FString Id = Card->GetOutfitId().ToString();
						auto* Scene = PreviewTexture();
						if (!TestNotNull(Id + TEXT(" has a live texture"), Scene)) return false;
						TArray<FColor> Raw;
						if (!TestTrue(Id + TEXT(" capture reads"), Scene->GameThread_GetRenderTargetResource()->ReadPixels(Raw))) return false;
						int32 Opaque = 0;
						bool bCropped = false;
						for (int32 Pixel = 0; Pixel < Raw.Num(); ++Pixel)
						{
							if (Raw[Pixel].A > 127) continue; // Inverse opacity before the UI material.
							++Opaque;
							const int32 X = Pixel % Scene->SizeX, Y = Pixel / Scene->SizeX;
							bCropped |= X < 8 || X >= Scene->SizeX - 8 || Y < 8 || Y >= Scene->SizeY - 8;
						}
						TestTrue(Id + TEXT(" renders a full figure over transparency"),
							!bCropped && Opaque > Raw.Num() / 10 && Opaque < Raw.Num() / 2);
						Captures.Add(FCrc::MemCrc32(Raw.GetData(), Raw.Num() * sizeof(FColor)));
						if (!TestTrue(Id + TEXT(" composite reads"), ReadPanel(PanelPixels))) return false;
						int32 Changed = 0;
						for (int32 Y = 0; Y < Size.Y; ++Y)
						{
							for (int32 X = Size.X * 3 / 5; X < Size.X; ++X)
							{
								const int32 Pixel = X + Y * Size.X;
								if (PanelPixels[Pixel] != RoomOnly[Pixel]) ++Changed;
							}
						}
						TestTrue(Id + TEXT(" is visible in the room without an opaque background"),
							Changed > RoomOnly.Num() / 24 && Changed < RoomOnly.Num() / 5);
						TestTrue(Id + TEXT(" preview writes"), SavePanel(TEXT("Fitting_") + Id + TEXT(".png"), PanelPixels));
					}
					TestEqual(TEXT("Every selection produces a different capture"), Captures.Num(), Grid->GetChildrenCount());
				}
				DiverCard->WidgetTree->FindWidget<UButton>(TEXT("OutfitCardButton"))->OnClicked.Broadcast();
				TestTrue(TEXT("The last outfit remains equipable"), Equip->GetIsEnabled());
				TestTrue(TEXT("Panel preview writes"), ReadPanel(PanelPixels) &&
					SavePanel(FString::Printf(TEXT("Panel_%d_%dx%d_Garments.png"),
						static_cast<int32>(Language), Size.X, Size.Y), PanelPixels));
			}
		}
	}
	Panel->SetVisibility(ESlateVisibility::Collapsed);
	return true;
}
#endif
