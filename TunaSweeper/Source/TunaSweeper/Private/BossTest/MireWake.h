#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

// A single batched surface for the shallow-water effects in the two test encounters.
// UV0 addresses the artwork. UV1.x selects a foam ring, bubble or spray droplet.
struct FMireWake
{
	// Optional shoreline query. Zero on dry ground, otherwise the radius
	// available for a ring without running over the bank, in cm.
	using FWaterRadius = float (*)(const FVector&);
	void Initialize(UWorld* World, FWaterRadius InWaterRadius = nullptr);
	void Tick(float DeltaSeconds, const FVector& Player);
	void Splash(const FVector& WorldLocation, float Radius);
	void Erupt(const FVector& WorldLocation, float Radius);
	void Strike(const FVector& WorldLocation, float Radius, float Water);
	void Ripple(const FVector& WorldLocation, float Radius);
	void Reset();
	void Boil(FVector Point, float Charge) { BoilCenter = Point; BoilCharge = Charge; }

private:
	struct FSource
	{
		FVector Center;
		float Offset, Period, Size;
	};
	struct FEvent
	{
		FVector Center;
		float Radius, Age;
		bool bRippleOnly;
		bool bHighSpray = false;
		float Impact = 0.f;
	};

	void Quad(const FVector& Center, float Width, float Height, int32 Kind, float Opacity, float Rotation = 0);
	void DrawSplash(const FEvent& Event);
	void DrawCrown(const FEvent& Event);
	TArray<FVector> Jets;
	TArray<FColor> Foam;
	int32 Crowns = 0;
	TWeakObjectPtr<UProceduralMeshComponent> Batch;
	TArray<FVector> Positions;
	TArray<FVector2D> Data;
	TArray<FColor> Tints;
	TArray<FEvent> Events;
	TArray<FSource> Sources;
	TArray<TWeakObjectPtr<AActor>> Piers;
	FVector LastStep = FVector::ZeroVector;
	FVector BoilCenter = FVector::ZeroVector;
	float BoilCharge = 0.f;
	float Time = 0;
	int32 Count = 0;
	FWaterRadius WaterRadius = nullptr;
};
