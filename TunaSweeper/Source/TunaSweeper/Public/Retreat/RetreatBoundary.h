#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RetreatBoundary.generated.h"

class USplineComponent;

/** The single editable clearing. Heights and any future building grid are independent of its outline. */
UCLASS()
class TUNASWEEPER_API ARetreatBoundary : public AActor
{
	GENERATED_BODY()

public:
	ARetreatBoundary();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retreat")
	TObjectPtr<USplineComponent> Outline;

	UFUNCTION(BlueprintPure, Category = "Retreat")
	bool ContainsPoint(FVector WorldPosition) const;
};
