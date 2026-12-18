#pragma once

#include "MireFluid.h"
#include "MireRunoff.h"

class APawn;
class AActor;

// Time is measured at the mouth. Flight is the travel time to open water.
struct FMireJet
{
	static constexpr float Charge = 1.30f;
	static constexpr float Duration = 4.10f;
	static constexpr float Flight = .31f;
	static constexpr float Stop = 3.36f;
	void Initialize(AActor* Owner);
	void Drain(UProceduralMeshComponent* Jet, float DeltaSeconds);
	void Begin(AActor* Owner, APawn* Player, UProceduralMeshComponent* Warning, bool bReverse, bool bGuided);
	void Drift(struct FArenaWindup& Cues, FVector Origin, float Time) const;
	FVector Direction(float Time) const;
	void Advance(AActor* Owner, APawn* Player, UProceduralMeshComponent* Jet, UProceduralMeshComponent* Warning,
		const FTransform& Head, float Time);

private:
	struct FContact
	{
		float Distance;
		bool bBlocked;
		TWeakObjectPtr<AActor> Rock;
	};
	// A fixed launch history lets the front of the spray keep falling when
	// the jaw sweeps past a pillar. All samples are local to the stationary boss.
	struct FParcel
	{
		FVector Origin;
		FVector Dir;
		float Reach;
		float Arrival;
		int32 Splash;
	};
	struct FSplash
	{
		FVector Point = FVector::ZeroVector;
		int32 FirstParcel = 0;
		float First = -1.f;
		float Last = -1.f;
		bool bBlocked = false;
		TWeakObjectPtr<AActor> Rock;
		FMireRunoff Runoff;
	};
	void SampleCover(AActor* Owner, APawn* Player, UProceduralMeshComponent* Warning);
	FContact Contact(const FVector& Dir) const;
	void Emit(const FVector& Source, float Time);
	void Land(AActor* Owner, APawn* Player, float Time);
	void DrawSplash(const FSplash& Splash, float Time);
	void DrawJet(const FTransform& Head, float Time, UProceduralMeshComponent* Jet);
	void DrawWarning(UProceduralMeshComponent* Warning, float Time);
	FMireFluid Fluid;
	TArray<FParcel> Parcels;
	TArray<FSplash> Splashes;
	TArray<FMirePillar> Pillars;
	FVector LastSource = FVector::ZeroVector;
	FVector Aim = FVector::ForwardVector;
	FVector LastPlayer = FVector::ZeroVector;
	float Range = 0;
	float Sign = 1;
	float LastTime = 0;
	bool bScored = false;
	uint32 CoverRevision = 0;
	TArray<FContact> Cover;
	TArray<TWeakObjectPtr<AActor>,TInlineAllocator<4>> Damaged;
	TArray<FVector> Points;
	TArray<FVector2D> UV;
	TArray<FColor> Colors;
};
