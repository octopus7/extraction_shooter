#include "ArenaRoar.h"

#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ArenaRoar
{
	constexpr float Duration = .90f;
	constexpr float Echo = .164f;
	constexpr float HalfArc = 2.29f;
	constexpr int32 Steps = 112;
	constexpr int32 Jets = 22;
	constexpr float RetortFront = .41f;
	constexpr float RetortLife = .61f;
	constexpr int32 Droplets = 48;

	void Strip(TArray<int32>& Indices, int32 Base, int32 Rows, int32 Columns)
	{
		for (int32 I = 1; I < Rows; ++I)
			for (int32 J = 0; J + 1 < Columns; ++J)
			{
				const int32 K = Base + (I-1)*Columns + J;
				Indices.Append({K, K+1, K+Columns, K+1, K+Columns+1, K+Columns});
			}
	}

	FColor Tint(FColor Color, float Opacity)
	{
		Color.A = FMath::RoundToInt(255.f * FMath::Clamp(Opacity, 0.f, 1.f));
		return Color;
	}
}

void FArenaRoar::Initialize(UWorld* World, bool bSwamp)
{
	Reset();
	bMint = bSwamp;
	if (!World || World->GetNetMode() == NM_DedicatedServer) return;
	if (Batch.IsValid() && Batch->GetWorld() == World) return;

	AActor* Actor = World->SpawnActor<AActor>();
	if (!Actor) return;
	auto* Mesh = NewObject<UProceduralMeshComponent>(Actor, TEXT("RoarAir"), RF_Transient);
	Actor->SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetReceivesDecals(false);
	Mesh->SetHiddenInSceneCapture(true);
	Mesh->SetVisibility(false);
	Mesh->RegisterComponent();
	Batch = Mesh;
	auto* Sound = NewObject<UAudioComponent>(Actor, TEXT("RoarVoice"), RF_Transient);
	Sound->SetupAttachment(Mesh);
	Sound->SetAutoActivate(false);
	Sound->SetSound(LoadObject<USoundBase>(nullptr, bSwamp ?
		TEXT("/Game/Environment/Tentacle/SW_MireRoar.SW_MireRoar") :
		TEXT("/Game/Environment/Mantis/SW_CoveRoar.SW_CoveRoar")));
	Sound->SetVolumeMultiplier(bSwamp ? .77f : .68f);
	Sound->RegisterComponent();
	Voice = Sound;

	auto* Ink = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Effects/M_LedExpression_VertexColorEmissive.M_LedExpression_VertexColorEmissive"));
	auto* Air = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Effects/M_LocalExplosionDistortion.M_LocalExplosionDistortion"));
	if (auto* Glow = Mesh->CreateDynamicMaterialInstance(0, Ink))
		Glow->SetScalarParameterValue(TEXT("Intensity"), 1.72f);
	Lens = Mesh->CreateDynamicMaterialInstance(1, Air);
	if (auto* Material = Lens.Get())
	{
		Material->SetScalarParameterValue(TEXT("WavePosition"), .32f);
		Material->SetScalarParameterValue(TEXT("WaveWidth"), .125f);
	}
	// Allocate the topology before the entrance and reuse it across retries.
	Draw(Mesh);
	if (bSwamp)
	{
		// Same droplet atlas and UV1 selector as the water landing effects.
		TArray<int32> Indices;
		TArray<FVector2D> UV, Tile;
		for (int32 I = 0; I < ArenaRoar::Droplets*4; I += 4)
		{
			Indices.Append({I,I+1,I+2,I,I+2,I+3});
			UV.Append({{0,0},{1,0},{1,1},{0,1}});
		}
		Tile.Init(FVector2D(2,0),UV.Num());
		Drops.SetNumZeroed(UV.Num());
		Mist.Init(FColor::Transparent,UV.Num());
		Mesh->CreateMeshSection(2,Drops,Indices,{},UV,Tile,{},{},Mist,{},false);
		Mesh->SetMaterial(2,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/Tentacle/M_MireSpray.M_MireSpray")));
		Mesh->SetMeshSectionVisible(2,false);
	}
}

void FArenaRoar::Reset()
{
	Age = -1.f;
	RetortDirection = FVector::ZeroVector;
	if (auto* Sound = Voice.Get()) Sound->Stop();
	if (auto* Mesh = Batch.Get())
	{
		Mesh->SetVisibility(false);
		if (Mesh->GetNumSections()>2) Mesh->SetMeshSectionVisible(2,false);
	}
}

void FArenaRoar::Cue(float Before, float Now, FVector Mouth)
{
	// The breath lives in the recording. The first pressure front coincides
	// with the throaty attack, after the jaw has reached full extension.
	const float Start = bMint ? .23f : .24f;
	if (Before < Start && Now >= Start && Voice.IsValid())
	{
		if (auto* Mesh = Batch.Get()) Mesh->SetWorldLocation(Mouth);
		Voice->Play(Now-Start);
	}
	if (Before < .38f && Now >= .38f) Play(Mouth);
}

void FArenaRoar::Retort(FVector Mouth, FVector Forward)
{
	if (!bMint || Drops.IsEmpty() || Forward.ContainsNaN()) return;
	Play(Mouth,Forward.GetSafeNormal2D(UE_SMALL_NUMBER,-FVector::ForwardVector));
}

void FArenaRoar::Kick(FRotator& View, float& Distance) const
{
	const float Strength = Shake();
	if (Strength <= 0.f) return;
	if (!RetortDirection.IsZero())
	{
		// The camera is already easing back from the tongue. Give it one
		// short compression and a soft catch before the next attack cue.
		const float Push = (.42f+.58f*FMath::SmoothStep(0.f,.052f,Age))*(1-FMath::SmoothStep(.052f,.15f,Age));
		const float Catch = FMath::SmoothStep(.09f,.17f,Age)*(1-FMath::SmoothStep(.17f,.32f,Age));
		const float Recoil = Strength*(Push-.33f*Catch);
		Distance += 84.f*Recoil;
		View.Pitch += .93f*Recoil+.17f*Strength*FMath::Sin(48.f*Age);
		View.Roll += .44f*Strength*FMath::Sin(36.f*Age);
		return;
	}
	// One backward shove, followed by a much smaller rotational tremor.
	const float Pull = FMath::Sin(FMath::Min(Age*8.f,1.f)*UE_HALF_PI);
	Distance += 124.f*Strength*Pull;
	View.Pitch += .93f*Strength*FMath::Sin(51.f*Age);
	View.Roll += .76f*Strength*FMath::Sin(72.f*Age);
	View.Yaw += .32f*Strength*FMath::Sin(38.f*Age);
}

void FArenaRoar::Play(FVector Origin, FVector Direction)
{
	auto* Mesh = Batch.Get();
	if (!Mesh || Origin.ContainsNaN()) return;
	Age = 0.f;
	RetortDirection = Direction;
	Mesh->SetWorldLocation(Origin);
	Draw(Mesh);
	if (Mesh->GetNumSections()>2) Mesh->SetMeshSectionVisible(2,!Direction.IsZero());
	Mesh->SetVisibility(true);
}

void FArenaRoar::Tick(float DeltaSeconds)
{
	if (Age < 0.f) return;
	Age += FMath::Max(DeltaSeconds, 0.f);
	auto* Mesh = Batch.Get();
	const float Lifetime = RetortDirection.IsZero() ? ArenaRoar::Duration : ArenaRoar::RetortLife;
	if (Mesh && Age < Lifetime) Draw(Mesh);
	else
	{
		if (Mesh) Mesh->SetVisibility(false);
		if (Mesh && !RetortDirection.IsZero()) Mesh->SetMeshSectionVisible(2,false);
		RetortDirection = FVector::ZeroVector;
		Age = -1.f;
	}
}

float FArenaRoar::Shake() const
{
	if (Age < 0.f) return 0.f;
	if (!RetortDirection.IsZero()) return .82f*(1-FMath::SmoothStep(.045f,.36f,Age));
	return FMath::Square(FMath::Max(0.f, 1.f - Age / .54f));
}

void FArenaRoar::Draw(UProceduralMeshComponent* Mesh)
{
	using namespace ArenaRoar;
	const bool bRetort = !RetortDirection.IsZero();
	const FVector Out = bRetort ? RetortDirection : -FVector::ForwardVector;
	const FVector Across = Out ^ FVector::UpVector;
	const float Time = bRetort ? Age*(Duration/RetortFront) : Age;
	const float Reach = bRetort ? .47f : 1.f;
	const bool bBuild = Mesh->GetNumSections() == 0;
	TArray<int32> Indices;
	TArray<FVector2D> UV;
	Strokes.Reset();
	Colors.Reset();
	Pressure.Reset();
	const FColor Core = bMint ? FColor(153, 255, 250) : FColor(255, 226, 153);
	const FColor Haze = bMint ? FColor(35, 206, 175) : FColor(251, 135, 48);

	// Each crest sweeps out from the open mouth. The gap behind the head
	// keeps the silhouette clear and avoids a closed attack indicator.
	constexpr float Band[] = {-54, -24, -9, -3, 0, 4, 14};
	constexpr float Density[] = {0, .072f, .13f, .44f, .85f, .24f, 0};
	constexpr int32 Width = UE_ARRAY_COUNT(Band);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const float T = FMath::Clamp((Time - Pass*Echo) / (Duration-Echo), 0.f, 1.f);
		const float Travel = T * (2.f-T);
		const float Radius = 92.f + Reach * (Pass ? 928.f : 1150.f) * Travel;
		const float Fade = FMath::SmoothStep(0.f,.086f,T) * (1-FMath::SmoothStep(.17f,1.f,T));
		if (bBuild) Strip(Indices, Strokes.Num(), Steps+1, Width);
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float A = FMath::Lerp(-HalfArc, HalfArc, float(I)/Steps);
			float S, C;
			FMath::SinCos(&S, &C, A);
			const float Edge = bRetort ? 1-FMath::SmoothStep(.67f,1.56f,FMath::Abs(A)) :
				1-FMath::SmoothStep(1.78f,HalfArc,FMath::Abs(A));
			const float Drift = A + .21f*T - .72f*Pass;
			const float Flicker = .57f + .46f*FMath::Cos(5*Drift) + .24f*FMath::Sin(11*Drift + T*3);
			const float Beam = FMath::SmoothStep(.04f,1.f,Flicker);
			const float Light = Fade * Edge * (.063f + .94f*Beam) * (Pass ? .64f : 1.f);
			const float Scale = (.62f + .66f*Beam) * (Pass ? .76f : 1.f);
			const float Front = Radius * (1 + .021f*FMath::Sin(3*Drift) + .009f*FMath::Cos(7*A-T*4));
			const FVector Ray = Out*(.94f*C)+Across*S+FVector(0,0,-.082f*C+.028f*FMath::Sin(4*Drift));
			for (int32 J = 0; J < Width; ++J)
			{
				Strokes.Add(Ray * (Front + Scale * Band[J]));
				Colors.Add(Tint(J < 3 ? Haze : Core, Light * Density[J]));
			}
			if (Pass != 0) continue;
			// Only a narrow moving ribbon refracts the scene. Its radial UVs
			// drive the existing pixel-normal offset material on the leading wave.
			const float Spread = (29 + 24*Travel) * FMath::Max(.01f,Edge);
			Pressure.Add(Ray * (Front - Spread));
			Pressure.Add(Ray * (Front + Spread));
			if (bBuild)
			{
				UV.Emplace(.5f - .04f*C, .5f + .04f*S);
				UV.Emplace(.5f - .49f*C, .5f + .49f*S);
			}
		}
		if (Pass == 0)
		{
			if (auto* Material = Lens.Get())
			{
				Material->SetScalarParameterValue(TEXT("DistortionStrength"), .27f * Fade);
				Material->SetScalarParameterValue(TEXT("RefractionAmount"), 1.f + .23f * Fade);
				Material->SetScalarParameterValue(TEXT("Opacity"), .047f * Fade);
			}
		}
	}

	// Thin air streaks break away from the wave in staggered pairs. Their
	// tails catch up with their tips as the pressure falls.
	for (int32 I = 0; I < Jets; ++I)
	{
		const float Seed = FMath::Frac(I * .381966f);
		const float A = -2.13f + (I/2)*.42f + .14f*FMath::Sin((I/2)*2.75f) + (I%2)*.059f;
		const float T = FMath::Clamp((Time - .102f*Seed) / (.42f + .21f*Seed), 0.f, 1.f);
		const float Glow = FMath::SmoothStep(0.f,.17f,T) * (1 - FMath::SmoothStep(.19f,1.f,T));
		const float Length = .5f + Reach*(125 + 162*Seed)*Glow;
		const float Radius = 136 + Reach*(840 + 438*Seed)*T*(2 - T);
		const FVector Ray = Out*FMath::Cos(A)+Across*FMath::Sin(A)+FVector(0,0,.14f*FMath::Sin(7*A));
		const FVector Side(-Ray.Y, Ray.X, 0);
		if (bBuild) Strip(Indices, Strokes.Num(), 6, 3);
		for (int32 J = 0; J < 6; ++J)
		{
			const float U = J / 5.f;
			const float Peak = FMath::Sin(UE_PI*U) * (.4f + U);
			const FVector P = Ray * (Radius - (1-U)*Length) + Side * (Length*.05f*U*U);
			const FVector Flare = Side * (.15f + (4+6*Seed)*Peak);
			Strokes.Append({P-Flare,P,P+Flare});
			Colors.Append({FColor::Transparent,Tint(Core, Glow*Peak*.73f),FColor::Transparent});
		}
	}

	if (bBuild)
	{
		Mesh->CreateMeshSection(0, Strokes, Indices, {}, {}, Colors, {}, false);
		Indices.Reset();
		Strip(Indices, 0, Steps+1, 2);
		Mesh->CreateMeshSection(1, Pressure, Indices, {}, UV, {}, {}, false);
	}
	else
	{
		Mesh->UpdateMeshSection(0, Strokes, {}, {}, Colors, {});
		Mesh->UpdateMeshSection(1, Pressure, {}, {}, {}, {});
	}
	if (bRetort) DrawDrops(Mesh);
}

void FArenaRoar::DrawDrops(UProceduralMeshComponent* Mesh)
{
	// Local +Y leads the toss, then the other cheek sheds a smaller sheet.
	// The world-space spray is free of the head as soon as it leaves the lip.
	const FVector Side = FVector::UpVector ^ RetortDirection;
	const FVector ScreenUp(.8660254,0,.5);
	for (int32 I=0; I<ArenaRoar::Droplets; ++I)
	{
		const bool bLead = I%5 < 3;
		const float Fan = FMath::Frac(.618034f*I);
		const float Speed = .5f+.5f*FMath::Sin(5.72f*I);
		const float Start = .058f*FMath::Frac(.377f*I)+(bLead ? 0.f : .106f);
		const float Life = .288f+.148f*Speed;
		const float T = FMath::Clamp(Age-Start,0.f,Life);
		const float U = T/Life;
		const FVector Out = Side*(bLead ? 1 : -1);
		const FVector Lip = Out*(94.f+62.f*Fan)-RetortDirection*(126.f*Fan);
		const FVector Drift = Out*(430.f+826.f*Speed)+RetortDirection*(595.f-1005.f*Fan);
		const double Lift = 38.+468.*FMath::Frac(.271f*I);
		const FVector Center = Lip+Drift*(T*(1-.58*T))+FVector(0,0,T*(Lift-880.*T));
		// Align the bright, tapered end of the bead with its projected velocity.
		const FVector Velocity = Drift*(1-1.16*T)+FVector(0,0,Lift-1760.*T);
		const float Angle = FMath::Atan2(float(-Velocity.Y),float(Velocity|ScreenUp));
		float S,C;
		FMath::SinCos(&S,&C,Angle);
		const float Size = (3.4f+8.6f*FMath::Frac(.431f*I))*(1-.52f*U)*(bLead ? 1.f : .83f);
		const FVector H = (C*FVector::RightVector+S*ScreenUp)*Size;
		const FVector V = (C*ScreenUp-S*FVector::RightVector)*Size*(2.95f-1.71f*U);
		const float Opacity = FMath::SmoothStep(0.f,.11f,U)*(1-FMath::SmoothStep(.43f,1.f,U));
		const int32 J = I*4;
		Drops[J]   = Center-H+V;
		Drops[J+1] = Center+H+V;
		Drops[J+2] = Center+H-V;
		Drops[J+3] = Center-H-V;
		const FColor Foam = ArenaRoar::Tint(FColor(181,249,255),.86f*Opacity);
		for (int32 K=0; K<4; ++K) Mist[J+K] = Foam;
	}
	Mesh->UpdateMeshSection(2,Drops,{},{},Mist,{});
}
