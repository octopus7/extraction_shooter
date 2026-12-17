#include "Retreat/RetreatBuilder.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/HUD.h"
#include "Framework/Commands/InputChord.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "InputKeyEventArgs.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatSave.h"
#include "Retreat/RetreatSubsystem.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UObject/ConstructorHelpers.h"

ARetreatBuilder::ARetreatBuilder()
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Tools(
	    TEXT("/Game/UI/Retreat/T_RetreatConstructionTools.T_RetreatConstructionTools"));
	ToolAtlas = Tools.Object;
	static ConstructorHelpers::FObjectFinder<UTexture2D> Trails(
	    TEXT("/Game/UI/Retreat/T_RetreatPathTools.T_RetreatPathTools"));
	PathAtlas = Trails.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Tint(
	    TEXT("/Game/Prototype/M_Voxel_VertexColor.M_Voxel_VertexColor"));
	PathMaterial = Tint.Object;
	PathSurface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Paths"));
	SetRootComponent(PathSurface);
	PathSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PathSurface->SetCanEverAffectNavigation(false);
	PathSurface->SetCastShadow(false);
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
	Exit(true);
	Super::EndPlay(Reason);
}

void ARetreatBuilder::BindSlot(URetreatSave* Save, ARetreatBoundary* Bounds)
{
	Exit(true);
	for (auto& Entry : Houses)
		if (IsValid(Entry.Value)) Entry.Value->Destroy();
	Houses.Reset();
	History.Reset();
	State = Save;
	Boundary = Bounds;
	Border.Reset();
	PathSurface->ClearAllMeshSections();
	if (!Boundary || !Boundary->Outline->IsClosedLoop() ||
	    !Boundary->Outline->ConvertSplineToPolyLine(ESplineCoordinateSpace::World, 4.f, Border) || Border.Num() < 3)
	{
		Boundary = nullptr;
		UpdateLawn();
		return;
	}
	if (Lawn.IsEmpty()) CacheLawn();
	for (const auto& Plan : Buildings())
		ShowBuilding(Plan);
	RebuildPaths();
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

ARetreatBuilder::FEdit& ARetreatBuilder::Remember()
{
	if (History.Num() >= 32) History.RemoveAt(0);
	return History.AddDefaulted_GetRef();
}

void ARetreatBuilder::Apply(const FRetreatPlan& Plan, bool bUndo)
{
	const int32 Index = State->Buildings.IndexOfByPredicate([&](const auto& P) { return P.Id == Plan.Id; });
	if (!bUndo)
	{
		FRetreatPlan& Before = Remember().Plan;
		if (Index != INDEX_NONE)
			Before = State->Buildings[Index];
		else
			Before.Id = Plan.Id;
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
	if (!History.Last().Paths.IsEmpty())
	{
		for (const auto& Entry : History.Last().Paths)
		{
			if (Entry.Value == ERetreatPath::Grass)
				State->Paths.Remove(Entry.Key);
			else
				State->Paths.Add(Entry.Key, Entry.Value);
		}
		History.Pop();
		RebuildPaths();
		GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
		return;
	}
	const auto Before = History.Pop();
	Apply(Before.Plan, true);
}

bool ARetreatBuilder::CanStart(const ATunaSweeperPlayerController* PC) const
{
	const auto* Character = PC ? Cast<ATunaSweeperTopDownCharacter>(PC->GetPawn()) : nullptr;
	return Character && !Character->IsDead() && !Character->IsMountedInVehicle() && !Character->IsHidden() &&
	       Character->GetActorEnableCollision() && PC->IsLocalPlayerController() && !PC->IsPaused() &&
	       !PC->IsInventoryUiOpen() && !PC->IsPauseMenuOpen() && !PC->IsTutorialChoiceOpen() &&
	       !PC->IsDialogueSequenceActive() && !PC->IsHousingModeOpen() && !PC->IsMoveInputIgnored() &&
	       !PC->IsLookInputIgnored();
}

void ARetreatBuilder::Enter(ATunaSweeperPlayerController* PC)
{
	if (!CanStart(PC) || !Boundary || !State) return;
	auto* View = GetWorld()->SpawnActor<ACameraActor>();
	if (!View) return;
	Camera = View;
	Controller = PC;
	Player = CastChecked<ATunaSweeperTopDownCharacter>(PC->GetPawn());
	View->GetCameraComponent()->bConstrainAspectRatio = false;
	View->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
	View->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.f;
	View->GetCameraComponent()->SetFieldOfView(55);
	Tool = ERetreatTool::Floor;
	bUpperView = false;
	// The combat hotbar also labels V. Leave it hidden for the entire build session.
	if (auto* HUD = PC->GetGameHudWidget())
	{
		HudVisibility = static_cast<uint8>(HUD->GetVisibility());
		HUD->SetVisibility(ESlateVisibility::Collapsed);
	}
	ResumeEditing();
	SetActorTickEnabled(true);
}

void ARetreatBuilder::Exit(bool bTeardown)
{
	if (!bWalking && (Controller.IsValid() || Player.IsValid()) && !RestorePlayer(bTeardown)) return;
	ResetInput();
	SetActorTickEnabled(false);
	if (auto* PC = Controller.Get(); PC && HudVisibility.IsSet())
		if (auto* HUD = PC->GetGameHudWidget())
			HUD->SetVisibility(static_cast<ESlateVisibility>(HudVisibility.GetValue()));
	bWalking = false;
	Player.Reset();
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
	if (!IsEditing() || Next >= ERetreatTool::Passive) return;
	Cancel();
	if (Next == ERetreatTool::Close)
		Exit();
	else if (Next == ERetreatTool::Walk)
		RestorePlayer();
	else if (Next == ERetreatTool::Undo)
		Undo();
	else if (Next == ERetreatTool::ToggleStory)
	{
		bUpperView = !bUpperView;
		if (Tool != ERetreatTool::Erase) Tool = bUpperView ? ERetreatTool::Upper : ERetreatTool::Floor;
		RefreshStory();
	}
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
		const int32 Found =
		    Buttons.IndexOfByPredicate([&](const FBox2D& Box) { return Box.IsInside(FVector2D(X, Y)); });
		return FMath::Min(Found, int32(ERetreatTool::Passive));
	}
	return INDEX_NONE;
}

bool ARetreatBuilder::HandleKey(ATunaSweeperPlayerController* PC, const FInputKeyEventArgs& Params)
{
	const FKey Key = Params.Key;
	const bool Down = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	const bool Up = Params.Event == IE_Released;
	if (!Controller.IsValid())
	{
		if (Key != EKeys::B || !Down || !CanStart(PC)) return false;
		Enter(PC);
		return true;
	}
	if (Controller.Get() != PC) return false;
	if (bWalking)
	{
		if (Key != EKeys::V && Key != EKeys::B) return false;
		if (Down && CanStart(PC) && Player.Get() == PC->GetPawn())
		{
			if (Key == EKeys::V)
				ResumeEditing();
			else
				Exit();
		}
		return true;
	}
	if (Up) Held.Remove(Key);
	if (Down && Key != EKeys::MouseScrollUp && Key != EKeys::MouseScrollDown) Held.Add(Key);
	if (Down && Key == EKeys::B)
		Exit();
	else if (Down && Key == EKeys::V)
		SelectTool(ERetreatTool::Walk);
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
		SelectTool(ERetreatTool::ToggleStory);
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
			if (Down && Button != int32(ERetreatTool::Passive))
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
		const FKey Keys[]{EKeys::One, EKeys::Two,   EKeys::Three, EKeys::Four, EKeys::Five,
		                  EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero};
		static_assert(UE_ARRAY_COUNT(Keys) == int32(ERetreatTool::Undo));
		for (int32 I = 0; I < UE_ARRAY_COUNT(Keys); ++I)
			if (Key == Keys[I]) SelectTool(static_cast<ERetreatTool>(I));
	}
	// All gameplay input is suspended while the construction camera is active.
	return true;
}

void ARetreatBuilder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Camera.IsValid() || !Controller.IsValid() || !Player.IsValid() || Controller->GetPawn() != Player.Get() ||
	    (!bWalking && Controller->GetViewTarget() != Camera.Get()) || Player->IsDead())
	{
		Exit(true);
		return;
	}
	if (bWalking) return;
	UpdateCamera(DeltaSeconds);
	FVector Eye, Ray;
	if (ButtonAtMouse() == INDEX_NONE && CursorRay(Eye, Ray))
		Pointer(Eye, Ray, IE_Axis);
	else
	{
		if (Drag.IsSet()) Drag->LastBrush.Reset();
		Draft = {};
	}
}
