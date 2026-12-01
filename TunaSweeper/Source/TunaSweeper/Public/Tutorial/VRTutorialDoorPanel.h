#pragma once

#include "Interaction/TunaSweeperInteractableActor.h"
#include "VRTutorialDoorPanel.generated.h"

UCLASS()
class TUNASWEEPER_API AVRTutorialDoorPanel : public ATunaSweeperInteractableActor
{
	GENERATED_BODY()
public:
	AVRTutorialDoorPanel();
	bool Use(APawn* Pawn);
};
