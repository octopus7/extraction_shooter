#pragma once

#include "Interaction/TunaSweeperLootContainerActor.h"
#include "VRTutorialLootCarton.generated.h"

UCLASS(NotPlaceable)
class AVRTutorialLootCarton : public ATunaSweeperLootContainerActor
{
	GENERATED_BODY()

public:
	static constexpr int32 DefinitionId = 7012;
	AVRTutorialLootCarton();
};
