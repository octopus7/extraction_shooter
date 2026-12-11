#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "TitleTransfer.generated.h"

class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollectionInstance;

// Frontmost samples from the fixed title camera, in world cm (XYZ position, W edge length).
UCLASS()
class UTitleTransferGrid : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere)
	TArray<FVector4> SurfaceSamples;
};

UCLASS()
class UTitleTransfer : public UActorComponent
{
	GENERATED_BODY()
public:
	UTitleTransfer();
	static void Prepare(APlayerController& Player);
	void Start(float EntryFadeSeconds);
	void SetCapturingBackdrop(bool bCapturing);
	virtual void TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Tick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Finish();
	void CreateTrails();
	void AnimateCubes(float Previous);
	void UpdateSpill();

	struct FFlight
	{
		FVector Target;
		FVector Offset;
		FQuat LaunchRotation;
		FQuat LandingRotation;
		float Size;
		float Apex;
		float Arrival;
		float Duration;
	};
	TArray<FFlight> Flights;
	TArray<FTransform> Transforms;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollectionInstance> Lighting;
	bool bCapturingBackdrop = false;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Cubes;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Trails;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> Parts;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Originals;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Surfaces;
	float Elapsed = -1.f;
};
