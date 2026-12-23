#pragma once

#include "Interaction/TunaSweeperLevelTravelInteractableActor.h"
#include "CaveEntrance.generated.h"

class ATunaSweeperTopDownCharacter;
class ATunaSweeperPlayerController;
class UCaveEntranceWarningGPT62Astra;

UCLASS()
class TUNASWEEPER_API ACaveEntrance : public ATunaSweeperLevelTravelInteractableActor
{
    GENERATED_BODY()
public:
    ACaveEntrance();
    virtual bool TravelToTargetLevel(APawn* InstigatorPawn) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    bool CanInspect(const ATunaSweeperTopDownCharacter* Character, const ATunaSweeperPlayerController* Controller) const;
    bool CanContinueInspection() const;
    void HandleChoice(bool bEnter);

    UPROPERTY(EditDefaultsOnly, Category = "Cave") TSoftClassPtr<UCaveEntranceWarningGPT62Astra> WarningClass;
    UPROPERTY(Transient) TObjectPtr<UCaveEntranceWarningGPT62Astra> Warning;
    TWeakObjectPtr<ATunaSweeperTopDownCharacter> InspectingCharacter;
    TWeakObjectPtr<ATunaSweeperPlayerController> InspectingController;
    bool bTravelStarted = false;
};

UCLASS()
class TUNASWEEPER_API ATideCaveEntrance : public ACaveEntrance
{
    GENERATED_BODY()
public:
    ATideCaveEntrance();
};

UCLASS()
class TUNASWEEPER_API ATideCaveLadder : public ATunaSweeperLevelTravelInteractableActor
{
    GENERATED_BODY()
public:
    ATideCaveLadder();
protected:
    virtual ETunaSweeperRaidArrivalGroup GetArrivalGroup() const override
    {
        return ETunaSweeperRaidArrivalGroup::VillageLighthouse;
    }
};
