#pragma once

#include "CoreMinimal.h"
#include "Interaction/TunaSweeperLevelTravelInteractableActor.h"
#include "TutorialEntryKiosk.generated.h"

class ATunaSweeperPlayerController;
class UBoxComponent;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UTutorialChoiceGPT62Astra;

/** The passage asks once per slot. The kiosk remains an independent way into the tutorial. */
UCLASS(Blueprintable)
class TUNASWEEPER_API ATutorialEntryKiosk : public ATunaSweeperLevelTravelInteractableActor
{
	GENERATED_BODY()
public:
	ATutorialEntryKiosk();
	virtual bool TravelToTargetLevel(APawn* InstigatorPawn) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	static bool IsTutorialWorld(const UObject* WorldContext);
	static void RecordTutorialArrival(ATunaSweeperPlayerController* Player);
	FVector GetExitFocusLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UBoxComponent> Passage;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UMaterialBillboardComponent> Aura;
	UPROPERTY(EditAnywhere, Category="Tutorial", meta=(MakeEditWidget="true"))
	FVector PassageCenter = FVector(0, 145, 85);
	UPROPERTY(EditAnywhere, Category="Tutorial")
	FVector PassageExtent = FVector(70, 110, 100);
	UPROPERTY(EditInstanceOnly, Category="Tutorial")
	TObjectPtr<AActor> BaseExit;
	UPROPERTY(EditDefaultsOnly, Category="Tutorial")
	TSoftObjectPtr<UStaticMesh> KioskMesh;
	UPROPERTY(EditDefaultsOnly, Category="Tutorial")
	TSoftObjectPtr<UMaterialInterface> AuraMaterial;
	UPROPERTY(EditDefaultsOnly, Category="Tutorial")
	TSoftClassPtr<UTutorialChoiceGPT62Astra> ChoiceClass;

private:
	UFUNCTION()
	void PassageEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* Body,
		int32 Index, bool bSwept, const FHitResult& Hit);
	void TryOffer();
	void Answer(bool bAccept);
	void CloseChoice();
	void EnterAfterDialogue();
	void RefreshAura();
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AuraInstance;
	UPROPERTY(Transient)
	TObjectPtr<UTutorialChoiceGPT62Astra> Choice;
	TWeakObjectPtr<ATunaSweeperPlayerController> LocalPlayer;
	FTimerHandle OfferRetry;
	bool bTravelling = false;
};
