#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Retreat/RetreatLayout.h"
#include "Retreat/RetreatBuildMenu.h"
#include "RetreatBuilder.generated.h"

class ACameraActor;
class AHUD;
class ARetreatBoundary;
class ARetreatGardenActor;
class ARetreatHouse;
class ATunaSweeperPlayerController;
class ATunaSweeperTopDownCharacter;
class UCanvas;
class UMeshComponent;
class URetreatSave;
class UTexture2D;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FProcMeshSection;
struct FInputKeyEventArgs;

/** Material assignments on a visible part of the player's current outfit, held through GC. */
USTRUCT()
struct FRetreatAvatarPart
{
	GENERATED_BODY()

	TWeakObjectPtr<UMeshComponent> Mesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> Overrides;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Overlay = nullptr;
	bool bCastShadow = false;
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
	const TArray<FRetreatGardenItem>& Garden() const;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRenderFor(APlayerController* OwnerPC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir) override;

private:
	struct FEdit
	{
		FRetreatPlan Plan;
		TMap<FIntPoint, ERetreatPath> Paths;
		TOptional<FRetreatGardenItem> GardenItem;
		bool bRemovedGarden = false;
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
		TOptional<bool> LiftStones;
		TOptional<FVector2D> LastBrush;
		TSet<FIntPoint> Stroke;
		FVector GardenStart = FVector::ZeroVector;
		TOptional<FRetreatGardenItem> GardenItem;
	};
	struct FGhostBox
	{
		FVector Center, Size;
		FQuat Rotation = FQuat::Identity;
		bool operator==(const FGhostBox& Other) const
		{
			return Center == Other.Center && Size == Other.Size && Rotation == Other.Rotation;
		}
	};
	struct FDraft
	{
		FRetreatPlan Plan;
		FVector Eye = FVector::ZeroVector;
		FVector Ray = FVector::ZeroVector;
		TArray<FGhostBox> Pieces;
		TSet<FIntPoint> PathCells;
		TOptional<FRetreatGardenItem> GardenItem;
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
	void BeginWander();
	void EndWander();
	bool FindWanderStart(FVector& Spot) const;
	void HoverPlayer(const FVector& Eye, const FVector& Ray);
	void UpdateWander(float DeltaSeconds);
	bool WanderStep(const FVector& From, FVector& To) const;
	bool ChooseWanderGoal(const FVector& From);
	bool RestorePlayer(bool bTeardown = false);
	bool FindReturnSpot(FVector& OutPosition) const;
	void Cancel();
	void UpdateCamera(float DeltaSeconds);
	void AttachOverlay(AHUD* HUD, UCanvas* DebugCanvas);
	bool CanStart(const ATunaSweeperPlayerController* PC) const;
	bool CursorRay(FVector& Eye, FVector& Dir) const;
	bool MousePixel(FVector2D& Pixel) const;
	int32 ButtonAtMouse() const;
	void ShowBuilding(const FRetreatPlan& Plan);
	void RefreshStory();
	void Apply(const FRetreatPlan& Plan, bool bUndo);
	FEdit& Remember();
	void Undo();
	void DraftPath(FVector Point, bool bStart);
	void PaintPath();
	void RebuildPaths();
	void MakePathMesh(FProcMeshSection& Soil, FProcMeshSection& Stones, bool bPreview) const;
	void UpdateGhost();
	void ClearGhost();
	void DraftGarden(FVector Point, bool bStart);
	bool PickGardenForErase();
	bool GardenOverlaps(FVector Center, const FQuat& Facing, FVector2D HalfSize) const;
	void ShowGarden(const FRetreatGardenItem& Item);
	void ApplyGarden(const FRetreatGardenItem& Item, bool bRemove, bool bUndo);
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
	void PreviewStair(const FRetreatStair& Stair);
	void DraftErase(FVector Point, const FTarget& Target);
	FTarget TraceWalls(FVector Eye, FVector Ray) const;
	FName ValidateTile(const FRetreatPlan& Plan, FIntPoint Cell) const;
	FName ValidateAccess(const FRetreatPlan& Plan) const;
	bool HasDoorSpace(const FRetreatPlan& Plan, const FRetreatOpening& Opening) const;
	void PreviewWall(const RetreatLayout::FWall& Wall, double A, double B, double Bottom, double Top);

	UPROPERTY(Transient) TObjectPtr<URetreatSave> State;
	UPROPERTY() TObjectPtr<UTexture2D> ToolAtlas;
	UPROPERTY() TObjectPtr<UTexture2D> PathAtlas;
	UPROPERTY() TObjectPtr<UTexture2D> GardenAtlas;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Projection;
	UPROPERTY() TObjectPtr<UMaterialInterface> ProjectionMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ProjectionInstance;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> PathSurface;
	UPROPERTY() TObjectPtr<UMaterialInterface> PathMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> StoneMaterial;
	UPROPERTY(Transient) TObjectPtr<ARetreatBoundary> Boundary;
	UPROPERTY(Transient) TMap<FGuid, TObjectPtr<ARetreatHouse>> Houses;
	UPROPERTY(Transient) TMap<FGuid, TObjectPtr<ARetreatGardenActor>> GardenActors;
	TArray<FGhostBox> LastPieces;
	TSet<FIntPoint> LastPathCells;
	TOptional<FRetreatGardenItem> LastGarden;
	ERetreatTool LastPreviewTool = ERetreatTool::Passive;
	TWeakObjectPtr<ATunaSweeperPlayerController> Controller;
	TWeakObjectPtr<ATunaSweeperTopDownCharacter> Player;
	UPROPERTY() TObjectPtr<UMaterialInterface> WanderMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WanderTint;
	UPROPERTY(Transient) TArray<FRetreatAvatarPart> AvatarParts;
	struct FWander
	{
		TOptional<FVector> Goal;
		TOptional<FVector> Avoid;
		float Age = 0.f;
		float Rest = .85f;
		float Speed = 0.f;
		float Cooldown = 0.f;
		float Strength = 0.f;
		bool bTinted = false;
		bool bCheckSpace = false;
		bool bEscaping = false;
	};
	FWander Wander;
	FVector ReturnPosition = FVector::ZeroVector;
	FGuid PreviousInterior;
	uint8 MovementMode = 0;
	uint8 CustomMovement = 0;
	bool bWalking = false;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<AActor> PreviousView;
	TOptional<uint8> HudVisibility;
	FRetreatBuildMenu PartsMenu;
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
