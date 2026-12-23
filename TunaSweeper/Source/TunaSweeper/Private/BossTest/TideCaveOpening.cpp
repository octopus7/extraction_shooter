#include "TideCaveOpening.h"
#include "BossTest/TentacleArena.h"
#include "BossTest/BossBounty.h"
#include "Interaction/TunaSweeperExtractionPointActor.h"
#include "MireCover.h"
#include "MireWake.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Sound/SoundBase.h"

namespace TideCave
{
	// The open patch at twelve o'clock, between the two outer pillars.
	const FVector Exit(908, 0, 6);
	constexpr float BreakAt = 1.52f;
	constexpr float ClearAt = 3.06f;

	// One unlit additive mesh. The luminous water patch and feathered bands
	// are purely visual and never affect scene lighting or visibility tests.
	UMaterialInstanceDynamic* MakeShafts(UWorld* World)
	{
		auto* Material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Environment/Tentacle/M_TideSunshaft.M_TideSunshaft"));
		if (!ensure(Material)) return nullptr;
		auto* Owner = World->SpawnActor<AActor>();
		auto* Rays = NewObject<UProceduralMeshComponent>(Owner, TEXT("CeilingRays"), RF_Transient);
		Owner->SetRootComponent(Rays);
		Rays->SetCanEverAffectNavigation(false);
		Rays->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rays->SetGenerateOverlapEvents(false);
		Rays->SetCastShadow(false);
		Rays->SetHiddenInSceneCapture(true);
		Rays->SetWorldLocation(Exit);
		Rays->RegisterComponent();
		TArray<FVector> Points;
		TArray<FLinearColor> Tint;
		TArray<int32> Indices;
		auto Grid = [&](int32 Cols, int32 Rows, auto Sample)
		{
			for (int32 Y=0; Y<=Rows; ++Y)
				for (int32 X=0; X<=Cols; ++X)
				{
					const int32 I = Points.Num();
					Sample(double(X)/Cols, double(Y)/Rows);
					if (X && Y) Indices.Append({I-Cols-2, I-Cols-1, I, I, I-1, I-Cols-2});
				}
		};
		auto Band = [&](double Offset, double Width, float Opacity)
		{
			Grid(10, 12, [&](double U, double H)
			{
				const double Lateral = Offset + (2*U-1)*Width;
				Points.Emplace(183*H + Lateral*.14, Lateral*(1.-.56*H) - 375*H, 8+895*H);
				const double Fade = FMath::SmoothStep(0.,.115,H)*(1.-FMath::SmoothStep(.70,1.,H));
				const double Edge = FMath::Square(FMath::Sin(UE_DOUBLE_PI*U));
				Tint.Emplace(1.f,.921f,.67f,Opacity*Edge*Fade*(.67+.49*H));
			});
		};
		Band(0,278,.125f);
		Band(-149,58,.215f);
		Band(-78,23,.174f);
		Band(12,95,.235f);
		Band(103,19,.185f);
		Band(149,42,.125f);
		Grid(16,16,[&](double U, double V)
		{
			const double X = 2.*U-1., Y = 2.*V-1.;
			Points.Emplace(X*197., Y*243.-X*53., 5.);
			Tint.Emplace(.96f,.88f,.54f,.22f*FMath::Square(FMath::Max(0.,1.-X*X-Y*Y)));
		});
		Rays->CreateMeshSection_LinearColor(0, Points, Indices, {}, {}, Tint, {}, false, false);
		auto* Sun = Rays->CreateDynamicMaterialInstance(0, Material);
		if (Sun) Sun->SetScalarParameterValue(TEXT("OpenSky"), 0.f);
		Rays->SetVisibility(false);
		return Sun;
	}
}

void FTideCaveOpening::Initialize(UWorld* World)
{
	if (FApp::CanEverRender()) Sun = TideCave::MakeShafts(World);
	BreakSound.Reset(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_barrel_explosion_b.SW_barrel_explosion_b")));
	ImpactSound.Reset(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Imported/SW_Stone_A_Hit.SW_Stone_A_Hit")));
	Dust.Reset(LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Effects/SmallBursts/NS_SB_Dust.NS_SB_Dust")));
	Smoke.Reset(LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_ExtractionSmoke.NS_ExtractionSmoke")));
}

void FTideCaveOpening::Advance(ATentacleArenaMode& Arena, float DeltaSeconds, const FVector& Player,
	FVector& Focus, float& Distance, FRotator& View)
{
	using namespace TideCave;
	const float Before = Time;
	Time += DeltaSeconds;
	const auto Crossed = [&](float At) { return Before < At && Time >= At; };
	UWorld* World = Arena.GetWorld();
	const FVector Roof = Exit + FVector(30,-45,567);
	if (Crossed(BreakAt))
	{
		UGameplayStatics::PlaySoundAtLocation(World, BreakSound.Get(), Roof, .64f, .76f);
		Arena.Cover->DropStone(Roof, true);
		if (Dust) UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Dust.Get(), Roof, FRotator::ZeroRotator, FVector(1.9));
	}
	if (Crossed(BreakAt+.28f)) Arena.Cover->DropStone(Roof + FVector(63,93,87), true);
	if (Crossed(BreakAt+.53f)) Arena.Cover->DropStone(Roof + FVector(-65,27,-80), false);
	for (int32 I=0; I<3; ++I)
	{
		if (!Crossed(BreakAt+.65f+.22f*I)) continue;
		const FVector Impact = Exit + FVector(53-I*64, I==1 ? 110 : -98, 0);
		Arena.Wake->Splash(Impact, I==0 ? 189.f : 118.f);
		UGameplayStatics::PlaySoundAtLocation(World, ImpactSound.Get(), Impact, .79f-.14f*I, .56f+.14f*I);
	}
	if (auto* Light = Sun.Get(); Light && Time > BreakAt+.14f && Before < ClearAt+.4f)
	{
		if (auto* Rays = Light->GetTypedOuter<UProceduralMeshComponent>()) Rays->SetVisibility(true);
		Light->SetScalarParameterValue(TEXT("OpenSky"), FMath::SmoothStep(BreakAt+.14f, ClearAt+.4f, Time));
	}
	if (Crossed(ClearAt))
	{
		auto* Point = World->SpawnActor<ATunaSweeperExtractionPointActor>(Exit, FRotator::ZeroRotator);
		if (ensure(Point))
		{
			Point->ConfigureExtractionPointDefaults(TunaSweeperBuildFlavor::GetBunkerLevelName(), 169.f, 4.f, 5.f,
				Smoke.Get(), {}, {}, {}, FText::GetEmpty(), TEXT("ui.transition.returning_to_bunker"));
			Point->SetSmokeSignalWind(FVector2D(.63,-.78), 37.f);
		}
	}

	// Keep the falling debris in frame. Release the chest close-up when the
	// player moves away so that the smoke circle remains legible underfoot.
	const float Reveal = FMath::SmoothStep(.86f,1.58f,Time)*(1.f-FMath::SmoothStep(4.7f,5.6f,Time));
	Focus = FMath::Lerp(Focus, FMath::Lerp(Player,Exit+FVector(95,98,310),.59), Reveal);
	Distance = FMath::Lerp(Distance, FMath::Max(1750.f, 760.f+1.23f*float(FVector::Dist2D(Player,Exit))), Reveal);
	const float Jolt = FMath::Clamp((Time-BreakAt)/.53f,0.f,1.f);
	View.Pitch += .91f*FMath::Sin(Jolt*26.f)*FMath::Square(1.f-Jolt);
	if (Time > ClearAt && Arena.Bounty)
	{
		const float Follow = FMath::SmoothStep(ClearAt,4.44f,Time) *
			(1.-FMath::SmoothStep(500.,920.,FVector::Dist2D(Player,Exit))) *
			FMath::SmoothStep(184.,414.,FVector::Dist2D(Player,Arena.Bounty->LandingPoint()));
		Focus = FMath::Lerp(Focus, Player + FVector(94,0,14), Follow);
		Distance = FMath::Lerp(Distance, 1480.f, Follow);
	}
}
