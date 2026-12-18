#include "MireWake.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace Mire
{
	constexpr int32 MaxSprites = 384;
	constexpr float SplashLife = 1.12f;
	constexpr float RippleLife = .74f;
	constexpr int32 MaxHits = 3, Plumes = 8, Across = 6, Along = 9;
	constexpr int32 Grid = Across*Along;

	FVector Surface(const FVector& P)
	{
		return FVector(P.X, P.Y, 3.2);
	}
}

void FMireWake::Initialize(UWorld* World, FWaterRadius InWaterRadius)
{
	WaterRadius = InWaterRadius;
	// Game modes are hidden, including all owned components. Keep the transient
	// renderer in the level so the world also owns its lifetime on PIE shutdown.
	AActor* Actor = World->SpawnActor<AActor>();
	auto* Mesh = NewObject<UProceduralMeshComponent>(Actor, TEXT("Shallows"), RF_Transient);
	Actor->SetRootComponent(Mesh);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->RegisterComponent();
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Tentacle/M_MireSpray.M_MireSpray")));
	Batch = Mesh;

	TArray<int32> Indices;
	TArray<FVector2D> UV;
	for (int32 i=0; i<Mire::MaxSprites*4; i+=4)
	{
		Indices.Append({i,i+1,i+2, i,i+2,i+3});
		UV.Append({{0,0},{1,0},{1,1},{0,1}});
	}
	Positions.SetNumZeroed(UV.Num());
	Data.SetNumZeroed(UV.Num());
	Tints.Init(FColor::Transparent, UV.Num());
	Mesh->CreateMeshSection(0, Positions, Indices, {}, UV, Data, {}, {}, Tints, {}, false);
	if (!WaterRadius)
	{
		using namespace Mire;
		UV.Reset();
		Indices.Reset();
		for (int32 I=0; I<MaxHits*Plumes; ++I)
		for (int32 Y=0; Y<Along; ++Y)
		for (int32 X=0; X<Across; ++X)
		{
			const int32 K = UV.Add({double(X)/(Across-1),1.-double(Y)/(Along-1)});
			if (Y+1<Along && X+1<Across) Indices.Append({K,K+1,K+Across,K+Across,K+1,K+Across+1});
		}
		Jets.SetNumZeroed(UV.Num());
		Foam.Init(FColor::Transparent,UV.Num());
		Mesh->CreateMeshSection(1,Jets,Indices,{},UV,Foam,{},false);
		Mesh->SetMaterial(1,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_BreachSpray.M_BreachSpray")));
		Mesh->SetMeshSectionVisible(1,false);
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("MirePillar")) && (!WaterRadius || WaterRadius(It->GetActorLocation()) > 0.f))
			Piers.Add(*It);
	}
	FRandomStream Random(742);
	auto AddVent = [&](const FVector& Position, float Size)
	{
		if (WaterRadius && WaterRadius(Position) < Size) return;
		Sources.Add({Mire::Surface(Position), float(Random.FRandRange(0.f,7.f)), float(Random.FRandRange(2.6f,5.f)), Size});
	};
	for (int32 i=0; i<44; ++i)
	{
		const float Angle = i*2.4f;
		const float R = WaterRadius ? Random.FRandRange(1060,1240) :
			(i<12 ? Random.FRandRange(295,496) : Random.FRandRange(900,1210));
		AddVent(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0)*R, Random.FRandRange(8,21));
	}
	// Only the flooded nest has springs running up the entrance passage.
	if (WaterRadius) return;
	for (int32 i=0; i<20; ++i)
	{
		const float X = -1490 - i * 110;
		AddVent(FVector(X, (i%2 ? 1 : -1)*Random.FRandRange(89,170), 0), Random.FRandRange(7,15));
	}
	for (int32 i=0; i<8; ++i)
		AddVent(FVector(Random.FRandRange(-4200,-3550), Random.FRandRange(93,347),0), Random.FRandRange(9,17));
}

void FMireWake::Reset()
{
	Events.Reset();
	Crowns = 0;
	if (Batch.IsValid() && Jets.Num()) Batch->SetMeshSectionVisible(1,false);
	BoilCharge = 0.f;
	LastStep = FVector::ZeroVector;
}

void FMireWake::Splash(const FVector& WorldLocation, float Radius)
{
	if (WaterRadius)
	{
		Radius = FMath::Min(Radius, WaterRadius(WorldLocation)/1.25f);
		if (Radius <= 0.f) return;
	}
	Events.Add({Mire::Surface(WorldLocation), Radius, 0.f, false});
}

void FMireWake::Erupt(const FVector& WorldLocation, float Radius)
{
	Events.Add({Mire::Surface(WorldLocation), Radius, 0.f, false, true});
}

void FMireWake::Strike(const FVector& WorldLocation, float Radius, float Water)
{
	Events.Add({Mire::Surface(WorldLocation), Radius, 0.f, false, false, Water});
}

// The arm punches out an asymmetric crown. High narrow tongues of water
// separate first, then lower sheets break sideways and leave falling drops.
void FMireWake::DrawCrown(const FEvent& Event)
{
	using namespace Mire;
	if (Crowns>=MaxHits || Jets.IsEmpty() || Event.Age>=.61f) return;
	const int32 Base = Crowns++*Plumes*Grid;
	const float Force = Event.Impact;
	const float Seed = float(Event.Center.X*.013+Event.Center.Y*.009);
	for (int32 I=0; I<Plumes; ++I)
	{
		const float A = Seed+I*2.4f;
		const FVector Out(FMath::Cos(A),FMath::Sin(A),0);
		const float Sign = Out.Y<0 ? -1.f : 1.f;
		const float Fast = .5f+.5f*FMath::Sin(I*10.6f+Seed);
		const float T = FMath::Clamp((Event.Age-.023f*Fast)/(.43f+.15f*Fast),0.f,1.f);
		const float Throw = 1.f-FMath::Square(1.f-T);
		const float Height = Force*(I%3==0 ? 336.f+82*Fast : 131.f+139*Fast)*4*Throw*(1-Throw);
		const float Width = (92+69*Fast)*FMath::SmoothStep(0.f,.12f,T)*(.72f+.28f*Force);
		const float Travel = Event.Radius*(I%3==0 ? .81f : 1.56f)*(.52f+.48f*Force);
		const float Fade = FMath::SmoothStep(0.f,.066f,T)*(1-FMath::SmoothStep(.37f,.94f,T));
		for (int32 Y=0; Y<Along; ++Y)
		{
			const float U = float(Y)/(Along-1);
			const float Z = Height*U*(.78f+.22f*U);
			const FVector Spine = Event.Center + Out*(18.+Travel*(.42*Throw+U*U*(.54*Throw+.32*T)));
			for (int32 X=0; X<Across; ++X)
			{
				const int32 K = Base+I*Grid+Y*Across+X;
				const float V = float(X)/(Across-1)-.324f;
				const float Fold = V*V*Width;
				Jets[K] = Spine + FVector(-.7*Fold+Z*.16,Sign*V*Width*(.48+.74*U),Z*(1.+.19*V));
				Foam[K] = FColor(63+153*U,157+87*U,203+51*U,FMath::RoundToInt(215*Fade*(.38+.62*U)));
			}
		}
	}
}

void FMireWake::Ripple(const FVector& WorldLocation, float Radius)
{
	if (WaterRadius)
	{
		Radius = FMath::Min(Radius, WaterRadius(WorldLocation)/1.16f);
		if (Radius <= 0.f) return;
	}
	Events.Add({Mire::Surface(WorldLocation), Radius, 0.f, true});
}

void FMireWake::Quad(const FVector& Center, float Width, float Height, int32 Kind, float Opacity, float Rotation)
{
	if (Opacity <= .012f || Count >= Positions.Num()) return;
	// Secondary droplet rings and offset vent bubbles have their own centres.
	if (WaterRadius)
	{
		const float Fit = WaterRadius(Center) / FMath::Max(1.f, FMath::Max(Width,Height));
		if (Fit <= 0.f) return;
		if (Fit < 1.f)
		{
			Width *= Fit;
			Height *= Fit;
			Opacity *= FMath::SmoothStep(0.f,.5f,Fit);
		}
	}
	const FVector Up = Kind == 0 ? FVector::ForwardVector : FVector(.848,0,.53);
	float S, C;
	FMath::SinCos(&S,&C,Rotation);
	const FVector H = (C * FVector::RightVector + S * Up) * Width;
	const FVector V = (C * Up - S * FVector::RightVector) * Height;
	Positions[Count]   = Center - H + V;
	Positions[Count+1] = Center + H + V;
	Positions[Count+2] = Center + H - V;
	Positions[Count+3] = Center - H - V;
	const FColor Tint(219,252,255, FMath::RoundToInt(255 * FMath::Clamp(Opacity,0.f,1.f)));
	for (int32 i=0; i<4; ++i,++Count)
	{
		Data[Count].X = Kind;
		Tints[Count] = Tint;
	}
}

void FMireWake::DrawSplash(const FEvent& Event)
{
	const float T = Event.Age / (Event.bRippleOnly ? Mire::RippleLife : Mire::SplashLife);
	const float Fade = 1.f - FMath::SmoothStep(.14f,1.f,T);
	const float R = Event.Radius * (.23f + .93f * (1.f-FMath::Square(1.f-T)));
	Quad(Event.Center, R, R, 0, Fade*(Event.bRippleOnly ? .47f : .96f), T*.39f);
	if (Event.bRippleOnly) return;
	if (Event.Impact>0.f)
	{
		DrawCrown(Event);
		for (int32 I=0; I<45; ++I)
		{
			const float A = 2.4f*I+Event.Center.X*.003f;
			const float Speed = .5f+.5f*FMath::Sin(7.17f*I);
			const float U = (Event.Age-.068f*FMath::Frac(.41f*I))/(.41f+.36f*Speed);
			if (U<=0 || U>=1.f) continue;
			const float Rho = Event.Radius*(.14f+U*(.95f+.72f*Speed));
			const float Z = 4*U*(1-U)*Event.Impact*(98.f+236.f*FMath::Frac(I*.312f));
			const FVector P = Event.Center+FVector(Rho*FMath::Cos(A),Rho*FMath::Sin(A),Z);
			const float Size = (5+9*Speed)*(1-.51f*U);
			Quad(P,Size,Size*(1.42f+2*FMath::Abs(1-2*U)),2,Fade,-.93f*FMath::Sin(A)*(1-2*U));
		}
	}

	Quad(Event.Center, R*.72f, R*.72f, 0, Fade*.69f, 1.2f-T*.4f);
	if (Event.bHighSpray)
	{
		// Large drops lead the torn sheets. Finer spray still falls after
		// the head has settled, leaving small separate rings on the water.
		for (int32 i=0; i<86; ++i)
		{
			const float A = i*2.39996f;
			const float Size = .5f+.5f*FMath::Sin(13.89f*i);
			const float Speed = .5f+.5f*FMath::Sin(4.51f*i);
			const float U = (T-.119f*FMath::Frac(.27f*i))/(.54f+.37f*Speed);
			if (U <= 0.f || U >= 1.24f) continue;
			const FVector Direction(FMath::Cos(A),FMath::Sin(A),0);
			const FVector Hit = Event.Center + Direction * Event.Radius *
				(.23f + (.36f+.55f*Speed)*FMath::Min(U,1.f));
			if (U < 1)
			{
				const float Drop = (6+12*Size)*(1-.52f*U);
				const float Height = 4*U*(1-U)*(185+259*Speed+163*Size);
				Quad(Hit+FVector(0,0,Height),Drop,Drop*(1.25f+1.6f*FMath::Abs(1-2*U)),2,
					.95f-.4f*U,-.71f*Direction.Y*(1-2*U));
			}
			else
			{
				const float Eddy = 9+145*(U-1.f);
				Quad(Hit,Eddy,Eddy,0,.53f*(1-FMath::SmoothStep(1.f,1.24f,U)),A);
			}
		}
		return;
	}
	// Individual arcs finish at different times. Drops leave an expanding
	// secondary ring when they hit the water, including on the far side.
	for (int32 i=0; i<25; ++i)
	{
		const float Angle = i*2.4f + Event.Center.Y*.005f;
		const float Speed = .72f + .27f*FMath::Sin(7.85f*i+.8f);
		const float U = T / (.46f + .42f*Speed);
		const float Arc = FMath::Min(U,1.f);
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle),0);
		const FVector Hit = Event.Center + Dir * Event.Radius * (.25f + Speed*Arc);
		if (U < 1)
		{
			const float Size = (4+7*Speed) * (1-.61f*Arc);
			const float Z = 4 * Arc * (1-Arc) * (38 + 119*Speed);
			Quad(Hit + FVector(0,0,Z), Size, Size*(1.37f+FMath::Abs(1-2*Arc)), 2, Fade, -.63f*Dir.Y*(1-2*Arc));
		}
		else
		{
			const float Eddy = 8 + 54*(U-1);
			Quad(Hit,Eddy,Eddy,0,Fade*.6f*(1-FMath::SmoothStep(1.f,1.45f,U)),Angle);
		}
	}
}

void FMireWake::Tick(float DeltaSeconds, const FVector& Player)
{
	auto* Mesh = Batch.Get();
	if (!Mesh) return;
	const int32 Previous = Count;
	const int32 LastCrowns = Crowns;
	Crowns = 0;
	Count = 0;
	Time += DeltaSeconds;
	const float Travel = FVector::Dist2D(Player, LastStep);
	if (Travel >= 61.f)
	{
		if (Travel < 250 && Player.X > -3700)
			Ripple(Player, 58.f);
		LastStep = Player;
	}
	for (int32 i=Events.Num()-1; i>=0; --i)
	{
		FEvent& Event = Events[i];
		Event.Age += DeltaSeconds;
		if (Event.Age >= (Event.bRippleOnly ? Mire::RippleLife : Mire::SplashLife))
			Events.RemoveAtSwap(i,1,EAllowShrinking::No);
		else DrawSplash(Event);
	}
	if (Crowns>0)
	{
		for (int32 I=Crowns*Mire::Plumes*Mire::Grid; I<Jets.Num(); ++I) Jets[I] = FVector::ZeroVector;
		Mesh->UpdateMeshSection(1,Jets,{}, {},Foam,{});
	}
	if ((Crowns>0)!=(LastCrowns>0)) Mesh->SetMeshSectionVisible(1,Crowns>0);
	for (const auto& Shape : Piers)
	{
		if (!Shape.IsValid() || !Shape->GetActorEnableCollision()) continue;
		const FVector Pier = Mire::Surface(Shape->GetActorLocation());
		const float Tide = Time*2.1f+Pier.Y;
		const float R = 146+9*FMath::Sin(Tide);
		Quad(Pier,R,R,0,.37f+.15f*FMath::Cos(Tide),Time*.17f);
	}
	// A dense patch of bubbles swells and pops inside the fixed warning.
	// Prioritise it over ambient springs when the sprite batch is full.
	if (BoilCharge > 0.f)
	{
		const float Charge = BoilCharge;
		const FVector Center = Mire::Surface(BoilCenter);
		for (int32 I=0; I<37; ++I)
		{
			const float Phase = Charge*(1.71f+.22f*(I%6)) - .61f*FMath::Frac(.753f*I);
			if (Phase <= 0) continue;
			const float Life = FMath::Frac(Phase);
			const float A = I*2.4f + .29f*Life;
			const FVector P = Center + FVector(FMath::Cos(A),FMath::Sin(A),0)*
				((31 + I*37%92)*(1.f-.22f*Charge));
			const float Size = (9 + I*11%18)*(.58f+.64f*Charge);
			if (Life < .76f)
			{
				const float Radius = Size*FMath::SmoothStep(0.f,.62f,Life);
				Quad(P+FVector(0,0,11+Radius*.56f),Radius,Radius,1,.97f);
			}
			else
			{
				const float U = (Life-.76f)/.24f;
				Quad(P+FVector(0,0,7), Size*(1+1.34f*U), Size*(1+1.34f*U),0,(1-U)*.91f,A);
			}
		}
	}
	for (const FSource& Source : Sources)
	{
		if (FVector::DistSquared2D(Source.Center,Player) > 2650.*2650.) continue;
		const float Phase = FMath::Fmod(Time + Source.Offset, Source.Period);
		for (int32 i=0; i<3; ++i)
		{
			const float T = Phase-i*.23f;
			if (T <= 0 || T > 1.97f) continue;
			const float A = Source.Offset*2 + i*2.4f;
			const FVector Center = Source.Center + FVector(FMath::Sin(A),FMath::Cos(A),0)*i*18;
			const float Size = Source.Size * (1.f-.25f*i);
			if (T < 1.1f)
			{
				const float R = Size * FMath::SmoothStep(0.f,.61f,T) * (1+.065f*FMath::Sin(12*T+A));
				Quad(Center+FVector(0,0,R*.43),R,R,1,.84f);
			}
			else
			{
				const float U = (T-1.1f)/.87f;
				const float R = Size * (1.f+U*3.7f);
				Quad(Center,R,R,0,(1-U)*.63f,A+.8f*U);
			}
		}
	}
	for (int32 i=Count; i<Previous; ++i) Positions[i] = FVector::ZeroVector;
	Mesh->UpdateMeshSection(0, Positions, {}, {}, Data, {}, {}, Tints, {});
}
