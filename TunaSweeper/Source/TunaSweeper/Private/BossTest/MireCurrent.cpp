#include "MireCurrent.h"

#include "MireSurge.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace MireCurrent
{
	TAutoConsoleVariable<float> Scale(TEXT("ts.Mire.Current"),1.f,
		TEXT("Tentacle surge water only. 0 disables drift and streaks, 1 is standard, 2 is maximum."));
	constexpr int32 Slot = 1;
	constexpr int32 Ribbons = 108;
	constexpr float PushSeconds = .54f;
}

void FMireCurrent::Begin(bool bGuided)
{
	Previous = 0;
	PushStart = -1;
	Difficulty = bGuided ? .5f : 1.f;
}

void FMireCurrent::Advance(UProceduralMeshComponent* Mesh, APawn* Player, const FVector& Offset,
	TConstArrayView<float> Stops, float Elapsed, float Radius, bool bCrossing, bool bExposed)
{
	const float Scale = Difficulty * FMath::Clamp(MireCurrent::Scale.GetValueOnGameThread(),0.f,2.f);
	const float Last = Previous;
	Previous = Elapsed;
	if (Scale <= 0.f)
	{
		PushStart = -1.f;
		if (!Points.IsEmpty() && Mesh->IsMeshSectionVisible(MireCurrent::Slot))
			Mesh->SetMeshSectionVisible(MireCurrent::Slot,false);
		return;
	}
	Foam(Mesh,Stops,Elapsed,Radius,Scale);

	auto* Character = Cast<ATunaSweeperTopDownCharacter>(Player);
	if (!bExposed || !Character || Character->IsDead() || Character->IsRolling() ||
		!Character->GetCharacterMovement()->IsMovingOnGround())
	{
		PushStart = -1.f;
		return;
	}
	// Integrate only this tick's share. No residual force or input lock
	// survives a roll, cover, a console toggle or an interrupted attack.
	if (bCrossing) PushStart = Elapsed;
	const auto Pull = [](float T) { return FMath::SmoothStep(.32f,1.34f,T); };
	const auto Push = [this](float T)
	{
		return PushStart < 0.f ? 0.f : FMath::SmoothStep(0.f,MireCurrent::PushSeconds,T-PushStart);
	};
	const float Range = Offset.Size2D();
	const float In = FMath::Min((Pull(Elapsed)-Pull(Last))*84.f*Scale,FMath::Max(0.f,Range-445.f));
	const float Out = FMath::Min((Push(Elapsed)-Push(Last))*112.f*Scale,FMath::Max(0.f,1460.f-Range));
	// Sweep against the actual capsule, including the bank and any freshly
	// risen pillars. Limit a hitch to a short step instead of catching up.
	const float Step = FMath::Clamp(Out-In,-24.f,24.f);
	if (FMath::Abs(Step) > UE_SMALL_NUMBER)
		Character->AddActorWorldOffset(Offset.GetSafeNormal2D()*Step,true);
}

void FMireCurrent::Foam(UProceduralMeshComponent* Mesh, TConstArrayView<float> Stops,
	float Elapsed, float Radius, float Scale)
{
	using MireCurrent::Ribbons;
	using MireCurrent::Slot;
	const bool bFirst = Points.IsEmpty();
	if (bFirst)
	{
		Points.SetNumUninitialized(Ribbons*4);
		Colors.SetNumUninitialized(Ribbons*4);
	}
	// Broken, tapering foam streaks run toward the mouth first, then peel
	// away behind the front. Their stopping depths match the damage rays.
	const float FromBreak = Elapsed-FMireSurge::ChargeSeconds;
	const bool bOut = FromBreak >= 0.f;
	const float Fade = bOut ? 1.f-FMath::SmoothStep(1.94f,2.30f,FromBreak) :
		FMath::SmoothStep(0.f,.22f,Elapsed)*(1.f-FMath::SmoothStep(-.18f,0.f,FromBreak));
	for (int32 I=0; I<Ribbons; ++I)
	{
		const int32 Ray = (I*123+13) % FMireSurge::Rays;
		const float Angle = UE_TWO_PI*Ray/FMireSurge::Rays;
		const float Seed = FMath::Frac(.618034f*I);
		const float Span = FMath::Frac(.3727f*I);
		const float Loop = FMath::Frac(Elapsed*(.76f+.36f*Span) + Seed);
		const float D = bOut ? Radius-110.f-Span*386.f :
			1420.f - Loop*1010.f;
		const float Edge = FMath::SmoothStep(332.f,498.f,D) * FMath::SmoothStep(18.f,112.f,Stops[Ray]-D);
		const float Alpha = Fade*Edge*FMath::Sin(UE_PI*Loop)*FMath::Min(.65f,.43f*Scale);
		float S,C;
		FMath::SinCos(&S,&C,Angle);
		const FVector Along(C,S,0);
		const FVector Across(-S,C,0);
		const FVector Center = Along*D + Across*(18.*FMath::Sin(Elapsed*4.f+I)) + FVector(0,0,5);
		const FVector Half = (Along + Across*(.12*FMath::Cos(I+Elapsed*3.f))) *
			((bOut ? 1. : -1.) * (42.+49.*Span));
		const FVector Width = Across*(6.+10.*Seed);
		const int32 V = 4*I;
		Points[V] = Center-Half-Width*.27;
		Points[V+1] = Center-Half+Width*.27;
		Points[V+2] = Center+Half+Width;
		Points[V+3] = Center+Half-Width;
		Colors[V] = Colors[V+1] = FColor(146,213,225,0);
		Colors[V+2] = Colors[V+3] = FColor(208,248,255,FMath::RoundToInt(255*Alpha));
	}
	if (bFirst)
	{
		TArray<int32> Indices;
		TArray<FVector2D> UV;
		for (int32 V=0; V<Points.Num(); V+=4)
		{
			Indices.Append({V,V+1,V+2,V,V+2,V+3});
			UV.Append({{0,0},{1,0},{1,1},{0,1}});
		}
		Mesh->SetMaterial(Slot,LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Environment/Tentacle/M_MireSpray.M_MireSpray")));
		Mesh->CreateMeshSection(Slot,Points,Indices,{},UV,Colors,{},false);
	}
	else
	{
		if (!Mesh->IsMeshSectionVisible(Slot)) Mesh->SetMeshSectionVisible(Slot,true);
		Mesh->UpdateMeshSection(Slot,Points,{},{},Colors,{});
	}
}
