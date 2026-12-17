#include "Retreat/RetreatBuilder.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Framework/Commands/InputChord.h"
#include "GameFramework/Pawn.h"
#include "InputKeyEventArgs.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatSave.h"
#include "Retreat/RetreatSubsystem.h"
#include "UI/TunaSweeperGameHudWidget.h"

ARetreatBuilder::ARetreatBuilder()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void ARetreatBuilder::BeginPlay()
{
	Super::BeginPlay();
	HudHandle = AHUD::OnHUDPostRender.AddUObject(this, &ARetreatBuilder::AttachOverlay);
}

void ARetreatBuilder::AttachOverlay(AHUD* HUD, UCanvas*)
{
	// The HUD may be assigned after BeginPlay. Render on the main game canvas once it exists.
	if (!HUD || HUD == OverlayHUD.Get() || HUD->GetWorld() != GetWorld() ||
	    HUD->GetOwningPlayerController() != GetWorld()->GetFirstPlayerController())
		return;
	if (OverlayHUD.IsValid())
	{
		OverlayHUD->RemovePostRenderedActor(this);
		OverlayHUD->bShowOverlays = bPreviousOverlays;
	}
	OverlayHUD = HUD;
	bPreviousOverlays = HUD->bShowOverlays;
	HUD->bShowOverlays = true;
	HUD->AddPostRenderedActor(this);
}

void ARetreatBuilder::EndPlay(const EEndPlayReason::Type Reason)
{
	AHUD::OnHUDPostRender.Remove(HudHandle);
	if (OverlayHUD.IsValid())
	{
		OverlayHUD->RemovePostRenderedActor(this);
		OverlayHUD->bShowOverlays = bPreviousOverlays;
	}
	Exit();
	Super::EndPlay(Reason);
}

void ARetreatBuilder::BindSlot(URetreatSave* Save, ARetreatBoundary* Bounds)
{
	Exit();
	for (auto& Entry : Houses)
		if (IsValid(Entry.Value)) Entry.Value->Destroy();
	Houses.Reset();
	History.Reset();
	State = Save;
	Boundary = Bounds;
	Border.Reset();
	if (!Boundary || !Boundary->Outline->IsClosedLoop() ||
	    !Boundary->Outline->ConvertSplineToPolyLine(ESplineCoordinateSpace::World, 4.f, Border) || Border.Num() < 3)
	{
		Boundary = nullptr;
		return;
	}
	for (const auto& Plan : Buildings())
		ShowBuilding(Plan);
}

const TArray<FRetreatPlan>& ARetreatBuilder::Buildings() const
{
	static const TArray<FRetreatPlan> Empty;
	return State ? State->Buildings : Empty;
}

void ARetreatBuilder::ShowBuilding(const FRetreatPlan& Plan)
{
	if (auto* Old = Houses.Find(Plan.Id))
	{
		if (IsValid(*Old)) (*Old)->Destroy();
		Houses.Remove(Plan.Id);
	}
	if (Plan.Floors.IsEmpty()) return;
	if (auto* House = GetWorld()->SpawnActor<ARetreatHouse>())
	{
		House->Build(Plan);
		House->SetBuildView(IsEditing(), bUpperView);
		Houses.Add(Plan.Id, House);
	}
}

void ARetreatBuilder::Apply(const FRetreatPlan& Plan, bool bUndo)
{
	const int32 Index = State->Buildings.IndexOfByPredicate([&](const auto& P) { return P.Id == Plan.Id; });
	if (!bUndo)
	{
		FRetreatPlan Before;
		if (Index != INDEX_NONE)
			Before = State->Buildings[Index];
		else
			Before.Id = Plan.Id;
		if (History.Num() >= 32) History.RemoveAt(0);
		History.Add(MoveTemp(Before));
	}
	if (Plan.Floors.IsEmpty())
	{
		if (Index != INDEX_NONE) State->Buildings.RemoveAt(Index);
	}
	else if (Index == INDEX_NONE)
		State->Buildings.Add(Plan);
	else
		State->Buildings[Index] = Plan;

	ShowBuilding(Plan);
	if (bUpperView) RefreshStory();
	GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
}

void ARetreatBuilder::Undo()
{
	Cancel();
	if (History.IsEmpty()) return;
	if (!CanReplace(History.Last()))
	{
		Notice = TEXT("player");
		NoticeUntil = GetWorld()->GetTimeSeconds() + 1.7;
		return;
	}
	const auto Before = History.Pop();
	Apply(Before, true);
}

bool ARetreatBuilder::CanStart(const ATunaSweeperPlayerController* PC) const
{
	return PC && PC->IsLocalPlayerController() && PC->GetPawn() && !PC->IsPaused() && !PC->IsInventoryUiOpen() &&
	       !PC->IsPauseMenuOpen() && !PC->IsTutorialChoiceOpen() && !PC->IsDialogueSequenceActive() &&
	       !PC->IsHousingModeOpen() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
}

void ARetreatBuilder::Enter(ATunaSweeperPlayerController* PC)
{
	if (!CanStart(PC) || !Boundary || !State) return;
	auto* View = GetWorld()->SpawnActor<ACameraActor>();
	if (!View) return;
	Camera = View;
	Controller = PC;
	PreviousView = PC->GetViewTarget();
	View->GetCameraComponent()->bConstrainAspectRatio = false;
	View->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
	View->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.f;
	View->GetCameraComponent()->SetFieldOfView(55);
	UpdateCamera(0);
	PC->FlushPressedKeys();
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	PC->SetViewTarget(View);
	if (auto* HUD = PC->GetGameHudWidget())
	{
		HudVisibility = static_cast<uint8>(HUD->GetVisibility());
		HUD->SetVisibility(ESlateVisibility::Collapsed);
	}
	SelectTool(ERetreatTool::Floor);
	SetActorTickEnabled(true);
}

void ARetreatBuilder::Exit()
{
	ResetInput();
	SetActorTickEnabled(false);
	if (auto* PC = Controller.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		if (PC->GetViewTarget() == Camera.Get())
		{
			PC->SetViewTarget(PreviousView.IsValid() ? PreviousView.Get() : PC->GetPawn());
		}
		if (auto* HUD = PC->GetGameHudWidget(); HUD && HudVisibility.IsSet())
			HUD->SetVisibility(static_cast<ESlateVisibility>(HudVisibility.GetValue()));
	}
	if (Camera.IsValid()) Camera->Destroy();
	Camera.Reset();
	Controller.Reset();
	RefreshStory();
	PreviousView.Reset();
	HudVisibility.Reset();
	Buttons.Reset();
}

void ARetreatBuilder::Cancel()
{
	Drag.Reset();
	Draft = {};
	Notice = NAME_None;
}

void ARetreatBuilder::ResetInput()
{
	Held.Reset();
	Cancel();
}

void ARetreatBuilder::SelectTool(ERetreatTool Next)
{
	if (!IsEditing()) return;
	Cancel();
	if (Next == ERetreatTool::Close)
		Exit();
	else if (Next == ERetreatTool::Undo)
		Undo();
	else
	{
		Tool = Next;
		if (Next != ERetreatTool::Erase) bUpperView = Next == ERetreatTool::Upper;
		RefreshStory();
	}
}

void ARetreatBuilder::RefreshStory()
{
	for (const auto& Pair : Houses)
		if (IsValid(Pair.Value)) Pair.Value->SetBuildView(IsEditing(), bUpperView);

	// Show the valid footprint at its real height before there is a surface to aim at.
	UpperGuides.Reset();
	if (!IsEditing() || Tool != ERetreatTool::Upper) return;
	for (const auto& Plan : Buildings())
	{
		bool bIncomplete = false;
		for (const auto& Cell : Plan.Floors)
			if (Cell.Value == ERetreatFloor::Interior && !Plan.UpperFloors.Contains(Cell.Key))
			{
				bIncomplete = true;
				break;
			}
		if (!bIncomplete) continue;
		const FTransform T = Plan.Transform();
		for (const auto& Wall : RetreatLayout::Walls(Plan))
		{
			UpperGuides.Add(T.TransformPosition(Wall.Point(Wall.Start, RetreatLayout::Rise)));
			UpperGuides.Add(T.TransformPosition(Wall.Point(Wall.End, RetreatLayout::Rise)));
		}
	}
}

void ARetreatBuilder::UpdateCamera(float DeltaSeconds)
{
	const auto Axis = [this](FKey A, FKey B) { return int32(Held.Contains(A)) - int32(Held.Contains(B)); };
	CameraYaw = FRotator::NormalizeAxis(CameraYaw + Axis(EKeys::E, EKeys::Q) * 90.f * DeltaSeconds);
	const FRotator ViewRotation(-55, CameraYaw, 0);
	const FVector Pan(Axis(EKeys::W, EKeys::S), Axis(EKeys::D, EKeys::A), 0);
	Focus += FRotator(0, CameraYaw, 0).RotateVector(Pan.GetSafeNormal()) * (DeltaSeconds * CameraDistance * .68);
	Focus.X = FMath::Clamp(Focus.X, -3500., 2450.);
	Focus.Y = FMath::Clamp(Focus.Y, -3400., 2400.);
	Focus.Z = bUpperView ? RetreatLayout::Rise : 0;
	Camera->SetActorLocationAndRotation(Focus - ViewRotation.Vector() * CameraDistance, ViewRotation);
}

bool ARetreatBuilder::CursorRay(FVector& Eye, FVector& Dir) const
{
	return Controller.IsValid() && Controller->DeprojectMousePositionToWorld(Eye, Dir);
}

int32 ARetreatBuilder::ButtonAtMouse() const
{
	float X, Y;
	if (Controller.IsValid() && Controller->GetMousePosition(X, Y))
	{
		return Buttons.IndexOfByPredicate([&](const FBox2D& Box) { return Box.IsInside(FVector2D(X, Y)); });
	}
	return INDEX_NONE;
}

bool ARetreatBuilder::HandleKey(ATunaSweeperPlayerController* PC, const FInputKeyEventArgs& Params)
{
	const FKey Key = Params.Key;
	const bool Down = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	const bool Up = Params.Event == IE_Released;
	if (!IsEditing())
	{
		if (Key != EKeys::B || !Down || !CanStart(PC)) return false;
		Enter(PC);
		return true;
	}
	if (Controller.Get() != PC) return false;
	if (Up) Held.Remove(Key);
	if (Down && Key != EKeys::MouseScrollUp && Key != EKeys::MouseScrollDown) Held.Add(Key);
	if (Down && Key == EKeys::B)
		Exit();
	else if (Down && (Key == EKeys::RightMouseButton || Key == EKeys::Escape))
	{
		if (Drag.IsSet() || Key == EKeys::RightMouseButton)
			Cancel();
		else
			Exit();
	}
	else if (Down && Key == EKeys::Z && (Held.Contains(EKeys::LeftControl) || Held.Contains(EKeys::RightControl)))
		Undo();
	else if (Down && Key == EKeys::Tab)
	{
		if (Tool == ERetreatTool::Erase)
		{
			Cancel();
			bUpperView = !bUpperView;
			RefreshStory();
		}
		else SelectTool(bUpperView ? ERetreatTool::Floor : ERetreatTool::Upper);
	}
	else if (Down && Key == EKeys::R && Tool == ERetreatTool::Stairs)
	{
		int32& Facing = Drag.IsSet() ? Drag->StairFacing : StairFacing;
		Facing = (Facing + 1) % 4;
		Draft = {};
	}
	else if (Down && Key == EKeys::R && !Drag.IsSet())
	{
		Rotation = (Rotation + 1) % 24;
		Draft = {};
	}
	else if (Down && (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown))
		CameraDistance =
		    FMath::Clamp(CameraDistance * (Key == EKeys::MouseScrollUp ? .88f : 1.f / .88f), 850.f, 4200.f);
	else if (Key == EKeys::LeftMouseButton && (Down || Up))
	{
		const int32 Button = ButtonAtMouse();
		if (Button != INDEX_NONE)
		{
			if (Down)
				SelectTool(static_cast<ERetreatTool>(Button));
			else if (Drag.IsSet())
				Cancel();
		}
		else
		{
			FVector Eye, Ray;
			if ((Down || Drag.IsSet()) && CursorRay(Eye, Ray))
				Pointer(Eye, Ray, Down ? IE_Pressed : IE_Released);
			else if (Up)
				Cancel();
		}
	}
	else if (Down)
	{
		const FKey Keys[]{EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six,
		                  EKeys::Seven, EKeys::Eight};
		for (int32 I = 0; I < UE_ARRAY_COUNT(Keys); ++I)
			if (Key == Keys[I]) SelectTool(static_cast<ERetreatTool>(I));
	}
	// All gameplay input is suspended while the construction camera is active.
	return true;
}

void ARetreatBuilder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Camera.IsValid() || !Controller.IsValid() || !Controller->GetPawn() ||
	    Controller->GetViewTarget() != Camera.Get())
	{
		Exit();
		return;
	}
	UpdateCamera(DeltaSeconds);
	FVector Eye, Ray;
	if (ButtonAtMouse() == INDEX_NONE && CursorRay(Eye, Ray))
		Pointer(Eye, Ray, IE_Axis);
	else
		Draft = {};
}
