#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Retreat/RetreatLayout.h"
#include "RetreatBuilder.generated.h"

class ACameraActor;
class AHUD;
class ARetreatBoundary;
class ARetreatHouse;
class ATunaSweeperPlayerController;
class ATunaSweeperTopDownCharacter;
class UCanvas;
class URetreatSave;
class UTexture2D;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FInputKeyEventArgs;

enum class ERetreatTool : uint8
{
	Floor, Porch, Door, Window, Finish, Erase, Stairs, Upper, DirtPath, StonePath,
	Undo, Close, ToggleStory, Walk, Passive
};

/** Local build session. A slot owns its plans and actors are rebuilt from those plans. */
UCLASS(Transient, NotBlueprintable)
class TUNASWEEPER_API ARetreatBuilder : public AActor
{
	GENERATED_BODY()

public:
	ARetreatBuilder();
	void BindSlot(URetreatSave* Save, ARetreatBoundary* Bounds);
	bool HandleKey(ATunaSweeperPlayerController* OwnerPC, const FInputKeyEventArgs& Params);
	void ResetInput();
	bool IsEditing() const { return Controller.IsValid() && !bWalking; }
	bool IsWalking() const { return Controller.IsValid() && bWalking; }
	bool IsOperating() const { return IsEditing() && (!Held.IsEmpty() || Drag.IsSet()); }
	void SelectTool(ERetreatTool Next);
	bool Pointer(FVector Eye, FVector Ray, EInputEvent Event);
	const TArray<FRetreatPlan>& Buildings() const;
	const TMap<FIntPoint, ERetreatPath>& Paths() const;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRenderFor(APlayerController* OwnerPC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir) override;

private:
	struct FEdit
	{
		FRetreatPlan Plan;
		TMap<FIntPoint, ERetreatPath> Paths;
	};
	struct FDrag
	{
		FRetreatPlan Base;
		FIntPoint Start = FIntPoint::ZeroValue;
		FGuid Moving;
		int32 GrabOffset = 0;
		FVector StairOffset = FVector::ZeroVector;
		int32 StairFacing = 0;
		bool bPath = false;
		TOptional<FVector2D> LastBrush;
		TSet<FIntPoint> Stroke;
	};
	struct FDraft
	{
		FRetreatPlan Plan;
		FVector Eye = FVector::ZeroVector;
		FVector Ray = FVector::ZeroVector;
		TArray<FVector> Lines;
		FIntPoint Dimensions = FIntPoint::ZeroValue;
		FName Error;
		bool bUnchanged = false;
		bool bPath = false;
	};
	struct FTarget
	{
		const FRetreatPlan* Plan = nullptr;
		RetreatLayout::FWall Wall{};
		double Distance = TNumericLimits<double>::Max();
		int32 Along = 0;
		const FRetreatOpening* Opening = nullptr;
	};

	void Enter(ATunaSweeperPlayerController* PC);
	void Exit(bool bTeardown = false);
	void ResumeEditing();
	bool RestorePlayer(bool bTeardown = false);
	bool FindReturnSpot(FVector& OutPosition) const;
	void Cancel();
	void UpdateCamera(float DeltaSeconds);
	void AttachOverlay(AHUD* HUD, UCanvas* DebugCanvas);
	bool CanStart(const ATunaSweeperPlayerController* PC) const;
	bool CursorRay(FVector& Eye, FVector& Dir) const;
	int32 ButtonAtMouse() const;
	void ShowBuilding(const FRetreatPlan& Plan);
	void RefreshStory();
	void Apply(const FRetreatPlan& Plan, bool bUndo);
	FEdit& Remember();
	void Undo();
	void DraftPath(FVector Point, bool bStart);
	void PaintPath();
	void RebuildPaths();
	void CacheLawn();
	void UpdateLawn();
	bool PathTouchesFloor(const FRetreatPlan& Plan, FIntPoint Cell) const;
	bool InBounds(FVector Center, const FQuat& Facing, double Radius) const;
	bool HasGroundCover(FVector Center, const FQuat& Facing, double Radius) const;
	void DraftFloor(FVector Point, bool bStart);
	void DraftWall(const FTarget& Target, bool bStart);
	void DraftUpper(FVector Point, bool bStart, bool bErase);
	void DraftStairs(FVector Point, bool bStart);
	bool PickStair(FVector Eye, FVector Ray, const FRetreatPlan*& Plan, const FRetreatStair*& Stair,
		double Nearest = TNumericLimits<double>::Max()) const;
	void StairOutline(const FRetreatPlan& Plan, const FRetreatStair& Stair);
	void DraftErase(FVector Point, const FTarget& Target);
	FTarget TraceWalls(FVector Eye, FVector Ray) const;
	FName ValidateTile(const FRetreatPlan& Plan, FIntPoint Cell) const;
	FName ValidateAccess(const FRetreatPlan& Plan) const;
	bool HasDoorSpace(const FRetreatPlan& Plan, const FRetreatOpening& Opening) const;
	void Outline(const FRetreatPlan& Plan, const RetreatLayout::FWall& Wall, double A, double B, double Bottom, double Top);

	UPROPERTY(Transient) TObjectPtr<URetreatSave> State;
	UPROPERTY() TObjectPtr<UTexture2D> ToolAtlas;
	UPROPERTY() TObjectPtr<UTexture2D> PathAtlas;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> PathSurface;
	UPROPERTY() TObjectPtr<UMaterialInterface> PathMaterial;
	UPROPERTY(Transient) TObjectPtr<ARetreatBoundary> Boundary;
	UPROPERTY(Transient) TMap<FGuid, TObjectPtr<ARetreatHouse>> Houses;
	TWeakObjectPtr<ATunaSweeperPlayerController> Controller;
	TWeakObjectPtr<ATunaSweeperTopDownCharacter> Player;
	FVector ReturnPosition = FVector::ZeroVector;
	FGuid PreviousInterior;
	uint8 MovementMode = 0;
	uint8 CustomMovement = 0;
	bool bWalking = false;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<AActor> PreviousView;
	TOptional<uint8> HudVisibility;
	TArray<FBox2D> Buttons;
	TArray<FVector> Border;
	TArray<FVector> UpperGuides;
	FName Notice;
	double NoticeUntil = 0;
	struct FGrassInstance
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
		int32 Index;
		FTransform Original;
		bool bCovered = false;
	};
	TArray<FGrassInstance> Lawn;
	TArray<FEdit> History;
	TOptional<FDrag> Drag;
	FDraft Draft;
	ERetreatTool Tool = ERetreatTool::Floor;
	int32 Rotation = 0;
	int32 StairFacing = 0;
	bool bUpperView = false;
	float CameraYaw = -28.f;
	float CameraDistance = 2200.f;
	FVector Focus = FVector(300, -1000, 0);
	TSet<FKey> Held;
	FDelegateHandle HudHandle;
	TWeakObjectPtr<AHUD> OverlayHUD;
	bool bPreviousOverlays = false;
};
