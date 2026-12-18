#pragma once

#include "CoreMinimal.h"

class AHUD;
class UCanvas;
struct FDamageEvent;

struct FPlayerHitFeedback
{
	// Source points back toward the incoming threat, in world XY.
	static FVector Toward(const FDamageEvent& Event, FVector Victim, const AActor* Source);
	struct FFlash
	{
		FVector Source = FVector::ZeroVector;
		double Start = -1.;
		bool bHeavy = false;
		bool bFlash = true;
		double Duration() const { return bHeavy ? .53 : .38; }
	};
	FFlash Flashes[2];
	double LastSound = -1.;
	bool bLastHeavy = false;
	TWeakObjectPtr<AHUD> HUD;
	bool bEnabledOverlays = false;

	bool Register(FVector Source, bool bHeavy, double Now);
	bool Draw(UCanvas& Canvas, const FRotator& View, double Now) const;
};
