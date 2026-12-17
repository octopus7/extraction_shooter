#if WITH_DEV_AUTOMATION_TESTS

#include "Retreat/RetreatLayout.h"
#include "Retreat/RetreatBuildMenu.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatStairLayoutTest, "TunaSweeper.Retreat.StairLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatStairLayoutTest::RunTest(const FString&)
{
	using namespace RetreatLayout;
	FRetreatPlan Plan;
	Plan.Id = FGuid::NewGuid();
	Plan.RotationStep = 5;
	for (int32 X = -2; X < 2; ++X)
	{
		for (int32 Y = -2; Y < 2; ++Y)
		{
			Plan.Floors.Add({X,Y},ERetreatFloor::Interior);
			Plan.UpperFloors.Add({X,Y});
		}
	}
	FRetreatStair Stair;
	Stair.Id = FGuid::NewGuid();
	Stair.Center = {-50,20};
	for (int32 Facing = 0; Facing < 4; ++Facing)
	{
		Stair.Facing = Facing;
		Plan.Stairs = {Stair};
		TestTrue(TEXT("Rotated stair inside an offset grid"), IsValidPlan(Plan));
		const auto Panels = UpperPanels(Plan);
		int32 Area = 0;
		for (int32 I = 0; I < Panels.Num(); ++I)
		{
			const auto& Panel = Panels[I];
			TestTrue(TEXT("Panels stop at stairwell"), Panel.Area() > 0 && !Panel.Intersect(Stair.Opening()));
			for (int32 J = 0; J < I; ++J)
				TestFalse(TEXT("No duplicate supports"), Panel.Intersect(Panels[J]));
			Area += Panel.Area();
		}
		TestEqual(TEXT("Only the 3.3 x 2.4 m opening is removed"),Area,640000 - 330*240);
	}
	auto Duplicate = Stair;
	Duplicate.Id = FGuid::NewGuid();
	Plan.Stairs.Add(Duplicate);
	TestFalse(TEXT("Overlapping stairs rejected"), IsValidPlan(Plan));
	Plan.Stairs.Pop();
	Plan.Stairs[0].Facing = 4;
	TestFalse(TEXT("Bad direction rejected before geometry"), IsValidPlan(Plan));
	Plan.Stairs = {Stair};
	Plan.UpperFloors.Reset();
	TestTrue(TEXT("Stairs alone create an exit floor"), !UpperPanels(Plan).IsEmpty());
	Plan.Floors.Remove({0,0});
	TestFalse(TEXT("Missing stair support"), IsValidPlan(Plan));
	Plan.Stairs.Reset();
	TestTrue(TEXT("No derived landing after removing stairs"), UpperPanels(Plan).IsEmpty());
	Plan.UpperFloors.Add({0,0});
	TestFalse(TEXT("Unsupported upper tile"), IsValidPlan(Plan));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetreatMenuTest, "TunaSweeper.Retreat.PartsMenu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRetreatMenuTest::RunTest(const FString&)
{
	using E = ERetreatTool;
	for (double Scale : {.75, 1., 1.5})
	{
		FRetreatBuildMenu List;
		List.Resize(Scale, 720.);
		const auto At = [&](double Y) { return FVector2D(List.Left + List.Width * .5, Y) * Scale; };
		TestTrue(TEXT("Floor visible at start"), List.PartAt(At(List.Top + 12)) == E::Floor);
		TestTrue(TEXT("Card gap has no action"), List.PartAt(At(List.Top + List.Height + 5)) == E::Passive);
		TestFalse(TEXT("World is outside menu"), List.Contains(FVector2D(380, 300) * Scale));
		List.Scroll(3);
		List.Advance(.02);
		TestTrue(TEXT("Scroll eases through partial cards"), List.Offset > 0 && List.Offset < 3 * List.Pitch);
		List.Advance(1.);
		TestTrue(TEXT("Scroll and click use same offset"), List.PartAt(At(List.Top + 50)) == E::Window);
		TestTrue(TEXT("Both edges fade over fixed bands"), List.Opacity(List.Top) == 0 &&
			List.Opacity(List.Top + List.Fade * .5) == .5 && List.Opacity(List.Bottom - List.Fade * .5) == .5 &&
			List.Opacity(List.Bottom) == 0);
		TestTrue(TEXT("Invisible area never selects a part"), List.PartAt(At(List.Top - 1)) == E::Passive);
		TestTrue(TEXT("Thumb captures drag"), List.BeginDrag(FVector2D(List.Track, List.ThumbY() + 1) * Scale));
		List.DragTo(At(900.));
		List.Grab.Reset();
		TestTrue(TEXT("Last part visible at end"), List.Offset == List.Range() && List.PartAt(At(List.Bottom - 20)) == E::Flowers);
		TSet<E> Seen;
		for (int32 I = 0; I < List.Count; ++I)
		{
			List.Reveal(List.Parts[I]);
			List.Advance(1.);
			const auto Part = List.PartAt(At(List.RowY(I) + List.Height * .5));
			TestTrue(TEXT("One column contains every part once"), Part == List.Parts[I] && Part != E::Erase && !Seen.Contains(Part));
			Seen.Add(Part);
		}
		List.Resize(Scale, 1800.);
		TestTrue(TEXT("Tall viewport needs no scroll or fade"), List.Range() == 0 && List.Offset == 0 && List.Opacity(List.Top) == 1);
	}
	return true;
}
#endif
