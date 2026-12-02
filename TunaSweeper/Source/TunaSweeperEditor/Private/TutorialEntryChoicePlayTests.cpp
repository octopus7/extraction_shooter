#if WITH_DEV_AUTOMATION_TESTS

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/BackgroundBlur.h"
#include "Components/BoxComponent.h"
#include "Components/Button.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/SpringArmComponent.h"
#include "ImageUtils.h"
#include "Input/HittestGrid.h"
#include "Interaction/TutorialEntryKiosk.h"
#include "Interaction/TunaSweeperInteractableComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/WidgetPath.h"
#include "Misc/AutomationTest.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/Astra/TutorialChoiceGPT62Astra.h"
#include "UI/TunaSweeperDialogueWidget.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "Widgets/SWindow.h"

namespace TutorialChoicePlay
{
	template<typename T>
	T* VisibleWidget(UWorld* World)
	{
		for (TObjectIterator<T> It; It; ++It)
			if (It->GetWorld() == World && It->IsInViewport()) return *It;
		return nullptr;
	}

	void PressKey(UUserWidget& Widget, FKey Key)
	{
		const TSharedRef<SWidget> SlateWidget = Widget.TakeWidget();
		SlateWidget->OnKeyDown(SlateWidget->GetCachedGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
	}

	bool ClickButton(UButton* Button)
	{
		if (!Button) return false;
		const TSharedPtr<SWindow> Window = Button->GetWorld()->GetGameViewport()->GetWindow();
		if (!Window) return false;
		auto& Slate = FSlateApplication::Get();
		const FGeometry& Geometry = Button->GetCachedGeometry();
		const FVector2D At = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
		const FWidgetPath Path(Window->GetHittestGrid().GetBubblePath(At, Slate.GetCursorRadius(), false, 0));
		if (!Path.IsValid() || !Path.ContainsWidget(&Button->TakeWidget().Get())) return false;
		const TSet<FKey> Down{EKeys::LeftMouseButton}, Up;
		Slate.RoutePointerMoveEvent(Path, FPointerEvent(FSlateApplication::CursorPointerIndex, At, At, Up, EKeys::Invalid, 0, FModifierKeysState()), false);
		Slate.RoutePointerDownEvent(Path, FPointerEvent(FSlateApplication::CursorPointerIndex, At, At, Down, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		Slate.RoutePointerUpEvent(Path, FPointerEvent(FSlateApplication::CursorPointerIndex, At, At, Up, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		return true;
	}

	bool CaptureChoice(UUserWidget& Choice)
	{
		auto& Slate = FSlateApplication::Get();
		const TSharedRef<SWidget> Surface = Choice.TakeWidget();
		const auto Window = Choice.GetWorld()->GetGameViewport()->GetWindow();
		if (!Window || Slate.FindWidgetWindow(Surface) != Window) return false;
		TArray<FColor> Pixels;
		FIntVector Size(0, 0, 0);
		// Capture the full-screen choice's rectangle in its own PIE window, including the scene and HUD.
		if (!Slate.TakeScreenshot(Surface, Pixels, Size) || Pixels.Num() != Size.X * Size.Y) return false;
		for (FColor& Pixel : Pixels) Pixel.A = 255;
		return FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("TutorialChoice.png")), FImageView(Pixels.GetData(), Size.X, Size.Y));
	}

	class FRun : public IAutomationLatentCommand
	{
	public:
		FRun(FAutomationTestBase& InTest, const FString& InCase) : Test(InTest), Case(InCase) {}
		bool Update() override
		{
			if (FPlatformTime::Seconds() - Started > 65.)
			{
				Test.AddError(FString::Printf(TEXT("Timed out during %s, stage %d"), *Case, int32(Stage)));
				return true;
			}
			UWorld* World = GEditor->PlayWorld;
			auto* PC = World ? Cast<ATunaSweeperPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Pawn = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
			if (!Pawn || !World->HasBegunPlay()) return false;
			auto* Game = World->GetGameInstance<UTunaSweeperGameInstance>();
			auto* Choice = VisibleWidget<UTutorialChoiceGPT62Astra>(World);
			if (Stage == EStage::Travelling)
			{
				if (!ATutorialEntryKiosk::IsTutorialWorld(World)) return false;
				Test.TestTrue(TEXT("Arrival records the visit"), Game->IsScenarioProgressFlagSet(TEXT("tutorial.facility.visited")));
				Test.TestNull(TEXT("Travel removes the previous choice and blur"), Choice);
				Test.TestFalse(TEXT("The new controller has no choice look lock"), PC->IsLookInputIgnored());
				return true;
			}
			if (auto* Dialogue = VisibleWidget<UTunaSweeperDialogueWidget>(World))
			{
				PressKey(*Dialogue, EKeys::Enter);
				return false;
			}
			if (Stage == EStage::Approach)
			{
				if (PC->IsDialogueSequenceActive() || PC->IsMoveInputIgnored()) return false;
				TActorIterator<ATutorialEntryKiosk> It(World);
				if (!Test.TestTrue(TEXT("The base contains the tutorial kiosk"), bool(It))) return true;
				Kiosk = *It;
				auto* Passage = Cast<UBoxComponent>(Kiosk->GetDefaultSubobjectByName(TEXT("OfferPassage")));
				if (!Test.TestNotNull(TEXT("The kiosk has its offer volume"), Passage)) return true;
				Game->MarkScenarioProgressFlag(Game->GetSubsystem<UTunaSweeperScenarioSubsystem>()->GetBaseMoleIntroductionFlag(), false);
				Pawn->SetActorLocation(Passage->GetComponentLocation(), false, nullptr, ETeleportType::TeleportPhysics);
				Stage = EStage::Prompt;
				return false;
			}
			if (Stage == EStage::Prompt)
			{
				if (!Choice) return false;
				auto* Panel = Choice->GetWidgetFromName(TEXT("ChoicePanel"));
				auto* Blur = Cast<UBackgroundBlur>(Choice->GetWidgetFromName(TEXT("WorldBlur")));
				if (!Test.TestNotNull(TEXT("The compiled choice contains the background blur"), Blur) || !Panel) return true;
				const FSlateRect Frame = Choice->GetCachedGeometry().GetRenderBoundingRect();
				const FSlateRect Front = Panel->GetCachedGeometry().GetRenderBoundingRect();
				if (Front.IsEmpty() || Frame.IsEmpty()) return false;
				const FSlateRect Back = Blur->GetCachedGeometry().GetRenderBoundingRect();
				Test.TestTrue(TEXT("Blur covers the whole player screen"), Frame.GetTopLeft().Equals(Back.GetTopLeft(), 1) && Frame.GetBottomRight().Equals(Back.GetBottomRight(), 1));
				Test.TestTrue(TEXT("Prompt is centered in both dimensions"), Frame.GetCenter().Equals(Front.GetCenter(), 1));
				Test.TestTrue(TEXT("Blur is visible and passes pointer input"), Blur->GetBlurStrength() > 0 && Blur->GetVisibility() == ESlateVisibility::HitTestInvisible);
				Stage = EStage::Aim;
				return false;
			}
			if (Stage == EStage::Aim)
			{
				if (!Test.TestNotNull(TEXT("The choice remains visible during the modal checks"), Choice)) return true;
				if (FParse::Param(FCommandLine::Get(), TEXT("TutorialChoiceCapture")) && Case == TEXT("DeclineAndReenter") &&
					!Test.TestTrue(TEXT("Captured the full-screen choice in its owning PIE window"), CaptureChoice(*Choice))) return true;
				Facing = Pawn->GetActorRotation();
				const FVector Target = Facing.RotateVector(FVector::RightVector) * 1200.;
				Pawn->SetAimWorldPoint(Pawn->GetActorLocation() + Target);
				auto* Boom = Pawn->FindComponentByClass<USpringArmComponent>();
				if (!Test.TestNotNull(TEXT("Character camera boom"), Boom)) return true;
				// Start from a panned camera and an unsettled aim to expose independent pawn-tick polling.
				Boom->TargetOffset += FVector(35, -45, 0);
				CameraOffset = Boom->TargetOffset;
				PC->ApplyDefaultGameInputMode();
				Stage = EStage::Answer;
				return false;
			}
			if (Stage == EStage::Answer)
			{
				if (!Test.TestNotNull(TEXT("The prompt survives input-mode refresh"), Choice)) return true;
				Test.TestTrue(TEXT("Movement and look remain blocked"), PC->IsMoveInputIgnored() && PC->IsLookInputIgnored());
				Test.TestTrue(TEXT("Pending aim cannot turn the character"), Pawn->GetActorRotation().Equals(Facing, .001));
				Test.TestTrue(TEXT("Cursor tracking cannot pan the camera"), Pawn->FindComponentByClass<USpringArmComponent>()->TargetOffset.Equals(CameraOffset, .001));
				if (Case == TEXT("Accept"))
				{
					PressKey(*Choice, EKeys::Enter);
					Test.TestTrue(TEXT("Accept hands input to the entry dialogue"), PC->IsDialogueSequenceActive());
					Stage = EStage::Dialogue;
				}
				else if (Case == TEXT("DeclineAndReenter"))
				{
					if (!Test.TestTrue(TEXT("Mouse click reaches the authored No button"), ClickButton(Cast<UButton>(Choice->GetWidgetFromName(TEXT("NoButton")))))) return true;
					Stage = EStage::Reenter;
				}
				else
				{
					PC->SetIgnoreLookInput(true);
					Choice->RemoveFromParent();
					Test.TestFalse(TEXT("External removal releases the choice movement lock"), PC->IsMoveInputIgnored());
					Kiosk->Destroy();
					Test.TestTrue(TEXT("Dismissal preserves an independent look lock"), PC->IsLookInputIgnored());
					PC->SetIgnoreLookInput(false);
					Stage = EStage::Dismissed;
				}
				return false;
			}
			if (Stage == EStage::Dialogue)
			{
				Stage = EStage::Travelling;
				return false;
			}
			Test.TestNull(TEXT("The prompt and blur were removed"), Choice);
			Test.TestTrue(TEXT("Gameplay move and look controls resume"), !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored());
			Test.TestEqual(TEXT("Only an explicit refusal records the skip"), Game->IsScenarioProgressFlagSet(TEXT("tutorial.facility.skipped")), Stage == EStage::Reenter);
			if (Stage == EStage::Dismissed) return true;
			auto* Interaction = Kiosk->FindComponentByClass<UTunaSweeperInteractableComponent>();
			Pawn->SetActorLocation(Interaction->GetComponentLocation() + FVector(40, 0, 45), false, nullptr, ETeleportType::TeleportPhysics);
			if (!Test.TestTrue(TEXT("Kiosk interaction can re-enter after declining"), Interaction->RequestInteraction(Pawn))) return true;
			Stage = EStage::Travelling;
			return false;
		}
	private:
		enum class EStage { Approach, Prompt, Aim, Answer, Reenter, Dialogue, Travelling, Dismissed };
		EStage Stage = EStage::Approach;
		FAutomationTestBase& Test;
		FString Case;
		const double Started = FPlatformTime::Seconds();
		TWeakObjectPtr<ATutorialEntryKiosk> Kiosk;
		FRotator Facing = FRotator::ZeroRotator;
		FVector CameraOffset = FVector::ZeroVector;
	};

	class FRestoreSaves : public IAutomationLatentCommand
	{
		bool Update() override
		{
			if (GEditor->PlayWorld) return false;
			TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(FString());
			return true;
		}
	};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTutorialEntryChoicePlayTest, "TunaSweeper.Tutorial.EntryChoice", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FTutorialEntryChoicePlayTest::GetTests(TArray<FString>& Names, TArray<FString>& Cases) const
{
	for (const TCHAR* Name : { TEXT("DeclineAndReenter"), TEXT("Accept"), TEXT("Dismiss") })
	{
		Names.Add(Name);
		Cases.Add(Name);
	}
}

bool FTutorialEntryChoicePlayTest::RunTest(const FString& Case)
{
	if (!FEditorFileUtils::LoadMap(FPaths::ProjectContentDir() / TEXT("Maps/BunkerMap.umap"), false, true)) return false;
	const FString TestSaves = FPaths::ProjectSavedDir() / TEXT("Automation/WaveDefense") / (TEXT("TutorialChoice_") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
	if (!TunaSweeperBuildFlavor::SetWaveDefenseTestSaveDirectory(TestSaves)) return false;
	FRequestPlaySessionParams Play;
	Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Play.EditorPlaySettings->NewWindowWidth = 1280;
	Play.EditorPlaySettings->NewWindowHeight = 720;
	GEditor->RequestPlaySession(Play);
	ADD_LATENT_AUTOMATION_COMMAND(TutorialChoicePlay::FRun(*this, Case));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(TutorialChoicePlay::FRestoreSaves());
	return true;
}
#endif
