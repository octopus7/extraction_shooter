#pragma once

#include "CoreMinimal.h"
#include "PrimitiveComponentId.h"
#include "Subsystems/WorldSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "TunaSweeperOcclusionRevealSubsystem.generated.h"

class UCapsuleComponent;
class UStaticMeshComponent;

/** Projects the shared reveal circles and tracks doors that can obscure the local character. */
UCLASS()
class TUNASWEEPER_API UTunaSweeperOcclusionRevealSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	void RegisterDoorMesh(UStaticMeshComponent* Mesh);
	void GatherOccludingDoorMeshes(const FVector& ViewLocation, const UCapsuleComponent& Capsule,
		TSet<FPrimitiveComponentId>& HiddenComponents);

private:
	TSet<TWeakObjectPtr<UStaticMeshComponent>> DoorMeshes;

	struct FScreenRevealCircle
	{
		FVector2D CenterUv = FVector2D::ZeroVector;
		float InnerRadiusScreenWidth = 0.0f;
		float OuterRadiusScreenWidth = 0.0f;
	};

	bool ResolveCursorWorldPoint(class APlayerController* PlayerController, float PlaneZ, FVector& OutCursorWorldPoint) const;
	bool ProjectWorldRevealCircle(class APlayerController* PlayerController, const FVector& WorldCenter, float InnerRadiusCm, float OuterRadiusCm, FScreenRevealCircle& OutCircle) const;
	void UpdateRevealParameters();
};
