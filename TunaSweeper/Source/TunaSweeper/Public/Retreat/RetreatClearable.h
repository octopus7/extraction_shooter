#pragma once

#include "CoreMinimal.h"
#include "Interaction/TunaSweeperInteractableActor.h"
#include "RetreatClearable.generated.h"

class UInstancedStaticMeshComponent;
class UDecalComponent;
class URetreatSubsystem;

/** One authored, independently removable object or patch in WildwoodRetreat. */
UCLASS(Abstract, Blueprintable)
class TUNASWEEPER_API ARetreatClearable : public ATunaSweeperInteractableActor
{
	GENERATED_BODY()

public:
	ARetreatClearable();

	// Unique within this level. Keep the ID when changing the mesh, transform or actor label.
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Retreat")
	FName PersistentId;

	UFUNCTION(BlueprintPure, Category = "Retreat")
	bool CanClear() const { return bCanClear; }

	UFUNCTION(BlueprintCallable, Category = "Retreat")
	bool Clear();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retreat")
	TObjectPtr<UInstancedStaticMeshComponent> Undergrowth;

private:
	friend class URetreatSubsystem;
	void ApplyState(bool bCleared, bool bWritable);
	bool bCanClear = false;
};

UCLASS(Blueprintable)
class TUNASWEEPER_API ARetreatFellableTree : public ARetreatClearable
{
	GENERATED_BODY()

public:
	ARetreatFellableTree();
};

UCLASS(Blueprintable)
class TUNASWEEPER_API ARetreatWeedPatch : public ARetreatClearable
{
	GENERATED_BODY()

public:
	ARetreatWeedPatch();
};

UCLASS(Blueprintable)
class TUNASWEEPER_API ARetreatPathSegment : public ARetreatClearable
{
	GENERATED_BODY()

public:
	ARetreatPathSegment();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retreat")
	TObjectPtr<UDecalComponent> Trail;
};

UCLASS(Blueprintable)
class TUNASWEEPER_API ARetreatGardenBed : public ARetreatClearable
{
	GENERATED_BODY()

public:
	ARetreatGardenBed();
};
