#include "MireJet.h"
#include "MireCover.h"
#include "ArenaWindup.h"
#include "BossTest/TentacleArena.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace MireJet
{
	constexpr float Arc = 27.f;
	constexpr float Width = 123.f;
	constexpr float TraceArc = 48.f;
	constexpr int32 Rays = 144;
	constexpr int32 Columns = 10;

	// About one sample per ring in the 57-ring jet.
	constexpr int32 Intervals = 372;
	constexpr float Spacing = (FMireJet::Stop-FMireJet::Charge)/Intervals;

	FVector Position(const FVector& Origin, const FVector& Dir, float Range, float U, float Time)
	{
		const FVector Target = Dir*Range + FVector(0,0,12);
		const float Height = FMath::Clamp(float(FVector::Dist2D(Origin,Target))*.118f,55.f,120.f);
		const float Phase = U-Time*1.18f;
		const float Ripple = 15*FMath::Sin(Phase*11) + 4*FMath::Cos(25*Phase);
		const FVector Lift(0,0,Height+8*FMath::Sin(Phase*14));
		return FMath::Lerp(Origin,Target,U) + (4*U*(1-U))*((FVector::UpVector ^ Dir)*Ripple + Lift);
	}

	float Sweep(float Time)
	{
		return FMath::SmoothStep(FMireJet::Charge+.11f, FMireJet::Stop-.13f, Time);
	}

	float Limit(AActor* Owner, APawn* Player, const FVector& Dir, float MaxRange, TWeakObjectPtr<AActor>* Rock=nullptr)
	{
		const FVector Start = Owner->GetActorLocation()+FVector(0,0,112);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(MintJet),false,Owner);
		Query.AddIgnoredActor(Player);
		FHitResult Hit;
		if (!Owner->GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Dir*MaxRange,ECC_Visibility,Query))
			return MaxRange;
		if (Rock && Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MirePillar"))) *Rock = Hit.GetActor();
		return Hit.Distance;
	}
}

FVector FMireJet::Direction(float Time) const
{
	return Aim.RotateAngleAxis(MireJet::Arc*Sign*(1-2*MireJet::Sweep(Time)),FVector::UpVector);
}

FMireJet::FContact FMireJet::Contact(const FVector& Dir) const
{
	using namespace MireJet;
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2((Aim ^ Dir).Z, Aim | Dir));
	const int32 Index = FMath::Clamp(FMath::RoundToInt((Angle+TraceArc)*Rays/(2*TraceArc)),0,Rays);
	return Cover[Index];
}

void FMireJet::Initialize(AActor* Owner)
{
	for (TActorIterator<AStaticMeshActor> It(Owner->GetWorld()); It; ++It)
	{
		auto* Art = It->GetStaticMeshComponent();
		if (Art && Art->GetStaticMesh() && Art->GetStaticMesh()->GetName().StartsWith(TEXT("SM_WardenPillar")))
			Pillars.AddDefaulted_GetRef().Sample(*Art,Owner->GetActorLocation());
	}
}

void FMireJet::Begin(AActor* Owner, APawn* Player, UProceduralMeshComponent* Warning, bool bReverse, bool bGuided)
{
	using namespace MireJet;
	LastPlayer = Player->GetActorLocation()-Owner->GetActorLocation();
	Aim = LastPlayer.GetSafeNormal2D(UE_SMALL_NUMBER,-FVector::ForwardVector);
	Range = FMath::Clamp(float(LastPlayer.Size2D())+26.f,475.f,1430.f);
	Sign = bReverse ? -1.f : 1.f;
	LastTime = 0;
	bScored = false;
	Parcels.Reset(Intervals+1);
	Splashes.Reset();
	Damaged.Reset();
	Warning->SetVisibility(bGuided);
	SampleCover(Owner,Player,Warning);
}

void FMireJet::Drift(FArenaWindup& Cues, FVector Origin, float Time) const
{
	if (Time >= Charge+Flight) return;
	const float T = Time/Charge;
	const float Fade = FMath::SmoothStep(0.f,.14f,Time)*(1-FMath::SmoothStep(Charge,Charge+Flight,Time));
	// Run the froth along the same arc and in the same order as the coming
	// spray. A rock clips both. Only the actual stream can inflict damage.
	for (int32 I=0; I<21; ++I)
	{
		const float U = I/20.f;
		const FVector Dir = Aim.RotateAngleAxis(MireJet::Arc*Sign*(1-2*U),FVector::UpVector);
		const auto Hit = Contact(Dir);
		const float Wake = FMath::SmoothStep(U-.21f,U+.12f,T*1.58f);
		const float Pulse = .5f+.5f*FMath::Cos(UE_TWO_PI*(U-T*1.17f));
		const float Weight = Fade*Wake*(.41f+.59f*Pulse);
		if (Weight < .03f) continue;
		const float R = Hit.Distance-(Hit.bBlocked ? 39.f : 0.f);
		Cues.Spray(Origin+Dir*R,(Dir ^ FVector::UpVector)*Sign,T,Weight,I);
	}
}

void FMireJet::SampleCover(AActor* Owner, APawn* Player, UProceduralMeshComponent* Warning)
{
	using namespace MireJet;
	if (auto* Mode = Owner->GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
		CoverRevision = Mode->Cover->Revision;
	Cover.Reset(Rays+1);
	Points.Reset((Rays+1)*Columns);
	UV.Reset((Rays+1)*Columns);
	Colors.Init(FColor(0,0,0,0),(Rays+1)*Columns);
	TArray<int32> Indices;
	const float Half = Arc + FMath::RadiansToDegrees(FMath::Asin(Width/Range));
	// Refresh the fan and future launches together. Already emitted water
	// keeps its recorded reach, even when the supporting rock breaks.
	for (int32 I=0; I<=Rays; ++I)
	{
		const FVector Dir = Aim.RotateAngleAxis(TraceArc*(2.f*I/Rays-1),FVector::UpVector);
		TWeakObjectPtr<AActor> Rock;
		const float D = Limit(Owner,Player,Dir,Range+Width+80.f,&Rock);
		Cover.Add({FMath::Min(D,Range),D <= Range,D <= Range ? Rock : TWeakObjectPtr<AActor>()});
	}
	if (!Warning->IsVisible()) return;
	for (int32 I=0; I<=Rays; ++I)
	{
		const float U = float(I)/Rays;
		const FVector Dir = Aim.RotateAngleAxis(Half*(2*U-1),FVector::UpVector);
		const auto End = Contact(Dir);
		const float Near = FMath::Max(232.f, End.Distance-Width-55.f);
		const float Far = End.bBlocked ? End.Distance : Range+Width+31.f;
		for (int32 J=0; J<Columns; ++J)
		{
			const float V = float(J)/(Columns-1);
			Points.Add(Dir*FMath::Lerp(Near,Far,V)+FVector(0,0,7));
			UV.Emplace(Sign < 0 ? U : 1-U,V);
			if (I==Rays || J==Columns-1) continue;
			const int32 K = I*Columns+J;
			Indices.Append({K,K+Columns,K+1, K+1,K+Columns,K+Columns+1});
		}
	}
	Warning->CreateMeshSection(0,Points,Indices,{},UV,Colors,{},false);
}

void FMireJet::DrawWarning(UProceduralMeshComponent* Warning, float Time)
{
	if (!Warning->IsVisible()) return;
	const float Pressure = FMath::SmoothStep(0.f,Charge,Time);
	const float Alpha = FMath::SmoothStep(0.f,.18f,Time)*(1-FMath::SmoothStep(Charge-.1f,Charge+Flight,Time));
	if (Time >= Charge+Flight)
	{
		Warning->SetVisibility(false);
		return;
	}
	const FColor Value(0, FMath::RoundToInt(255*Pressure), FMath::RoundToInt(255*.89f*Pressure),
		FMath::RoundToInt(255*Alpha));
	Colors.Init(Value,Points.Num());
	Warning->UpdateMeshSection(0,Points,{},UV,Colors,{});
}

void FMireJet::Emit(const FVector& Source, float Time)
{
	using namespace MireJet;
	// Fixed launch spacing keeps fast turns continuous even on a long frame.
	// Sample the real jaw once. No later pose can redirect a parcel in flight.
	while (Parcels.Num() <= Intervals)
	{
		const float Birth = Charge + Parcels.Num()*Spacing;
		if (Birth > Time) break;
		const float T = LastTime > 0 ? FMath::Clamp((Birth-LastTime)/FMath::Max(Time-LastTime,UE_SMALL_NUMBER),0.f,1.f) : 1.f;
		const FVector Origin = FMath::Lerp(LastSource,Source,T);
		const FVector Dir = Direction(Birth);
		const FContact End = Contact(Dir);
		const float Start = Origin | Dir;
		const float Reach = End.bBlocked ? FMath::Clamp((End.Distance-Start)/(Range-Start),0.f,1.f) : 1.f;

		// Split on a depth discontinuity, never draw a splash across the gap.
		if (Parcels.IsEmpty() || Splashes.Last().bBlocked != End.bBlocked || Splashes.Last().Rock != End.Rock ||
			FMath::Abs(Parcels.Last().Reach-Reach)*Range > Width)
		{
			FSplash& Splash = Splashes.AddDefaulted_GetRef();
			Splash.FirstParcel = Parcels.Num();
			Splash.bBlocked = End.bBlocked;
			Splash.Rock = End.Rock;
		}
		Parcels.Add({Origin,Dir,Reach,Birth+Reach*Flight,Splashes.Num()-1});
	}
	LastSource = Source;
}

void FMireJet::Land(AActor* Owner, APawn* Player, float Time)
{
	using namespace MireJet;
	const FVector Now = Player->GetActorLocation()-Owner->GetActorLocation();
	const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Player);
	const bool bDodge = Character && Character->IsRolling();
	// At the edge, a newer parcel can hit the rock before an older one
	// reaches the water. Process both arrivals, even in the same tick.
	const int32 First = FMath::Max(0,FMath::FloorToInt((LastTime-Charge-Flight)/Spacing));
	for (int32 I = First; I < Parcels.Num(); ++I)
	{
		const FParcel& P = Parcels[I];
		if (P.Arrival <= LastTime || P.Arrival > Time) continue;
		const FVector Hit = Position(P.Origin,P.Dir,Range,P.Reach,P.Arrival);
		FSplash& Splash = Splashes[P.Splash];
		if (Splash.Rock.IsValid() && !Damaged.Contains(Splash.Rock))
		{
			Damaged.Add(Splash.Rock);
			// Accent the first contact, not every parcel in the stream.
			if (auto* Boss = Cast<ATentacleBoss>(Owner))
				Boss->PlayLiquidImpact(Owner->GetActorLocation()+Hit,false,.8f,.64f);
			UGameplayStatics::ApplyDamage(Splash.Rock.Get(),32.f,nullptr,Owner,nullptr);
		}
		if (Splash.First < 0.f && Splash.bBlocked)
		{
			Splash.Runoff.Pillar = Pillars.IndexOfByPredicate([&](const FMirePillar& Pillar)
			{
				return FVector::DistSquared2D(Hit,Pillar.Center) < 168*168;
			});
		}
		if (Splash.Runoff.Pillar != INDEX_NONE) Splash.Runoff.Strike(Hit,P.Arrival);
		if (Splash.First < 0.f || P.Arrival < Splash.First) Splash.First = P.Arrival;
		if (P.Arrival >= Splash.Last)
		{
			Splash.Last = P.Arrival;
			Splash.Point = Hit;
		}
		if (bScored || bDodge || (Splash.Rock.IsValid() && !Splash.Rock->GetActorEnableCollision())) continue;
		const float Alpha = (P.Arrival-LastTime)/FMath::Max(Time-LastTime,UE_SMALL_NUMBER);
		const FVector At = FMath::Lerp(LastPlayer,Now,Alpha);
		if (FVector::DistSquared2D(At,Hit)>Width*Width) continue;
		// Only a fresh impact can hurt. Lingering spray never wraps around cover.
		const float Distance = At.Size2D();
		if (Limit(Owner,Player,At.GetSafeNormal2D(),Distance+4) < Distance) continue;
		bScored = true;
		UGameplayStatics::ApplyPointDamage(Player,22.f,P.Dir,FHitResult(),nullptr,Owner,nullptr);
	}
	LastTime = Time;
	LastPlayer = Now;
}

void FMireJet::Advance(AActor* Owner, APawn* Player, UProceduralMeshComponent* Jet,
	UProceduralMeshComponent* Warning, const FTransform& Head, float Time)
{
	if (auto* Mode = Owner->GetWorld()->GetAuthGameMode<ATentacleArenaMode>(); Mode && Mode->Cover->Revision != CoverRevision)
		SampleCover(Owner,Player,Warning);
	DrawWarning(Warning,Time);
	Emit(Head.TransformPosition(FVector(80,0,60)),Time);
	Land(Owner,Player,Time);
	DrawJet(Head,Time,Jet);
}

void FMireJet::DrawJet(const FTransform& Head, float Time, UProceduralMeshComponent* Jet)
{
	using FNode = FMireFluid::FNode;
	using ESurface = FMireFluid::ESurface;
	const FVector Z = FVector::UpVector;
	const FVector& Source = LastSource;
	const float Run = Time-Charge;

	Fluid.Begin();
	// A pearl grows deep in the throat, then stretches into the first slug.
	const float Pearl = FMath::SmoothStep(.36f,1.25f,Time)*(1-FMath::SmoothStep(0.f,.074f,Run));
	if (Pearl > 0)
	{
		const FVector Center = Source+Head.TransformVector(FVector(13,0,16))*Pearl;
		Fluid.Drop(Center, Z*(39*Pearl), (50+4*FMath::Sin(Time*26))*Pearl, Pearl);
	}
	if (Run > 0.f && Time < Stop+Flight)
	{
		const float Tail = FMath::Max(0.f,(Time-Stop)/Flight);
		const float Front = FMath::Min(1.f,Run/Flight);
		const float Flow = Time*1.18f;
		const FVector Dir = Direction(Time-.5f*Flight);
		const FVector Side = Z ^ Dir;
		// Follow the cut downstream. The water on the long side separates
		// into a narrowing tail or a round leading bulb and a few free drops.
		struct FCut { float U, Side, Blend; };
		TArray<FCut,TInlineAllocator<2>> Cuts;
		for (int32 I = 1; I < Splashes.Num(); ++I)
		{
			const int32 K = Splashes[I].FirstParcel;
			const FParcel& Before = Parcels[K-1];
			const FParcel& After = Parcels[K];
			const bool bTail = Before.Reach > After.Reach;
			const FParcel& Free = bTail ? Before : After;
			const float Near = FMath::Min(Before.Reach,After.Reach);
			const float U = (Run-(K-.5f)*MireJet::Spacing)/Flight;
			const float Length = Free.Reach-Near;
			if (Length < .03f || U < Near-.02f || U > Free.Reach+.15f) continue;
			Cuts.Add({U,bTail ? 1.f : -1.f,FMath::SmoothStep(-.02f,.04f,U-Near)});
			for (int32 J=0; J<6; ++J)
			{
				const float T = (U-Near)/Length*(.70f+.09f*J);
				const float V = Near+Length*FMath::Clamp(T,0.f,1.f);
				const float A = J*2.4f + I;
				const FVector Across = (Z ^ Free.Dir)*FMath::Cos(A) + Z*FMath::Sin(A);
				const FVector P = MireJet::Position(Free.Origin,Free.Dir,Range,V,Time);
				const FVector Axis = (Free.Dir - Z*V).GetSafeNormal();
				const float Weight = FMath::SmoothStep(0.f,.23f,T)*(1-FMath::SmoothStep(.75f,1.f,T));
				const float Size = (6+J*7%9)*Weight;
				Fluid.Drop(P+Across*(24+40*T),Axis*(Size*1.85f),Size,Weight);
			}
		}
		// U measures flight time along the unobstructed trajectory. A rock
		// cuts a hole only in the samples that have actually reached it.
		auto Sample = [&](float U)
		{
			const float Index = FMath::Clamp((Time-Charge-U*Flight)/MireJet::Spacing,0.f,float(Parcels.Num()-1));
			const int32 I = FMath::FloorToInt(Index);
			const auto& A = Parcels[I];
			const auto& B = Parcels[FMath::Min(I+1,Parcels.Num()-1)];
			const float Lerp = Index-I;
			const FVector Origin = U <= 0.f ? Source : FMath::Lerp(A.Origin,B.Origin,Lerp);
			const FVector Heading = FMath::Lerp(A.Dir,B.Dir,Lerp);
			auto InFlight = [U](const FParcel& P)
			{
				return P.Reach < 1.f ? FMath::SmoothStep(-.015f,.006f,P.Reach-U) : 1.f;
			};
			const float Alive = FMath::Lerp(InFlight(A),InFlight(B),Lerp);
			float Neck = 1.f;
			for (const FCut& Cut : Cuts)
			{
				const float Along = (U-Cut.U)*Cut.Side;
				if (Along < -.01f) continue;
				const float R = FMath::SmoothStep(-.01f,Cut.Side>0 ? .118f : .067f,Along);
				Neck *= FMath::Lerp(1.f,Cut.Side>0 ? R : FMath::Sqrt(R),Cut.Blend);
			}
			const float Phase = U-Flow;
			const float Full = FMath::SmoothStep(.02f,.49f,U);
			const float Shape = 1+.13f*FMath::Sin(Phase*15) + .074f*FMath::Cos(Phase*29+1);
			const float Pinch = (Tail>0 ? FMath::SmoothStep(0.f,.096f,U-Tail) : 1.f)
				* (Front<1 ? FMath::Sqrt(FMath::SmoothStep(0.f,.077f,Front-U)) : 1.f);
			const float Radius = (24+33*Full-15*FMath::SmoothStep(.7f,.96f,U))*Shape*Pinch*Alive*Neck;
			return FNode{MireJet::Position(Origin,Heading,Range,U,Time),Radius,Alive*FMath::Min(1.f,3.f*Neck)};
		};
		FNode Path[57];
		for (int32 I=0; I<57; ++I)
		{
			const float U = FMath::Lerp(Tail,Front,I/56.f);
			Path[I] = Sample(U);
			Path[I].Alpha *= FMath::SmoothStep(0.f,.056f,U);
		}
		Fluid.Tube(Path,32,Flow,.41f);
		// A pair of finer ribbons tears away from the twisting main stream.
		for (int32 I=0; I<2; ++I)
		{
			FNode Thread[25];
			for (int32 J=0; J<25; ++J)
			{
				const float T = J/24.f;
				const float U = FMath::Lerp(Tail,Front,.10f+.84f*T);
				const float Twist = 3.6f*U-Flow*1.96f+I*3.44f;
				const FNode Node = Sample(U);
				const float R = Node.Radius;
				const FVector Axis = Side*FMath::Cos(Twist) + Z*FMath::Sin(Twist);
				const float Arch = FMath::Square(FMath::Sin(UE_PI*T));
				Thread[J] = {Node.Point+Axis*R*(.74f+.65f*Arch), R*(.055f+.131f*Arch),
					Node.Alpha*.72f*FMath::SmoothStep(0.f,.13f,T)*(1-FMath::SmoothStep(.87f,1.f,T))};
			}
			Fluid.Tube(Thread,8,Flow,.17f);
		}
		for (int32 I=0; I<33; ++I)
		{
			const float U = FMath::Frac(I*.618034f+Time*(.88f+.062f*(I%7)));
			const float A = 2.4f*I+.54f*Time;
			const FNode Node = Sample(U);
			const float R = Node.Radius;
			const bool bLoose = I<13;
			const bool bChip = I>=13 && I<25;
			const FVector Radial = Side*FMath::Cos(A)+Z*FMath::Sin(A);
			const float Spread = bLoose ? 1.91f+.58f*FMath::Sin(7*A) : .25f+.44f*FMath::Abs(FMath::Cos(3*A));
			const float Alpha = Node.Alpha*FMath::SmoothStep(Tail,Tail+.13f,U)*(1-FMath::SmoothStep(Front-.08f,Front,U));
			const FVector P = Node.Point+Radial*R*Spread;
			const FVector Axis = (Sample(U+.01f).Point-Sample(U-.01f).Point).GetSafeNormal(UE_SMALL_NUMBER,Dir);
			const float Size = (bLoose ? 6.6f : 2.8f) + (I*7%9)*.62f;
			Fluid.Drop(P,Axis*Size*(bLoose ? 1.86f : 1.22f),Size,Alpha,
				bLoose ? ESurface::Drop : bChip ? ESurface::Fleck : ESurface::Air);
		}
	}
	for (const FSplash& Splash : Splashes)
	{
		if (Splash.Last < 0) continue;
		if (Time-Splash.Last < Duration-Stop-Flight) DrawSplash(Splash,Time);
		if (Splash.Runoff.Pillar != INDEX_NONE && Splash.Rock.IsValid() && Splash.Rock->GetActorEnableCollision())
			Splash.Runoff.Draw(Fluid,Pillars[Splash.Runoff.Pillar],Splash.First,Splash.Last,Time);
	}
	Fluid.Finish(Jet);
}

// Near the last edge of the sweep, the face can still be wet during
// recovery. Only advance the visual drips. No emission or damage queries.
void FMireJet::Drain(UProceduralMeshComponent* Jet, float DeltaSeconds)
{
	LastTime += DeltaSeconds;
	Fluid.Begin();
	for (const FSplash& Splash : Splashes)
		if (Splash.Runoff.Pillar != INDEX_NONE && Splash.Rock.IsValid() && Splash.Rock->GetActorEnableCollision())
			Splash.Runoff.Draw(Fluid,Pillars[Splash.Runoff.Pillar],Splash.First,Splash.Last,LastTime);
	Fluid.Finish(Jet);
}

void FMireJet::DrawSplash(const FSplash& Splash, float Time)
{
	using FNode = FMireFluid::FNode;
	using ESurface = FMireFluid::ESurface;
	const FVector Z = FVector::UpVector;
	const FVector Dir = Splash.Point.GetSafeNormal2D();
	const FVector Side = Z ^ Dir;
	const float Age = Time-Splash.First;
	const float Release = FMath::Max(0.f,Time-Splash.Last-MireJet::Spacing);
	const float Settle = FMath::SmoothStep(0.f,Duration-Stop-Flight-MireJet::Spacing,Release);
	const float Fade = 1-Settle;
	const float Expansion = FMath::SmoothStep(0.f,.16f,Age);
	const float Scale = (.35f+.65f*Expansion)*(1-.48f*Settle);
	const FVector Foot = Splash.bBlocked ? Splash.Point-Dir*34-Z*(Settle*FMath::Max(0.,Splash.Point.Z-12)) : Splash.Point;
	const FVector Pool(Foot.X,Foot.Y,8.);
	const float Phase = FMath::Frac(Age*1.79f);
	// A scalloped skirt with a thin, rolling lip. Against cover the
	// runoff stays on the near side of the rock.
	Fluid.Sheet(12,90,ESurface::Film,Phase,Expansion*Fade*.86f,[&](float A,float V)
	{
		const float Size = 1+.08f*FMath::Sin(A*5+Age*4)+.067f*FMath::Cos(A*8-Age*6)+.04f*FMath::Sin(15*A+Age*8);
		const float Spread = (.43f+.57f*Expansion)*(1+.15f*(1-Fade))*Size*FMath::Max(V,.001f);
		const float H = (4+4*FMath::Cos(V*24-Phase*UE_TWO_PI*3))*(1-V*.48f);
		const float X = FMath::Cos(A)*(Splash.bBlocked ? 64 : 165);
		return Pool + Spread*(Dir*X+Side*(164*FMath::Sin(A))) + Z*H;
	});
	if (Splash.Runoff.Pillar != INDEX_NONE) return;

	// The sheet curls back out at each narrow peak and then breaks into beads.
	Fluid.Sheet(14,112,ESurface::Stream,Phase,Fade*.86f,[&](float A,float V)
	{
		const float Spire = FMath::Pow(.5f+.5f*FMath::Sin(8*A+Age*4+1.78f*FMath::Sin(3*A-Age*5)),4.f);
		const float Lobe = Spire*(.7f+.3f*FMath::Cos(5*A-Age*8));
		const float Radius = 23+V*(57+Lobe*59)+8*FMath::Sin(6*A-Age*11);
		const float Lift = FMath::Sin(V*UE_HALF_PI)*(32+Lobe*30+9*FMath::Cos(A*5+Age*6))+V*V*(8+Lobe*69);
		return Foot + Scale*((Dir*FMath::Cos(A)+Side*FMath::Sin(A))*Radius + Z*Lift);
	});
	// A few long-lived arms of the splash throw a bulb ahead of the
	// faster spray. Each curls over its peak before the neck pinches.
	for (int32 I=0; I<6; ++I)
	{
		const float A = I*2.4f + .28f*FMath::Sin(Age*3+I);
		const FVector Radial = Dir*FMath::Cos(A)+Side*FMath::Sin(A);
		const float Pulse = .5f+.5f*FMath::Sin(8*Age+I*3.7f);
		const float Span = (I%2 ? 142.f : 98.f)+54*Pulse;
		const float Peak = (I%2 ? 94.f : 63.f)+37*Pulse;
		const float Weight = Scale*(.43f+.57f*Pulse);
		FNode Fingers[14];
		for (int32 J=0; J<=13; ++J)
		{
			const float U = float(J)/13;
			const FVector P = Foot+Scale*(Radial*(37+U*Span)+Z*(11+Peak*U*(2.53f-1.68f*U)));
			const float R = Weight*(3.8f+FMath::Square(1-U)*18+8*FMath::Exp(-FMath::Square((U-.916f)*15)));
			Fingers[J] = {P,J==13 ? .01f : R,Fade};
		}
		Fluid.Tube(Fingers,9,Age*.91f,.11f);
	}
	for (int32 I=0; I<16; ++I)
	{
		const float A = I*2.4f + .19f*FMath::Sin(6*Age+I);
		const float Speed = 1.40f+I%4*.24f;
		const float Travel = FMath::Frac(Age*Speed+I*.72f);
		// Once the last parcel has landed let the existing beads finish
		// their arcs without emitting another round from the fading pool.
		const bool bAirborne = Travel >= Speed*Release;
		const FVector Radial = Dir*FMath::Cos(A)+Side*FMath::Sin(A);
		const float Rise = 81.f + I*29%79;
		const float Size = 6.f + I*37%9;
		auto Arc = [&](float T)
		{
			return Foot+Scale*(Radial*(46+T*(112+I*57%97)) + Z*(Rise*4*T*(1-T)));
		};
		const FVector Axis = (Arc(Travel+.01f)-Arc(Travel-.01f)).GetSafeNormal(UE_SMALL_NUMBER,Z);
		const float Weight = bAirborne ? (1-FMath::SmoothStep(.73f,.99f,Travel))*Scale*Fade : 0.f;
		Fluid.Drop(Arc(Travel),Axis*(Size*1.56f),Size,Weight);
		if (I%3==0)
		{
			FNode Tendril[9];
			for (int32 J=0; J<=8; ++J)
			{
				const float U = J/8.f;
				const float R = (FMath::Square(1-U)*13.f+2.4f)*Scale;
				Tendril[J] = {Arc(U*Travel),R,Weight*(1-FMath::SmoothStep(.39f,.67f,Travel))};
			}
			Fluid.Tube(Tendril,7);
		}
	}
}
