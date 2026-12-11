#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Animation/SkeletalMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/TunaSweeperIntroMenuWidget.h"
#include "Widgets/SViewport.h"

namespace
{
	class FCheckTitleBackdrop : public IAutomationLatentCommand
	{
		FAutomationTestBase& Test;
		double Started = 0;
		double Next = 0;
		int32 Step = 0;
		TWeakObjectPtr<UObject> FirstTexture;
		TWeakObjectPtr<UMaterialParameterCollectionInstance> TransferLight;
		TWeakObjectPtr<UMeshComponent> TransferTrail;

		float TransferSeconds() const
		{
			float Value = -1.f;
			if (TransferLight.IsValid())
				TransferLight->GetScalarParameterValue(FName(TEXT("TransferSeconds")), Value);
			return Value;
		}

		void Capture(UGameViewportClient* Client, const TCHAR* Name)
		{
			TArray<FColor> Pixels;
			FIntVector Size = FIntVector::ZeroValue;
			auto View = Client->GetGameViewportWidget();
			if (!View || !FSlateApplication::Get().TakeScreenshot(View.ToSharedRef(), Pixels, Size)) return;
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name));
		}
	public:
		explicit FCheckTitleBackdrop(FAutomationTestBase& InTest) : Test(InTest) {}
		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (!Started) Started = Now;
			if (Now - Started > 65) { Test.AddError(TEXT("Title snapshot PIE timed out")); return true; }
			if (Now < Next || !GEditor->PlayWorld) return false;
			auto* World = GEditor->PlayWorld.Get();
			auto* Client = World->GetGameViewport();
			TArray<UUserWidget*> Menus;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Menus, UTunaSweeperIntroMenuWidget::StaticClass(), true);
			if (!Client || Menus.IsEmpty()) return false;
			TActorIterator<ASkeletalMeshActor> Face(World);
			auto* Player = World->GetFirstPlayerController();
			if (!Test.TestTrue(TEXT("Title face and controller present"), Face && Player)) return true;
			auto CheckCharacter = [&](bool bHidden)
			{
				auto* Body = Face->GetAttachParentActor();
				Test.TestNotNull(TEXT("Face attached to title body"), Body);
				Test.TestEqual(TEXT("Body hidden only during capture"), Player->HiddenActors.Contains(Body), bHidden);
				Test.TestEqual(TEXT("Face hidden only during capture"), Player->HiddenActors.Contains(*Face), bHidden);
			};
			auto* Tree = Menus[0]->WidgetTree.Get();
			auto Find = [Tree](FName Name)
			{
				UWidget* Result = nullptr;
				Tree->ForEachWidgetAndDescendants([&](UWidget* W){ if (W->GetFName() == Name) Result = W; });
				return Result;
			};
			auto Click = [&](FName Name)
			{
				auto* Button = Cast<UButton>(Find(Name));
				if (Test.TestNotNull(Name.ToString(), Button)) Button->OnClicked.Broadcast();
			};
			auto* Image = Cast<UImage>(Find(TEXT("TitleSnapshot")));
			if (!Test.TestNotNull(TEXT("Snapshot layer"), Image)) return true;
			auto CheckFrozen = [&]()
			{
				Test.TestTrue(TEXT("World draw stopped"), Client->bDisableWorldRendering);
				Test.TestTrue(TEXT("Snapshot visible"), Image->IsVisible());
				auto* Texture = Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
				Test.TestTrue(TEXT("Small scene capture"), Texture && Texture->GetSizeX() == 128);
			};
			auto CheckLive = [&]()
			{
				CheckCharacter(false);
				Test.TestEqual(TEXT("Title DOF median filter"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.PostfilterMethod"))->GetInt(), 1);
				Test.TestEqual(TEXT("Title DOF accumulation"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.AccumulatorQuality"))->GetInt(), 1);
				Test.TestEqual(TEXT("Title DOF rings"), IConsoleManager::Get().FindConsoleVariable(TEXT("r.DOF.Gather.RingCount"))->GetInt(), 5);
				Test.TestFalse(TEXT("World draw restored"), Client->bDisableWorldRendering);
				Test.TestFalse(TEXT("Snapshot released"), Image->IsVisible() || Image->GetBrush().GetResourceObject());
			};
			if (Step == 1 && TransferSeconds() < .45f)
			{
				if (Now - Started < 15.) return false;
				Test.AddError(TEXT("Title transfer light did not start"));
				return true;
			}
			Next = Now + 1.2;
			switch (Step++)
			{
			case 0:
			{
				CheckLive();
				auto* Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Effects/TitleTransfer/MPC_TitleTransfer.MPC_TitleTransfer"));
				if (!Test.TestNotNull(TEXT("Title transfer lighting collection"), Collection)) return true;
				TransferLight = World->GetParameterCollectionInstance(Collection);
				Next = Now;
				if (auto* Material = Face->GetSkeletalMeshComponent()->GetMaterial(0))
				{
					Test.TestEqual(TEXT("Face starts with transfer material"), Material->GetMaterial()->GetName(), FString(TEXT("M_TransferFace")));
					Test.TestTrue(TEXT("Face reveals through its material mask"), Material->GetBlendMode() == BLEND_Masked);
				}
				else Test.AddError(TEXT("Missing title face material"));
				Test.TestTrue(TEXT("Title leaf cursor is installed"), Client->GetIsUsingSoftwareCursorWidgets() &&
					Client->HasSoftwareCursor(EMouseCursor::Default) &&
					Client->GetSoftwareCursorWidget(EMouseCursor::Hand) == Client->GetSoftwareCursorWidget(EMouseCursor::Default));
				break;
			}
			case 1:
			{
				auto* Body = Face->GetAttachParentActor();
				if (!Body) return true;
				auto* Cubes = Body->FindComponentByClass<UInstancedStaticMeshComponent>();
				if (!Test.TestNotNull(TEXT("Title cubes present mid-transfer"), Cubes)) return true;
				// The snapshot hides the body actor, so the trail must belong to it too.
				for (UMeshComponent* Mesh : TInlineComponentArray<UMeshComponent*>(Body))
				{
					const auto* Material = Mesh->GetMaterial(0);
					if (Material && Material->GetFName() == TEXT("M_TransferTrail"))
					{
						TransferTrail = Mesh;
						break;
					}
				}
				Test.TestTrue(TEXT("Transfer trail is visible on the body actor"), TransferTrail.IsValid() && TransferTrail->IsVisible());
				Test.TestTrue(TEXT("Surface and cubes render together"), Face->GetSkeletalMeshComponent()->IsVisible() && Cubes->IsVisible());
				if (!Test.TestTrue(TEXT("Per-cube opacity data"), Cubes->NumCustomDataFloats > 0)) return true;
				int32 Visible = 0;
				for (int32 I = 0; I < Cubes->PerInstanceSMCustomData.Num(); I += Cubes->NumCustomDataFloats)
					if (Cubes->PerInstanceSMCustomData[I] > .01f) ++Visible;
				Test.TestTrue(TEXT("Only the assembling region contains cubes"), Visible > 0 && Visible < Cubes->GetInstanceCount() / 2);
				Capture(Client, TEXT("TitleTransferPIE.png"));
				Click(TEXT("SettingsButton"));
				CheckCharacter(true);
				Test.TestTrue(TEXT("Transfer light excluded from snapshot"), TransferSeconds() < 0.f);
				break;
			}
			case 2:
				CheckFrozen();
				Test.TestTrue(TEXT("Light restored after snapshot"), TransferSeconds() > 0.f);
				Capture(Client, TEXT("TitleSettingsPIE.png"));
				FirstTexture = Image->GetBrush().GetResourceObject();
				Click(TEXT("SettingsInterfaceTabButton"));
				break;
			case 3:
				CheckFrozen();
				Test.TestTrue(TEXT("Tabs reuse capture"), FirstTexture.Get() == Image->GetBrush().GetResourceObject());
				Click(TEXT("BackFromSettingsButton"));
				break;
			case 4:
				CheckLive();
				if (TunaSweeperBuildFlavor::IsDemo()) return true;
				Click(TEXT("SlotSelectButton"));
				CheckCharacter(true);
				Click(TEXT("SaveSlot1Button"));
				break;
			case 5:
				CheckFrozen();
				Capture(Client, TEXT("TitleSlotsPIE.png"));
				Click(TEXT("BackToMainMenuButton"));
				break;
			default:
				CheckLive();
				Test.TestFalse(TEXT("Spark mesh released after transfer"), TransferTrail.IsValid());
				Test.TestTrue(TEXT("Transfer light retired after cooling"), TransferSeconds() < 0.f);
				Capture(Client, TEXT("TitleEdges.png"));
				if (auto* Material = Face->GetSkeletalMeshComponent()->GetMaterial(0))
				{
					Test.TestEqual(TEXT("Transfer restores the blinking face"), Material->GetMaterial()->GetName(), FString(TEXT("M_BlinkToon")));
				}
				else Test.AddError(TEXT("Missing restored face material"));
				// A back action before the next scene draw must cancel the pending capture.
				Click(TEXT("SlotSelectButton"));
				Click(TEXT("BackToMainMenuButton"));
				CheckLive();
				return true;
			}
			return false;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleBackdropTest, "TunaSweeper.UI.Title.SnapshotPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitleBackdropTest::RunTest(const FString&)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/IntroMap.umap"), false, true)) return false;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckTitleBackdrop(*this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
	{
		TestFalse(TEXT("Title PIE ended"), GEditor->PlayWorld != nullptr);
		for (const TCHAR* Name : { TEXT("r.DOF.Gather.PostfilterMethod"), TEXT("r.DOF.Gather.AccumulatorQuality"), TEXT("r.DOF.Gather.RingCount") })
		{
			const auto* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			TestFalse(Name, (Variable->GetFlags() & ECVF_SetByMask) == ECVF_SetByTemp);
		}
	}, 0.5f));
	return true;
}
#endif
