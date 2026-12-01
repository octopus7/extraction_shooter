#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Vehicle/TunaSweeperVehicleMountComponent.h"
#include "WallJibSeat.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EWallJibSeatState : uint8
{
	Parked,
	Raising,
	Raised,
	Lowering
};

/** Uses the normal F interaction, rider ownership and X action. A dismount request starts the return trip. */
UCLASS()
class TUNASWEEPER_API UWallJibSeatMount : public UTunaSweeperVehicleMountComponent
{
	GENERATED_BODY()
public:
	UWallJibSeatMount();
	virtual bool CanMount(const ATunaSweeperTopDownCharacter* Character) const override;
	virtual bool TryDismount() override;
	virtual bool FindDismountLocation(FVector& OutLocation) const override;
	virtual bool IsDismountHintVisible() const override;
};

/** Place the origin on the floor at the wall face, with local +X pointing out toward the monitors. */
UCLASS(Blueprintable)
class TUNASWEEPER_API AWallJibSeat : public AActor
{
	GENERATED_BODY()
public:
	AWallJibSeat();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<UStaticMeshComponent> WallMount;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<USceneComponent> ArmPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<UStaticMeshComponent> JibArm;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<USceneComponent> SeatPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<UStaticMeshComponent> Chair;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<UWallJibSeatMount> SeatSurface;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Jib")
	TObjectPtr<USceneComponent> GroundExit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jib", meta=(ClampMin="0.1", Units="s"))
	float TravelSeconds = 2.0f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Jib")
	EWallJibSeatState RideState = EWallJibSeatState::Parked;

private:
	friend class UWallJibSeatMount;

	UPROPERTY(EditDefaultsOnly, Category="Jib|Meshes")
	TSoftObjectPtr<UStaticMesh> WallMountMesh;
	UPROPERTY(EditDefaultsOnly, Category="Jib|Meshes")
	TSoftObjectPtr<UStaticMesh> ArmMesh;
	UPROPERTY(EditDefaultsOnly, Category="Jib|Meshes")
	TSoftObjectPtr<UStaticMesh> ChairMesh;

	UFUNCTION()
	void OnBoarded(ATunaSweeperTopDownCharacter* Character);
	UFUNCTION()
	void OnReleased(ATunaSweeperTopDownCharacter* Character);
	void Park();
	void SetTravelPosition(float Position);
	FVector SeatLocationAt(float Position) const;
	bool IsRidePathClear(const ATunaSweeperTopDownCharacter* Character, float From, float To) const;

	TWeakObjectPtr<AController> BoardingController;
	float TravelPosition = 0.0f;
	float RetryExitSeconds = 0.0f;
};
