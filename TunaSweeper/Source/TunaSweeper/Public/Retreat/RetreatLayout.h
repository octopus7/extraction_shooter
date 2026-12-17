#pragma once

#include "CoreMinimal.h"
#include "RetreatLayout.generated.h"

// Keep the v4 ordinals. Stone alone sits on the original meadow. An empty cell is grass.
UENUM()
enum class ERetreatPath : uint8
{
	Grass,
	Dirt,
	Stone,
	StoneOnDirt
};

UENUM()
enum class ERetreatGarden : uint8
{
	Fence, Bed, Bush, Flowers
};

USTRUCT()
struct TUNASWEEPER_API FRetreatGardenItem
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() ERetreatGarden Kind = ERetreatGarden::Fence;
	UPROPERTY() FVector Position = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0;
	UPROPERTY() int32 Length = 0;

	FTransform Transform() const { return FTransform(FRotator(0, Yaw, 0), Position); }
	FVector HalfSize() const
	{
		switch (Kind)
		{
		case ERetreatGarden::Fence: return FVector(Length * .5, 15, 55);
		case ERetreatGarden::Bed: return FVector(100, 60, 20);
		case ERetreatGarden::Bush: return FVector(70, 60, 52);
		case ERetreatGarden::Flowers: return FVector(80, 50, 29);
		}
		return FVector::ZeroVector;
	}
};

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

// Center is the midpoint of the whole stair bay, including the approach.
// Facing is the lower run's direction in the building grid, in quarter turns.
USTRUCT()
struct TUNASWEEPER_API FRetreatStair
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() FIntPoint Center = FIntPoint::ZeroValue;
	UPROPERTY() int32 Facing = 0;

	FVector Point(double Along, double Across, double Rise = 0) const;
	FIntRect Bounds(int32 From, int32 To, int32 Left, int32 Right) const;
	FIntRect Opening() const;
	FIntRect Approach() const;
	bool operator==(const FRetreatStair& Other) const
	{
		return Id == Other.Id && Center == Other.Center && Facing == Other.Facing;
	}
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
	UPROPERTY() TSet<FIntPoint> UpperFloors;
	UPROPERTY() TArray<FRetreatStair> Stairs;

	FTransform Transform() const;
	FIntPoint CellAt(const FVector& WorldPoint) const;
	bool Inside(FIntPoint Cell) const;
};

namespace RetreatLayout
{
	constexpr int32 PathSize = 50;
	constexpr int32 Size = 200;
	constexpr int32 Deck = 42;
	constexpr int32 Height = 260;
	constexpr int32 Slab = 20;
	constexpr int32 Rise = Height + Slab;
	constexpr int32 UpperDeck = Deck + Rise;
	constexpr int32 Flight = 210;
	constexpr int32 Lane = 120;
	constexpr int32 StairLength = Flight + Lane;

	bool SupportsUpper(const FRetreatPlan& Plan);
	bool CanPlaceStair(const FRetreatPlan& Plan, const FRetreatStair& Stair);
	TSet<FIntPoint> Landings(const FRetreatPlan& Plan);
	TArray<FIntRect> UpperPanels(const FRetreatPlan& Plan);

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
