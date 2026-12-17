#pragma once

#include "Engine/Canvas.h"
#include "GameFramework/HUD.h"

namespace ArenaGauge
{
	// The short bar fills as the shell breaks, then drains while the organ is exposed.
	inline void Draw(AHUD& HUD, const UCanvas& Canvas, float HealthFraction, float StaggerFraction, bool bExposed)
	{
		const float W = FMath::Min(Canvas.ClipX * .46f, 740.f);
		const float X = (Canvas.ClipX - W) * .5f;
		const float Y = Canvas.ClipY * .045f;
		const float S = FMath::Clamp(Canvas.ClipY / 810.f, .4f, 1.25f);
		HUD.DrawRect(FLinearColor(.012f,.018f,.027f,.95f), X-5*S, Y-5*S, W+10*S, 32*S);
		HUD.DrawRect(FLinearColor(.14f,.03f,.04f), X, Y, W, 14*S);
		HUD.DrawRect(FLinearColor(.92f,.07f,.11f), X, Y, W*HealthFraction, 14*S);
		for (int32 i=1; i<10; ++i)
			HUD.DrawRect(FLinearColor(0,0,0,.6f), X+W*i/10, Y, 2*S, 14*S);
		HUD.DrawRect(bExposed ? FLinearColor(.03f,.95f,1) : FLinearColor(1,.57f,.09f),
			X, Y+17*S, W*StaggerFraction, 5*S);
	}
}
