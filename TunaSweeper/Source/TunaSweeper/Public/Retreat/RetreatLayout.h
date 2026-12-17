#pragma once

#include "CoreMinimal.h"
#include "RetreatLayout.generated.h"

UENUM()
enum class ERetreatFloor : uint8
{
	Interior,
	Porch
};

// Side 0/1 faces +X/+Y, 2/3 faces -X/-Y. Along always increases along the other axis.
// Line is a grid boundary, Along is a distance in cm. Neither depends on mesh or run indices.
USTRUCT()
struct FRetreatOpening
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() int32 Side = 0;
	UPROPERTY() int32 Line = 0;
	UPROPERTY() int32 Along = 0;
	UPROPERTY() bool bDoor = false;

	int32 HalfWidth() const { return bDoor ? 60 : 90; }
	int32 Bottom() const { return bDoor ? 0 : 80; }
	int32 Top() const { return bDoor ? 222 : 210; }
};

USTRUCT()
struct TUNASWEEPER_API FRetreatPlan
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() FVector Origin = FVector::ZeroVector;
	UPROPERTY() int32 RotationStep = 0;
	UPROPERTY() TMap<FIntPoint, ERetreatFloor> Floors;
	UPROPERTY() TArray<FRetreatOpening> Openings;
	// Interior cell and outward-facing side of the selected finish.
	UPROPERTY() TSet<FIntVector> Timber;

	FTransform Transform() const;
	FIntPoint CellAt(const FVector& WorldPoint) const;
	bool Inside(FIntPoint Cell) const;
};

namespace RetreatLayout
{
	constexpr int32 Size = 200;
	constexpr int32 Deck = 42;
	constexpr int32 Height = 260;

	struct FWall
	{
		int32 Side;
		int32 Line;
		int32 Start;
		int32 End;

		FVector Point(double Along, double AboveFloor = 0, double Outward = 0) const;
		FIntVector Key(int32 Along) const;
		bool Owns(const FRetreatOpening& Opening) const;
	};

	struct FPanel
	{
		int32 From;
		int32 To;
		int32 Bottom;
		int32 Top;
		bool bTimber;
	};

	FIntPoint Direction(int32 Side);
	FWall Edge(FIntPoint Cell, int32 Side);
	TArray<FWall> Walls(const FRetreatPlan& Plan);
	TArray<FPanel> Panels(const FRetreatPlan& Plan, const FWall& Wall);
	bool CanFit(const FRetreatPlan& Plan, const FRetreatOpening& Opening, const TArray<FWall>& Runs);
	bool IsValidPlan(const FRetreatPlan& Plan);
	bool IsValidSave(const TArray<FRetreatPlan>& Plans);
	void TrimFinishes(FRetreatPlan& Plan);
}
