#include "PlayerHitFeedback.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GlobalRenderResources.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

FVector FPlayerHitFeedback::Toward(const FDamageEvent& Event, FVector Victim, const AActor* Source)
{
	if (Event.IsOfType(FPointDamageEvent::ClassID))
	{
		const FVector Travel = static_cast<const FPointDamageEvent&>(Event).ShotDirection;
		if (!Travel.ContainsNaN() && Travel.SizeSquared2D()>UE_SMALL_NUMBER)
			return -Travel.GetSafeNormal2D();
	}
	if (Event.IsOfType(FRadialDamageEvent::ClassID))
		return (static_cast<const FRadialDamageEvent&>(Event).Origin-Victim).GetSafeNormal2D();
	return Source ? (Source->GetActorLocation()-Victim).GetSafeNormal2D() : FVector::ZeroVector;
}

bool FPlayerHitFeedback::Register(FVector Source, bool bHeavy, double Now)
{
	// Keep two distinct directions. Buckshot or several simultaneous contacts
	// from the same side share a single flash and a single sound.
	if (!Source.IsNearlyZero())
	{
		FFlash* Slot = &Flashes[0];
		for (FFlash& Flash : Flashes)
		{
			const double Age = Now-Flash.Start;
			if (Age<Flash.Duration() && (Source|Flash.Source)>.86)
			{
				if (Age<.15 && (!bHeavy || Flash.bHeavy)) return false;
				Slot = &Flash;
				break;
			}
			if (Flash.Start<Slot->Start) Slot = &Flash;
		}
		// A fast sequence renews the bearing without strobing the high
		// contrast layer on each pellet. A stronger blow still takes priority.
		const bool bFlash = Now-Slot->Start >= Slot->Duration() || (Source|Slot->Source)<=.86 ||
			(bHeavy && !Slot->bHeavy);
		*Slot = {Source,Now,bHeavy,bFlash};
	}
	if (Now-LastSound<.12 && (!bHeavy || bLastHeavy)) return false;
	bLastHeavy = bHeavy;
	LastSound = Now;
	return true;
}

namespace
{
	// Draw on the per-player canvas after the world pass, independent of
	// spring-arm length, arena camera zoom and scene exposure.
	void DrawPlayerHitEdge(UCanvas& Canvas, FVector2D Dir, float Time, bool bHeavy, bool bFlash)
	{
		const FVector2D Half(Canvas.SizeX*.5,Canvas.SizeY*.5);
		const double Unit = FMath::Min(Half.X/720.,Half.Y/540.);
		const bool bSide = FMath::Abs(Dir.X)*Half.Y > FMath::Abs(Dir.Y)*Half.X;
		const FVector2D Out = bSide ? FVector2D(FMath::Sign(Dir.X),0) : FVector2D(0,FMath::Sign(Dir.Y));
		const FVector2D Along(-Out.Y,Out.X);
		const double Depth = bSide ? Half.X : Half.Y;
		const double Limit = (bSide ? Half.Y : Half.X)-64.*Unit;
		const double Shift = FMath::Clamp(Depth*(Dir|Along)/(Dir|Out),-Limit,Limit);
		const FVector2D Anchor = Half + Out*Depth + Along*Shift;
		const float Burst = bFlash ? 1.f-FMath::SmoothStep(.075f,.38f,Time) : 0.f;
		const float Fade = 1.f-FMath::SmoothStep(.18f,1.f,Time);
		const float Spread = FMath::SmoothStep(0.f,.33f,Time);
		const double Width = Unit*(bHeavy ? 346. : 254.)*(.87+.13*Spread);
		const double Height = Unit*(bHeavy ? 1. : .76);
		FCanvasTriangleItem Ink(FCanvasUVTri{},GWhiteTexture);
		Ink.BlendMode = SE_BLEND_Translucent;
		constexpr int32 Steps = 40;
		Ink.TriangleList.Reset(10*Steps);
		auto Triangle = [&Ink](FVector2D A,FVector2D B,FVector2D C,FLinearColor CA,FLinearColor CB,FLinearColor CC)
		{
			auto& Face = Ink.TriangleList.AddDefaulted_GetRef();
			Face.V0_Pos = A;
			Face.V1_Pos = B;
			Face.V2_Pos = C;
			Face.V0_UV = Face.V1_UV = Face.V2_UV = FVector2D::ZeroVector;
			Face.V0_Color = CA;
			Face.V1_Color = CB;
			Face.V2_Color = CC;
		};
		// A broad dark falloff under a hot, tapered crescent. The white core
		// falls away first, leaving the bearing visible against bright water.
		auto Stroke = [&](double Span,double Y,double Thickness,FLinearColor A,FLinearColor B)
		{
			FVector2D PrevA = Anchor, PrevB = Anchor;
			FLinearColor PrevCA = A, PrevCB = B;
			for (int32 I=0; I<=Steps; ++I)
			{
				const double T = 2.*I/Steps-1.;
				const double Bow = 1.-T*T;
				const float Alpha = float(Bow*Bow);
				const FVector2D Start = Anchor+Along*(Width*Span*T)-Out*(Height*Bow*Y);
				const FVector2D End = Start-Out*(Height*Bow*Thickness);
				const FLinearColor CA(A.R,A.G,A.B,A.A*Alpha);
				const FLinearColor CB(B.R,B.G,B.B,B.A*Alpha);
				if (I>0)
				{
					Triangle(PrevA,Start,End,PrevCA,CA,CB);
					Triangle(PrevA,End,PrevB,PrevCA,CB,PrevCB);
				}
				PrevA=Start;
				PrevB=End;
				PrevCA=CA;
				PrevCB=CB;
			}
		};
		if (Burst>0.f)
			Stroke(2.85,0,310.,{.009f,.001f,.016f,.67f*Burst},{.006f,.001f,.012f,0});
		Stroke(1.86,0,151.+76.*Burst,{.017f,.002f,.009f,.55f*Fade+.38f*Burst},{.008f,.002f,.01f,0});
		Stroke(1.25,0,61.+35.*Burst,{1.f,.052f,.01f,.91f*Fade},{.63f,.012f,.008f,0});
		Stroke(.91,2.,16.+5.*Spread,{1.f,.46f,.085f,.72f*Fade},{1.f,.044f,.009f,.95f*Fade});
		Stroke(.76,5.+4.*Spread,4.+14.*Burst,{1.f,.99f,.9f,.8f*Fade+.2f*Burst},{1.f,.85f,.67f,.98f*Burst});
		Canvas.DrawItem(Ink);
	}
}

bool FPlayerHitFeedback::Draw(UCanvas& Canvas, const FRotator& View, double Now) const
{
	const FRotationMatrix Basis(View);
	bool bActive = false;
	for (const FFlash& Flash : Flashes)
	{
		const float T = float((Now-Flash.Start)/Flash.Duration());
		if (T<0.f || T>=1.f) continue;
		const FVector2D Bearing(Flash.Source|Basis.GetUnitAxis(EAxis::Y), -(Flash.Source|Basis.GetUnitAxis(EAxis::Z)));
		if (!Bearing.IsNearlyZero() && Canvas.SizeX>0 && Canvas.SizeY>0)
			DrawPlayerHitEdge(Canvas,Bearing,T,Flash.bHeavy,Flash.bFlash);
		bActive = true;
	}
	return bActive;
}

void ATunaSweeperTopDownCharacter::ClientPlayerHit_Implementation(FVector_NetQuantizeNormal TowardSource, bool bHeavy)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || bIsDead) return;
	AHUD* HUD = PC->GetHUD();
	if (PlayerHits && PlayerHits->HUD.Get()!=HUD) ClearPlayerHits();
	if (!PlayerHits) PlayerHits = MakeShared<FPlayerHitFeedback>();
	if (PlayerHits->Register(TowardSource,bHeavy,GetWorld()->GetTimeSeconds()))
	{
		UGameplayStatics::PlaySound2D(this,bHeavy ? PlayerHeavyHitSound.Get() : PlayerHitSound.Get(),
			bHeavy ? .90f : .80f,1.f,0.f,nullptr,this,false);
	}
	if (HUD && !PlayerHits->HUD.IsValid())
	{
		PlayerHits->HUD = HUD;
		PlayerHits->bEnabledOverlays = !HUD->bShowOverlays;
		HUD->bShowOverlays = true;
		HUD->AddPostRenderedActor(this);
	}
}

void ATunaSweeperTopDownCharacter::PostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	Super::PostRenderFor(PC,Canvas,CameraPosition,CameraDir);
	if (!PlayerHits || !Canvas || !PC) return;
	if (PC!=GetController() || bIsDead || !PlayerHits->Draw(*Canvas,CameraDir.Rotation(),GetWorld()->GetTimeSeconds()))
		ClearPlayerHits();
}

void ATunaSweeperTopDownCharacter::ClearPlayerHits()
{
	if (!PlayerHits) return;
	if (AHUD* HUD = PlayerHits->HUD.Get())
	{
		HUD->RemovePostRenderedActor(this);
		if (PlayerHits->bEnabledOverlays && !HUD->PostRenderedActors.ContainsByPredicate([](AActor* Actor){ return IsValid(Actor); }))
			HUD->bShowOverlays = false;
	}
	PlayerHits.Reset();
}
