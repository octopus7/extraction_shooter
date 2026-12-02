#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VillageCropField.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class FORESTSCATTER_API AVillageCropField : public AActor
{
	GENERATED_BODY()

public:
	AVillageCropField();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UInstancedStaticMeshComponent> Wheat;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UInstancedStaticMeshComponent> Fences;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm")
	TObjectPtr<UInstancedStaticMeshComponent> CompanionCrop;

private:
	FVector WakePosition = FVector::ZeroVector;
	bool bContactActive = false;
};
