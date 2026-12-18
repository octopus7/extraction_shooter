#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ATVPlacementDataAsset.generated.h"

/** Optional absolute world transform. Disabling an entry restores the authored level transform. */
USTRUCT(BlueprintType)
struct FATVPlacement
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Placement", meta=(InlineEditConditionToggle))
    bool bOverride = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Placement", meta=(EditCondition="bOverride"))
    FTransform WorldTransform = FTransform::Identity;

    FTransform Resolve(const FTransform& LevelTransform) const
    {
        return bOverride && WorldTransform.IsValid() ? WorldTransform : LevelTransform;
    }
};

/** Editable per-placement poses. The saved first-fill milestone is independent of this asset. */
UCLASS(BlueprintType)
class TUNASWEEPER_API UATVPlacementDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Garage")
    FATVPlacement Broken;

    /** Repaired scenery, before the reward and the next map entry. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Garage")
    FATVPlacement RepairedDisplay;

    /** Drivable replacement until the first successful fill. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Garage")
    FATVPlacement FirstDeparture;

    /** Used on subsequent visits even if the tank has since run dry. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
    FATVPlacement AfterFirstRefuel;
};
