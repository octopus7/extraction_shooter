#include "ArenaWindup.h"

#include "Camera/PlayerCameraManager.h"
#include "Game/TunaSweeperGameInstance.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace ArenaWindup
{
	constexpr int32 Capacity = 192; // mint windup and the last rolling shots can overlap
	const FColor Froth(183,249,255);
	const FColor Deep(2,9,15);
	const FColor Silt(35,17,22);
	const FColor Sand(237,176,100);

	FVector Flat(FVector P)
	{
		P.Z = 4.;
		return P;
	}
}

FArenaWindup::FArenaWindup(AActor& Owner, bool bHasRebounds)
{
	// A slot without a difficulty selection also stores stage 1. Direct
	// arena starts should only use overlays after the player chose farming.
	const auto* Game = Owner.GetGameInstance<UTunaSweeperGameInstance>();
	bGuided = Game && Game->IsActiveSaveSlotDifficultySelected() && Game->GetActiveSaveSlotDifficultyStage() == 1;
	if ((bGuided && !bHasRebounds) || Owner.GetNetMode() == NM_DedicatedServer) return;

	auto* Batch = NewObject<UProceduralMeshComponent>(&Owner,TEXT("GroundMotion"),RF_Transient);
	Batch->SetupAttachment(Owner.GetRootComponent());
	Batch->SetAbsolute(true,true,true);
	Batch->SetCanEverAffectNavigation(false);
	Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Batch->SetGenerateOverlapEvents(false);
	Batch->SetCastShadow(false);
	Batch->SetHiddenInSceneCapture(true);
	Batch->SetVisibility(false);
	Batch->RegisterComponent();
	Batch->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_ArenaDrift.M_ArenaDrift")));
	Mesh = Batch;
	TArray<int32> Indices;
	TArray<FVector2D> UV;
	for (int32 I=0; I<ArenaWindup::Capacity*4; I+=4)
	{
		Indices.Append({I,I+1,I+2,I,I+2,I+3});
		// Farming only uses this batch for solid arrow strokes. Sample the
		// centre of the soft mask so the vertex colour controls their edges.
		if (bGuided) UV.Append({{.5,.5},{.5,.5},{.5,.5},{.5,.5}});
		else UV.Append({{0,0},{1,0},{1,1},{0,1}});
	}
	Positions.SetNumZeroed(UV.Num());
	Data.SetNumZeroed(UV.Num());
	Colors.Init(FColor::Transparent,UV.Num());
	Batch->CreateMeshSection(0,Positions,Indices,{},UV,Data,{},{},Colors,{},false);
}

void FArenaWindup::Clear()
{
	Count = 0;
	if (auto* Batch = Mesh.Get(); Batch && Batch->IsVisible()) Batch->SetVisibility(false);
}

void FArenaWindup::Flush()
{
	if (!Count) { Clear(); return; }
	if (auto* Batch = Mesh.Get())
	{
		for (int32 I=Count; I<Previous; ++I) Positions[I] = FVector::ZeroVector;
		Batch->UpdateMeshSection(0,Positions,{}, {},Data,{},{},Colors,{});
		Batch->SetVisibility(true);
	}
	Previous = Count;
	Count = 0;
}

void FArenaWindup::Quad(FVector Center, FVector Along, double Width, double Depth, EKind Kind, FColor Tint, float Alpha)
{
	if (Alpha < .012f || Count >= Positions.Num()) return;
	const FVector Side = (FVector::UpVector ^ Along)*Depth;
	const FVector Front = Along*Width;
	Positions[Count] = Center+Front-Side;
	Positions[Count+1] = Center+Front+Side;
	Positions[Count+2] = Center-Front+Side;
	Positions[Count+3] = Center-Front-Side;
	Tint.A = FMath::RoundToInt(255.f*FMath::Min(1.f,Alpha));
	for (int32 I=0; I<4; ++I,++Count)
	{
		Data[Count].X = uint8(Kind);
		Colors[Count] = Tint;
	}
}

void FArenaWindup::Rebound(TConstArrayView<FVector> Path, float Lead, float Clock)
{
	using namespace ArenaWindup;
	if (Path.Num()<3) return;
	const int32 Last = Path.Num()-1;
	const float Opacity = FMath::SmoothStep(0.f,.065f,Lead);
	// The bank is fringed with reeds. Move only these quads along their
	// camera rays, keeping the projected contact and its tangent in place.
	const int32 FirstVertex = Count;
	auto ClearReeds = [&]()
	{
		if (FirstVertex==Count || !Mesh.IsValid()) return;
		auto* Camera = UGameplayStatics::GetPlayerCameraManager(Mesh.Get(),0);
		if (!Camera) return;
		const FVector Eye = Camera->GetCameraLocation();
		for (int32 I=FirstVertex; I<Count; ++I)
		{
			const FVector ToEye = Eye-Positions[I];
			if (ToEye.Z>320.) Positions[I] += ToEye*((bGuided ? 166. : 104.)/ToEye.Z);
		}
	};
	if (bGuided)
	{
		// An outlined, broken tail follows the actual curve round the rock.
		// The head follows its last tangent, not the incoming shot.
		const FVector Tip = Flat(Path.Last()) + FVector(0,0,6);
		const FVector Dir = (Tip-Path[Last-1]).GetSafeNormal2D();
		for (int32 Layer=0; Layer<2; ++Layer)
		{
			const FColor Ink = Layer ? FColor(255,35,133) : FColor(54,2,28);
			const FVector Lift(0,0,Layer*.75);
			const float Rim = Layer ? 0.f : 3.6f;
			for (int32 I=0; I<Last-1; ++I)
			{
				const FVector Segment = Path[I+1]-Path[I];
				const FVector P = Flat(Path[I]+Segment*.5)+Lift+FVector(0,0,6);
				Quad(P,Segment.GetSafeNormal2D(),Segment.Size2D()*.35+Rim,6.5+Rim,EKind::Haze,Ink,
					Opacity*(.56f+.44f*(I+1)/Last));
			}
			for (double Sign : {-1.,1.})
			{
				const FVector Wing = Dir.RotateAngleAxis(Sign*37.,FVector::UpVector);
				Quad(Tip+Lift-Wing*24.,Wing,27.+Rim,10.+Rim,EKind::Haze,Ink,Opacity);
			}
		}
		ClearReeds();
		return;
	}
	const FVector Contact = Flat(Path[0]);
	const FVector First = (Path[1]-Path[0]).GetSafeNormal2D();
	Quad(Contact,First,37.,31.,EKind::Foam,Froth,.85f*Opacity);
	for (int32 I=0; I<10; ++I)
	{
		const float U = FMath::Frac(Clock*3.6f+I*.1f);
		const int32 K = FMath::Min(Last-1,FMath::FloorToInt(U*Last));
		const FVector Along = (Path[K+1]-Path[K]).GetSafeNormal2D();
		const FVector P = Flat(FMath::Lerp(Path[K],Path[K+1],U*Last-K)) +
			(FVector::UpVector ^ Along)*(FMath::Sin(I*2.4f+Clock*6.f)*10.);
		const float Width = (1.f-U*.50f)*(I%3 ? 18.f : 26.f);
		const float Fade = Opacity*FMath::SmoothStep(0.f,.08f,U)*(1-FMath::SmoothStep(.6f,1.f,U));
		Quad(P,Along,Width*1.63f,Width*.83f,EKind::Foam,Froth,Fade);
		if (I%3==0) Quad(P+FVector(0,0,8.+34.*FMath::Sin(UE_PI*U)),FVector(.85,0,.53),
			Width*.6f,Width*.42f,EKind::Droplet,Froth,Fade);
	}
	ClearReeds();
}

void FArenaWindup::Boil(FVector Point, float Radius, float Charge, bool bFromBelow)
{
	using namespace ArenaWindup;
	Point = Flat(Point);
	const FVector Aim = Point.GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
	const float Pull = FMath::SmoothStep(.01f,.88f,Charge);
	const float Sink = FMath::SmoothStep(.61f,1.f,Charge);
	const float Pressure = .35f+.65f*Pull;
	// The moving shadow catches up to the stationary disturbance before contact.
	const FVector Shadow = Point - Aim*(Radius*(1.-Pull)*(bFromBelow ? .41 : 1.21));
	Quad(Shadow,Aim,Radius*(1.76-.39*Pull),Radius*(.82+.55*Pull),EKind::Haze,Deep,.39f+.52f*Pull);
	Quad(Point,Aim,Radius*1.31,Radius*1.27,EKind::Haze,Deep,.47f*Pressure);
	for (int32 I=0; I<4; ++I)
	{
		const float Spin = 1.57f*I + Charge*1.48f + Point.Y*.004f;
		const FVector Drift(FMath::Cos(Spin),FMath::Sin(Spin),0);
		const float Width = Radius*(.46f+.26f*Pull+.053f*FMath::Sin(Spin*5+Charge*13));
		Quad(Point+Drift*(Radius*(.39+.12*Sink)),Drift,Width*.86,Width,EKind::Foam,Froth,Pressure*.72f);
	}
	for (int32 I=0; I<35; ++I)
	{
		const float Life = FMath::Frac(Charge*(1.65f+.19f*(I%6))+.611f*I);
		const float Angle = 2.4f*I+Charge*.94f+Life*.23f;
		const FVector Dir(FMath::Cos(Angle),FMath::Sin(Angle),0);
		const float R = Radius*(.17f+.68f*FMath::Sqrt(FMath::Frac(I*.754f)))*(.88f+.14f*Pull);
		const float Size = (10.f+(I*7)%19)*(.56f+.54f*Pressure+.25f*Sink);
		FVector P = Point+Dir*R;
		if (Life < .75f)
		{
			const float W = Size*FMath::SmoothStep(0.f,.63f,Life);
			P.Z += 6.+W*.56+Sink*Life*25;
			Quad(P,FVector(.86,0,.51),W,W*1.13,EKind::Bubble,Froth,Pressure);
		}
		else
		{
			const float Pop = (Life-.75f)*4.f;
			Quad(P,Dir,Size*(1.+1.41*Pop),Size*(1.+1.7*Pop),EKind::Foam,Froth,(1-Pop)*Pressure);
		}
	}
}

void FArenaWindup::Spray(FVector Point, FVector Along, float Phase, float Strength, int32 Index)
{
	using namespace ArenaWindup;
	Point = Flat(Point);
	const float U = FMath::Frac(Phase*2.1f+.63f*Index);
	const float W = 46.f+24.f*Strength;
	Quad(Point,Along,99.,115.,EKind::Haze,Deep,.56f*Strength);
	Quad(Point+Along*(U*44-22),Along,W*1.57,W,EKind::Foam,Froth,Strength*(.41f+.51f*U));
	for (int32 J=0; J<3; ++J)
	{
		const float K = FMath::Frac(U+.34f*J);
		const float Size = (10+J*4)*FMath::Sin(UE_PI*K);
		const FVector Lift = FVector::UpVector*(K*K*52.+7);
		const FVector Side = FVector::UpVector ^ Along;
		const FVector Pos = Point+Side*(FMath::Sin(Index*3.7+J*1.61)*59)+Along*(K*63-27)+Lift;
		Quad(Pos,FVector(.87,0,.49),Size*1.26,Size,EKind::Droplet,Froth,Strength);
	}
}

void FArenaWindup::Dash(FVector Start, FVector Forward, float Run, float Radius, float Charge)
{
	using namespace ArenaWindup;
	const FVector Side = FVector::UpVector ^ Forward;
	const double Head = FMath::SmoothStep(.0f,.87f,Charge);
	const float Gust = FMath::SmoothStep(0.f,.14f,Charge);
	// A displaced shadow followed by two rolling shoulders of sand. Clip the
	// whole drift to the same stop as the fist, including glancing collisions.
	const FVector Front = Flat(Start)+Forward*(Run*Head);
	Quad(Front,Forward,FMath::Min(double(Run)*.46,Radius*1.62),Radius*1.22,EKind::Haze,Silt,.69f*Gust);
	for (int32 I=0; I<44; ++I)
	{
		const double T = FMath::Frac(.618*I+Charge*(.97+.12*(I%3)));
		const double Distance = FMath::Min(Head,T)*Run;
		const float Life = FMath::Sin(UE_PI*T)*FMath::SmoothStep(-.29,0.,Head-T);
		if (Life<=0.f) continue;
		const double Offset = (I%2 ? -1. : 1.)*(.32+.55*FMath::Frac(.73*I)+.11*T);
		const FVector P = Flat(Start)+Forward*Distance+Side*(Radius*Offset);
		const double Size = (19.+(I*31)%49)*(.47+Life*.76);
		Quad(P,Forward,Size*1.96,Size,EKind::Haze,Silt,.39f*Life);
		Quad(P+FVector::UpVector*(6.+24.*Life),Forward,Size*1.57,Size*.83,EKind::Haze,Sand,.57f*Life);
		const FVector Fleck = P+FVector::UpVector*(9.+FMath::Abs(FMath::Sin(13*T+I))*49.);
		Quad(Fleck,Forward,18.+13.*T,5.,EKind::Haze,FColor(250,203,125),Life);
	}
}

void FArenaWindup::Bubble(FVector Point, float Radius, float Charge)
{
	using namespace ArenaWindup;
	const FVector Center = Flat(Point);
	Quad(Center,FVector::ForwardVector,Radius*1.33,Radius*1.26,EKind::Haze,Silt,.39f+.49f*Charge);
	for (int32 I=0; I<9; ++I)
	{
		const double Angle = I*2.4+Charge*1.8;
		const FVector Dir(FMath::Cos(Angle),FMath::Sin(Angle),0.);
		const float T = FMath::Frac(Charge*1.72f+I*.62f);
		const float Size = 7.f+11.f*T;
		const FVector Pos = Center+Dir*Radius*(.51+.35*T)+FVector::UpVector*(T*38.);
		Quad(Pos,FVector(.86,0,.51),Size,Size,EKind::Bubble,Froth,FMath::Sin(T*UE_PI));
	}
}
