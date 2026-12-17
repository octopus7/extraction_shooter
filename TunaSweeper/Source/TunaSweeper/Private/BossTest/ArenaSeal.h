#pragma once

#include "CoreMinimal.h"

class UBoxComponent;
class UStaticMeshComponent;

// One stationary threshold per arena. Its lifetime spans boss and pawn respawns.
struct FArenaSeal
{
	enum class EStyle { Briars, Rockfall };
	void Initialize(UWorld* World, EStyle InStyle);
	void Reset();
	bool Started() const { return Closing > 0.f; }
	float FrameEntrance(FVector& Subject, float Trigger, float Approach) const;
	float Advance(float DeltaSeconds, bool bDefeated, TFunctionRef<void(FVector, float)> Impact);

private:
	static constexpr float Lead = 1.10f;
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Foot;
		FRotator Rotation;
		FVector Scale;
		float Delay;
		float Travel;
	};
	TWeakObjectPtr<UBoxComponent> Barrier;
	TArray<FPiece> Pieces;
	EStyle Style = EStyle::Briars;
	float Closing = 0.f;
	float Opening = 0.f;
};
