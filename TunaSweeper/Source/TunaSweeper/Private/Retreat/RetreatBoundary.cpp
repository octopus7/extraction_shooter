#include "Retreat/RetreatBoundary.h"

#include "Components/SplineComponent.h"

ARetreatBoundary::ARetreatBoundary()
{
	Outline = CreateDefaultSubobject<USplineComponent>(TEXT("Outline"));
	SetRootComponent(Outline);
	Outline->SetClosedLoop(true);
	Outline->SetHiddenInGame(true);
	Outline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool ARetreatBoundary::ContainsPoint(FVector WorldPosition) const
{
	TArray<FVector> Points;
	if (!Outline->IsClosedLoop() || Outline->GetNumberOfSplinePoints() < 3 ||
		!Outline->ConvertSplineToPolyLine(ESplineCoordinateSpace::World, 4.f, Points) || Points.Num() < 3)
	{
		return false;
	}

	// Even-odd crossings in the horizontal plane also cover concave banks.
	bool bInside = false;
	FVector A = Points.Last();
	for (const FVector& B : Points)
	{
		if ((A.Y > WorldPosition.Y) != (B.Y > WorldPosition.Y) &&
			WorldPosition.X < A.X + (WorldPosition.Y - A.Y) * (B.X - A.X) / (B.Y - A.Y))
		{
			bInside = !bInside;
		}
		A = B;
	}
	return bInside;
}
