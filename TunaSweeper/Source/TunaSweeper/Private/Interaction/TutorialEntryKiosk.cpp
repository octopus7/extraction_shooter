#include "Interaction/TutorialEntryKiosk.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Subsystem/TunaSweeperScenarioSubsystem.h"
#include "UI/Astra/TutorialChoiceGPT62Astra.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "TimerManager.h"

namespace
{
	const FName SkippedFlag(TEXT("tutorial.facility.skipped"));
	const FName VisitedFlag(TEXT("tutorial.facility.visited"));
	const FName TutorialMap(TEXT("/Game/Maps/TutorialResearchFacilityMap"));
}

ATutorialEntryKiosk::ATutorialEntryKiosk()
{
	KioskMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Environment/TutorialEntry/SM_TutorialEntryKiosk.SM_TutorialEntryKiosk")));
	AuraMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/TutorialEntry/M_TutorialEntryAura.M_TutorialEntryAura")));
	ChoiceClass = TSoftClassPtr<UTutorialChoiceGPT62Astra>(FSoftObjectPath(TEXT("/Game/UI/Astra/WBP_TutorialChoice_GPT62Astra.WBP_TutorialChoice_GPT62Astra_C")));
	VisualMesh->SetRelativeScale3D(FVector::OneVector);
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(ETunaSweeperInteractionType::LevelTravel,
		FText::GetEmpty(), TEXT("ui.tutorial.kiosk_interaction"));
	Passage = CreateDefaultSubobject<UBoxComponent>(TEXT("OfferPassage"));
	Passage->SetupAttachment(RootComponent);
	Passage->SetCollisionProfileName(TEXT("Trigger"));
	Passage->SetCollisionResponseToAllChannels(ECR_Ignore);
	Passage->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Aura = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("KioskGlow"));
	Aura->SetupAttachment(RootComponent);
	Aura->SetRelativeLocation(FVector(0, 0, 102));
	Aura->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Aura->CastShadow = false;
}

void ATutorialEntryKiosk::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Passage->SetRelativeLocation(PassageCenter);
	Passage->SetBoxExtent(PassageExtent);
	VisualMesh->SetStaticMesh(KioskMesh.LoadSynchronous());
}

void ATutorialEntryKiosk::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Material = AuraMaterial.LoadSynchronous())
	{
		AuraInstance = UMaterialInstanceDynamic::Create(Material, this);
		Aura->AddElement(AuraInstance, nullptr, false, 190, 205, nullptr);
		RefreshAura();
	}
	Passage->OnComponentBeginOverlap.AddDynamic(this, &ATutorialEntryKiosk::PassageEntered);
	GetWorldTimerManager().SetTimerForNextTick(this, &ATutorialEntryKiosk::TryOffer);
}

void ATutorialEntryKiosk::RefreshAura()
{
	const auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (Game && AuraInstance)
	{
		const bool bSkipped = Game->IsScenarioProgressFlagSet(SkippedFlag) && !Game->IsScenarioProgressFlagSet(VisitedFlag);
		AuraInstance->SetScalarParameterValue(TEXT("AuraStrength"), bSkipped ? 1.0f : 0.26f);
	}
}

void ATutorialEntryKiosk::PassageEntered(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (Other && Other == UGameplayStatics::GetPlayerPawn(this, 0))
		GetWorldTimerManager().SetTimerForNextTick(this, &ATutorialEntryKiosk::TryOffer);
}

void ATutorialEntryKiosk::TryOffer()
{
	auto* PC = Cast<ATunaSweeperPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!PC || !PC->IsLocalController() || !Game || !PC->GetPawn() || !Passage->IsOverlappingActor(PC->GetPawn())
		|| Choice || bTravelling || Game->IsScenarioProgressFlagSet(SkippedFlag) || Game->IsScenarioProgressFlagSet(VisitedFlag)) return;
	const auto* Scenarios = Game->GetSubsystem<UTunaSweeperScenarioSubsystem>();
	const auto* Hud = PC->GetGameHudWidget();
	if (!Scenarios || !Game->IsScenarioProgressFlagSet(Scenarios->GetBaseMoleIntroductionFlag()) || PC->IsDialogueSequenceActive() || PC->IsMoveInputIgnored()
		|| (Hud && Hud->GetHudMode() != ETunaSweeperHudMode::None) || PC->IsHousingModeOpen() || PC->IsPauseMenuOpen())
	{
		GetWorldTimerManager().SetTimer(OfferRetry, this, &ATutorialEntryKiosk::TryOffer, .35f, false);
		return;
	}
	UClass* WidgetClass = ChoiceClass.LoadSynchronous();
	if (!WidgetClass) return;
	Choice = CreateWidget<UTutorialChoiceGPT62Astra>(PC, WidgetClass);
	if (!Choice) return;
	LocalPlayer = PC;
	if (!Choice->AddToPlayerScreen(95))
	{
		Choice = nullptr;
		return;
	}
	if (auto* Character = Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn())) Character->CancelActiveGameplayActions();
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	Choice->OnAnswer.AddUObject(this, &ATutorialEntryKiosk::Answer);
	FInputModeUIOnly Input;
	Input.SetWidgetToFocus(Choice->TakeWidget());
	Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Input);
	PC->bShowMouseCursor = true;
	Choice->SetFocus();
}

void ATutorialEntryKiosk::CloseChoice()
{
	if (!Choice) return;
	Choice->OnAnswer.RemoveAll(this);
	Choice->RemoveFromParent();
	Choice = nullptr;
	if (auto* PC = LocalPlayer.Get()) PC->ApplyDefaultGameInputMode();
}

void ATutorialEntryKiosk::Answer(bool bAccept)
{
	if (!Choice) return;
	CloseChoice();
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	auto* PC = LocalPlayer.Get();
	if (!PC || !Game) return;
	if (!bAccept)
	{
		Game->MarkScenarioProgressFlag(SkippedFlag);
		RefreshAura();
		return;
	}
	FTunaSweeperDialogueLine Reminder;
	Reminder.SpeakerName = Game->ResolveLocalizedText(TEXT("ui.tutorial.speaker_mole"), FText::GetEmpty());
	Reminder.DialogueText = Game->ResolveLocalizedText(TEXT("ui.tutorial.mole_kiosk_reminder"), FText::GetEmpty());
	Reminder.bUseCameraFocus = true;
	Reminder.CameraFocusLocation = GetActorLocation() + FVector(0, 0, 75);
	FTunaSweeperDialogueLine Enter;
	Enter.SpeakerName = Reminder.SpeakerName;
	Enter.DialogueText = Game->ResolveLocalizedText(TEXT("ui.tutorial.mole_entry"), FText::GetEmpty());
	if (!PC->StartDialogueWithCallback({Reminder, Enter}, FSimpleDelegate::CreateUObject(this, &ATutorialEntryKiosk::EnterAfterDialogue)))
		GetWorldTimerManager().SetTimerForNextTick(this, &ATutorialEntryKiosk::TryOffer);
}

void ATutorialEntryKiosk::EnterAfterDialogue()
{
	if (auto* PC = LocalPlayer.Get()) TravelToTargetLevel(PC->GetPawn());
}

FVector ATutorialEntryKiosk::GetExitFocusLocation() const
{
	return (BaseExit ? BaseExit->GetActorLocation() : Passage->GetComponentLocation()) + FVector(0, 0, 48);
}

bool ATutorialEntryKiosk::TravelToTargetLevel(APawn* Pawn)
{
	auto* PC = Pawn ? Cast<ATunaSweeperPlayerController>(Pawn->GetController()) : nullptr;
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!PC || !PC->IsLocalController() || !Game || Choice || bTravelling || PC->IsDialogueSequenceActive()
		|| !FPackageName::DoesPackageExist(TutorialMap.ToString())) return false;
	if (!Game->SaveForGameplayExit(false)) return false;
	Game->CaptureBunkerEntryVitalsFromPawn(Pawn);
	bTravelling = true;
	UGameplayStatics::OpenLevel(this, TutorialMap);
	return true;
}

bool ATutorialEntryKiosk::IsTutorialWorld(const UObject* WorldContext)
{
	return WorldContext && UGameplayStatics::GetCurrentLevelName(WorldContext, true) == TEXT("TutorialResearchFacilityMap");
}

void ATutorialEntryKiosk::RecordTutorialArrival(const UObject* WorldContext)
{
	if (IsTutorialWorld(WorldContext) && WorldContext->GetWorld()->GetNetMode() != NM_DedicatedServer)
	{
		auto* Game = WorldContext->GetWorld()->GetGameInstance<UTunaSweeperGameInstance>();
		if (Game && !Game->IsScenarioProgressFlagSet(VisitedFlag)) Game->MarkScenarioProgressFlag(VisitedFlag);
	}
}

void ATutorialEntryKiosk::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(OfferRetry);
	CloseChoice();
	Super::EndPlay(Reason);
}
