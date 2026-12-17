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
class UCanvas;
class URetreatSave;
struct FInputKeyEventArgs;

enum class ERetreatTool : uint8 { Floor, Porch, Door, Window, Finish, Erase, Stairs, Upper, Undo, Close };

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
	bool IsEditing() const { return Controller.IsValid(); }
	bool IsOperating() const { return IsEditing() && (!Held.IsEmpty() || Drag.IsSet()); }
	void SelectTool(ERetreatTool Next);
	bool Pointer(FVector Eye, FVector Ray, EInputEvent Event);
	const TArray<FRetreatPlan>& Buildings() const;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRenderFor(APlayerController* OwnerPC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir) override;

private:
	struct FDrag
	{
		FRetreatPlan Base;
		FIntPoint Start = FIntPoint::ZeroValue;
		FGuid Moving;
		int32 GrabOffset = 0;
		FVector StairOffset = FVector::ZeroVector;
		int32 StairFacing = 0;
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
	void Exit();
	void Cancel();
	void UpdateCamera(float DeltaSeconds);
	void AttachOverlay(AHUD* HUD, UCanvas* DebugCanvas);
	bool CanStart(const ATunaSweeperPlayerController* PC) const;
	bool CursorRay(FVector& Eye, FVector& Dir) const;
	int32 ButtonAtMouse() const;
	void ShowBuilding(const FRetreatPlan& Plan);
	void RefreshStory();
	void Apply(const FRetreatPlan& Plan, bool bUndo);
	void Undo();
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
	bool CanReplace(const FRetreatPlan& Plan) const;
	void Outline(const FRetreatPlan& Plan, const RetreatLayout::FWall& Wall, double A, double B, double Bottom, double Top);

	UPROPERTY(Transient) TObjectPtr<URetreatSave> State;
	UPROPERTY(Transient) TObjectPtr<ARetreatBoundary> Boundary;
	UPROPERTY(Transient) TMap<FGuid, TObjectPtr<ARetreatHouse>> Houses;
	TWeakObjectPtr<ATunaSweeperPlayerController> Controller;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<AActor> PreviousView;
	TOptional<uint8> HudVisibility;
	TArray<FBox2D> Buttons;
	TArray<FVector> Border;
	TArray<FVector> UpperGuides;
	FName Notice;
	double NoticeUntil = 0;
	TArray<FRetreatPlan> History;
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
