#if WITH_DEV_AUTOMATION_TESTS

#include "Retreat/RetreatLayout.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatLayoutTest, "TunaSweeper.Retreat.Layout",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatLayoutTest::RunTest(const FString&)
{
	using namespace RetreatLayout;
	FRetreatPlan Plan;
	Plan.Id = FGuid::NewGuid();
	Plan.Origin = FVector(300, -1000, 0);
	Plan.RotationStep = 3;
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			const FIntPoint Cell(X, Y);
			Plan.Floors.Add(Cell, X == -1 ? ERetreatFloor::Porch : ERetreatFloor::Interior);
			const FVector Center = Plan.Transform().TransformPosition(FVector(X * Size + 100, Y * Size + 100, Deck));
			TestTrue(TEXT("45 degree local grid"), Plan.CellAt(Center) == Cell);
		}
	}
	const auto Runs = Walls(Plan);
	TestEqual(TEXT("Joined room. No porch walls"), Runs.Num(), 4);
	int32 Perimeter = 0;
	for (const auto& Run : Runs)
		Perimeter += Run.End - Run.Start;
	TestEqual(TEXT("20 m around 6x4 m"), Perimeter, 2000);
	const auto* Front = Runs.FindByPredicate([](const FWall& Wall) { return Wall.Side == 2 && Wall.Line == 0; });
	if (!TestNotNull(TEXT("Front wall along porch"), Front)) return false;

	FRetreatOpening Window;
	Window.Id = FGuid::NewGuid();
	Window.Side = 2;
	Window.Along = 0;
	FRetreatOpening Door = Window;
	Door.Id = FGuid::NewGuid();
	Door.Along = 200;
	Door.bDoor = true;
	Plan.Openings = {Door, Window};
	TestTrue(TEXT("One window straddling a tile seam"), IsValidPlan(Plan));
	Plan.Timber.Add(Front->Key(-10));
	Plan.Timber.Add(Front->Key(230));
	const auto Pieces = Panels(Plan, *Front);
	int32 Area = 0;
	for (const auto& Piece : Pieces)
	{
		Area += (Piece.To - Piece.From) * (Piece.Top - Piece.Bottom);
		TestTrue(TEXT("No panel crosses the door"), Piece.From >= 260 || Piece.To <= 140 || Piece.Bottom >= 222);
		TestTrue(TEXT("No panel crosses the glass"),
		         Piece.From >= 90 || Piece.To <= -90 || Piece.Bottom >= 210 || Piece.Top <= 80);
	}
	TestEqual(TEXT("Whole wall minus apertures"), Area, 600 * 260 - 120 * 222 - 180 * 130);
	Plan.Openings[0].Along = 140;
	TestFalse(TEXT("Overlapping opening"), IsValidPlan(Plan));
	Plan.Openings[0].Along = 200;
	Plan.Openings[1].Along = -110;
	TestFalse(TEXT("Insufficient clearance at the corner"), IsValidPlan(Plan));
	Plan.Openings[1].Along = 0;
	TestFalse(TEXT("Duplicate building in a save"), IsValidSave({Plan, Plan}));
	Plan.Floors.Remove({0, 0});
	TestFalse(TEXT("Cannot silently lose a window on resize"), IsValidPlan(Plan));
	Plan.Openings.Reset();
	TrimFinishes(Plan);
	TestEqual(TEXT("Concave outline"), Walls(Plan).Num(), 8);
	Plan.Floors.Remove({0, 1});
	TrimFinishes(Plan);
	TestTrue(TEXT("Removed edge loses only its own finish"), Plan.Timber.Num() == 1 && IsValidPlan(Plan));
	TestEqual(TEXT("L-shaped house"), Walls(Plan).Num(), 6);
	return true;
}
#endif
