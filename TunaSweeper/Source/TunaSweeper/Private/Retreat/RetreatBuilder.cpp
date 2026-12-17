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
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "InputKeyEventArgs.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Retreat/RetreatBoundary.h"
#include "Retreat/RetreatHouse.h"
#include "Retreat/RetreatGardenActor.h"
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
	static ConstructorHelpers::FObjectFinder<UTexture2D> GardenTools(
	    TEXT("/Game/UI/Retreat/T_RetreatGardenTools.T_RetreatGardenTools"));
	GardenAtlas = GardenTools.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Hologram(
	    TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatPlacement.M_RetreatPlacement"));
	ProjectionMaterial = Hologram.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Avatar(
	    TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatFocus.M_RetreatFocus"));
	WanderMaterial = Avatar.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Trail(
	    TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatDirtTrail.M_RetreatDirtTrail"));
	PathMaterial = Trail.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Slate(
	    TEXT("/Game/Environment/Wildwood/Retreat/Editable/M_RetreatFlagstone.M_RetreatFlagstone"));
	StoneMaterial = Slate.Object;
	PathSurface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Paths"));
	SetRootComponent(PathSurface);
	PathSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PathSurface->SetCanEverAffectNavigation(false);
	PathSurface->SetCastShadow(true);
	Projection = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PlacementPreview"));
	Projection->SetupAttachment(PathSurface);
	Projection->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Projection->SetGenerateOverlapEvents(false);
	Projection->SetCanEverAffectNavigation(false);
	Projection->SetCastShadow(false);
	Projection->SetVisibility(false);
	Projection->SetTranslucentSortPriority(3);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void ARetreatBuilder::BeginPlay()
{
	Super::BeginPlay();
	// Prepare both path sections and the shared solid preview before the first pointer event.
	if (ProjectionMaterial)
	{
		ProjectionInstance = UMaterialInstanceDynamic::Create(ProjectionMaterial, this);
		Projection->SetMaterial(0, ProjectionInstance);
		Projection->SetMaterial(1, ProjectionInstance);
	}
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
	for (auto& Entry : GardenActors)
		if (IsValid(Entry.Value)) Entry.Value->Destroy();
	GardenActors.Reset();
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
	for (const auto& Item : Garden())
		ShowGarden(Item);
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
	Wander.bCheckSpace = true;
	if (bUpperView) RefreshStory();
	GetWorld()->GetSubsystem<URetreatSubsystem>()->MarkDirty();
}

void ARetreatBuilder::Undo()
{
	Cancel();
	if (History.IsEmpty()) return;
	if (History.Last().GardenItem.IsSet())
	{
		const auto Before = History.Pop();
		ApplyGarden(Before.GardenItem.GetValue(), !Before.bRemovedGarden, true);
		return;
	}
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
	PartsMenu = {};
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
	PartsMenu.Grab.Reset();
	Drag.Reset();
	ClearGhost();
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
		PartsMenu.Reveal(Tool);
		RefreshStory();
	}
	else
	{
		Tool = Next;
		PartsMenu.Reveal(Tool);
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

bool ARetreatBuilder::MousePixel(FVector2D& Pixel) const
{
	float X, Y;
	if (!Controller.IsValid() || !Controller->GetMousePosition(X, Y)) return false;
	Pixel = FVector2D(X, Y);
	return true;
}

bool ARetreatBuilder::CursorRay(FVector& Eye, FVector& Dir) const
{
	FVector2D Pixel;
	return MousePixel(Pixel) && Controller->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Eye, Dir);
}

int32 ARetreatBuilder::ButtonAtMouse() const
{
	FVector2D Pixel;
	if (!MousePixel(Pixel)) return INDEX_NONE;
	if (PartsMenu.Contains(Pixel)) return int32(PartsMenu.PartAt(Pixel));
	const int32 Found =
	    Buttons.IndexOfByPredicate([&](const FBox2D& Box) { return Box.bIsValid && Box.IsInside(Pixel); });
	return FMath::Min(Found, int32(ERetreatTool::Passive));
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
		ClearGhost();
		Draft = {};
	}
	else if (Down && Key == EKeys::R && !Drag.IsSet())
	{
		Rotation = (Rotation + 1) % 24;
		ClearGhost();
		Draft = {};
	}
	else if (Down && (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown))
	{
		FVector2D Pixel;
		if (PartsMenu.Grab.IsSet()) return true;
		if (MousePixel(Pixel) && PartsMenu.Contains(Pixel))
			PartsMenu.Scroll(Key == EKeys::MouseScrollUp ? -1 : 1);
		else
			CameraDistance =
			    FMath::Clamp(CameraDistance * (Key == EKeys::MouseScrollUp ? .88f : 1.f / .88f), 850.f, 4200.f);
	}
	else if (Key == EKeys::LeftMouseButton && (Down || Up))
	{
		FVector2D Pixel;
		if (Up && PartsMenu.Grab.IsSet())
		{
			if (MousePixel(Pixel)) PartsMenu.DragTo(Pixel);
			PartsMenu.Grab.Reset();
			return true;
		}
		if (Down && MousePixel(Pixel) && PartsMenu.BeginDrag(Pixel)) return true;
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
	PartsMenu.Advance(DeltaSeconds);
	FVector2D Pixel;
	if (PartsMenu.Grab.IsSet() && MousePixel(Pixel)) PartsMenu.DragTo(Pixel);
	FVector Eye, Ray;
	if (!PartsMenu.Grab.IsSet() && ButtonAtMouse() == INDEX_NONE && CursorRay(Eye, Ray))
		Pointer(Eye, Ray, IE_Axis);
	else
	{
		if (Drag.IsSet()) Drag->LastBrush.Reset();
		ClearGhost();
		Draft = {};
	}
	UpdateWander(DeltaSeconds);
}
