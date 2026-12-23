#include "MireFragments.h"
#include "MireWake.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace MireFragments
{
	constexpr double Gravity = 1640.;
	constexpr float Settle = .13f;
}

void FMireFragments::Initialize(UProceduralMeshComponent* InMesh)
{
	Mesh = InMesh;
	Reset();
}

void FMireFragments::InitializeRocks(UWorld* World)
{
	auto* Actor = World->SpawnActor<AActor>();
	for (int32 Index=0; Index<UE_ARRAY_COUNT(Stones); ++Index)
	{
		auto* Rock = LoadObject<UStaticMesh>(nullptr, Index
			? TEXT("/Game/Environment/Tentacle/SM_MireRockC.SM_MireRockC")
			: TEXT("/Game/Environment/Tentacle/SM_MireRockB.SM_MireRockB"));
		if (!ensure(Rock)) continue;
		auto* Pieces = NewObject<UInstancedStaticMeshComponent>(Actor,Index ? TEXT("ShardsB") : TEXT("ShardsA"),RF_Transient);
		if (!Actor->GetRootComponent()) Actor->SetRootComponent(Pieces);
		else Pieces->SetupAttachment(Actor->GetRootComponent());
		Pieces->SetCanEverAffectNavigation(false);
		Pieces->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pieces->SetGenerateOverlapEvents(false);
		Pieces->SetStaticMesh(Rock);
		Pieces->SetHiddenInSceneCapture(true);
		Pieces->RegisterComponent();
		Stones[Index].Mesh = Pieces;
		Stones[Index].Bounds = Rock->GetBounds();
	}
}

void FMireFragments::FStoneBatch::Flush()
{
	auto* Pieces = Mesh.Get();
	if (!Pieces) return;
	if (Poses.Num()!=Pieces->GetInstanceCount())
	{
		Pieces->ClearInstances();
		if (!Poses.IsEmpty()) Pieces->AddInstances(Poses,false,false,false);
	}
	else if (!Poses.IsEmpty()) Pieces->BatchUpdateInstancesTransforms(0,Poses,false,true,true);
	Poses.Reset();
}

void FMireFragments::Reset()
{
	for (auto& Burst : Bursts) Burst.Pieces.Reset();
	for (auto& Layer : Stones) Layer.Flush();
	if (auto* Renderer = Mesh.Get())
	{
		Renderer->SetVisibility(false);
		for (int32 I=0; I<Renderer->GetNumSections(); ++I) Renderer->SetMeshSectionVisible(I,false);
	}
}

void FMireFragments::Tear(const FVector& Point, const FVector& Normal, const FVector& Shot)
{
	// Eject from the shot's entry side, even if the shell is hit at a grazing angle.
	const FVector Outward = (Normal - Shot*.65).GetSafeNormal2D(UE_SMALL_NUMBER,Point.GetSafeNormal2D());
	Emit(Point+Outward*8.,Outward,false,false);
}

void FMireFragments::Shatter(const FVector& Center, bool bBreak)
{
	Emit(Center,-Center.GetSafeNormal2D(),true,bBreak);
}

void FMireFragments::DropStone(const FVector& Ceiling, bool bLarge)
{
	Emit(Ceiling, FVector::ForwardVector, true, bLarge, true);
}

void FMireFragments::Emit(FVector Origin, FVector Outward, bool bStone, bool bBreak, bool bFalling)
{
	FBurst* Burst = &Bursts[0];
	for (auto& Candidate : Bursts)
	{
		if (Candidate.Pieces.IsEmpty()) { Burst = &Candidate; break; }
		if (Candidate.End-Candidate.Age < Burst->End-Burst->Age) Burst = &Candidate;
	}
	Burst->Age = Burst->End = 0.f;
	Burst->Pieces.Reset();
	const int32 Count = bStone ? (bBreak ? 23 : 5) : 9;
	for (int32 I=0; I<Count; ++I)
	{
		const float A = I*137.51f + Random.FRandRange(-17.f,17.f);
		const FVector Dir = Outward.RotateAngleAxis(bStone ? A : 73.f*FMath::Sin(FMath::DegreesToRadians(A)),FVector::UpVector);
		const bool bLarge = I < (bBreak ? 7 : 3);
		FPiece& P = Burst->Pieces.AddDefaulted_GetRef();
		P.Origin = Origin + Dir * (bStone ? Random.FRandRange(49.,88.) : Random.FRandRange(2.,13.));
		P.Origin.Z = bStone ? Random.FRandRange(55.,184.) : FMath::Max(28.,Origin.Z + Random.FRandRange(-16.,16.));
		const double Speed = bStone ? (bBreak ? 326. : 130.) : 477.;
		P.Velocity = Dir*Speed*Random.FRandRange(.57,1.19);
		P.Velocity.Z = Random.FRandRange(135.,438.)*(bLarge ? .83 : 1.);
		P.Spin = Random.VRand();
		P.Phase = Random.FRandRange(0.f,UE_TWO_PI);
		P.AngularSpeed = Random.FRandRange(5.f,15.f);
		P.Radius = (bStone ? (bBreak ? 33.f : 7.f) : 16.f) * Random.FRandRange(.69f,1.11f)
			* (bLarge ? 1.f : .42f);
		P.Stretch = bStone ? Random.FRandRange(.82f,1.52f) : (bLarge ? Random.FRandRange(1.45f,2.1f) : 1.3f);
		if (bFalling)
		{
			P.Origin = Origin + Dir * Random.FRandRange(12., 97.);
			P.Origin.Z += Random.FRandRange(-62., 106.);
			P.Velocity = Dir*Random.FRandRange(53., 208.);
			P.Velocity.Z = -Random.FRandRange(40., 278.);
			P.AngularSpeed *= .53f;
			P.Radius *= I < 3 ? 1.86f : 1.36f;
		}
		const double V = P.Velocity.Z;
		P.Travel = (V+FMath::Sqrt(V*V+2*MireFragments::Gravity*P.Origin.Z))/MireFragments::Gravity;
		Burst->End = FMath::Max(Burst->End,P.Travel+MireFragments::Settle);
	}
}

void FMireFragments::Advance(float DeltaSeconds, FMireWake& Wake)
{
	auto* Renderer = Mesh.Get();
	bool bActive = false;
	for (int32 Slot=0; Slot<UE_ARRAY_COUNT(Bursts); ++Slot)
	{
		FBurst& Burst = Bursts[Slot];
		if (Burst.Pieces.IsEmpty()) continue;
		const float Before = Burst.Age;
		Burst.Age += DeltaSeconds;
		if (Burst.Age >= Burst.End)
		{
			Burst.Pieces.Reset();
			if (Renderer && Renderer->GetProcMeshSection(Slot)) Renderer->SetMeshSectionVisible(Slot,false);
			continue;
		}
		bActive = true;
		if (Renderer) Surface.Begin(Renderer->GetProcMeshSection(Slot));
		for (const auto& P : Burst.Pieces)
		{
			const double T = FMath::Min(P.Travel,Burst.Age);
			const FVector V = P.Velocity - FVector::UpVector*(MireFragments::Gravity*T);
			const FVector Center = P.Origin + (P.Velocity+V)*(.5*T);
			if (Before < P.Travel && Burst.Age >= P.Travel && P.Radius > 7)
				Wake.Ripple(Renderer ? Renderer->GetComponentTransform().TransformPosition(Center) : Center,P.Radius*2.1f);
			const float Sink = FMath::SmoothStep(P.Travel-.055f,P.Travel+MireFragments::Settle,Burst.Age);
			const double Size = P.Radius * FMath::Max(.001f,1.f-Sink);
			const FVector Position = Center - FVector::UpVector*(Sink*(P.Radius+6));
			const double Spin = P.Phase+P.AngularSpeed*T;
			if (!Renderer)
			{
				auto& Layer = Stones[P.Phase > UE_PI ? 1 : 0];
				const FQuat Q(P.Spin,Spin);
				const FVector Scale = FVector(P.Stretch,.85,1.13)*(Size/FMath::Max(1.,Layer.Bounds.BoxExtent.GetMax()));
				Layer.Poses.Emplace(Q,Position-Q.RotateVector(Layer.Bounds.Origin*Scale),Scale);
				continue;
			}
			// The first three pieces are strips of mantle. Roll their entire local
			// frame so a strip won't flip as its long axis passes through vertical.
			const bool bStrip = P.Stretch > 1.4f;
			MireSurface::FAxis Frame(bStrip ? P.Velocity : V);
			if (bStrip)
			{
				const FQuat Roll(P.Spin,Spin);
				Frame.Along = Roll.RotateVector(Frame.Along);
				Frame.Right = Roll.RotateVector(Frame.Right);
				Frame.Up = Roll.RotateVector(Frame.Up);
			}
			const int32 Rings = bStrip ? 12 : 5;
			const double Flex = FMath::Sin(Spin*1.7);
			const double Length = P.Stretch*(bStrip ? 1.08+.16*Flex : 1.);
			Surface.Sweep(Frame,Rings,bStrip ? 12 : 8,[&](int32 Row, double Angle)
			{
				const double Theta = UE_DOUBLE_PI*Row/(Rings+1);
				const double X = -FMath::Cos(Theta);
				const double Bulge = FMath::Sin(Theta);
				const double Seam = bStrip ? FMath::Sin(Angle+X*.85+P.Phase)*Bulge : 0.;
				const double Lobe = bStrip ? .19*FMath::Sin(5.4*X-Spin*.9)-.11*Flex : 0.;
				const double Width = Size*Bulge*(1.+Lobe+.42*X);
				const double Bend = bStrip ? Size*Bulge*Bulge*(.8*Flex+.52*X) : 0.;
				const FVector Point = Position + Frame.Along*(Size*Length*X) +
					Frame.Right*(Bend+Width*FMath::Cos(Angle)) +
					Frame.Up*(Width*FMath::Sin(Angle)*(bStrip ? .62 : .93));
				const double Shade = FMath::Clamp(.51+.25*X+.4*Seam,0.,1.);
				const FVector Pigment = FMath::Lerp(FVector(3,9,91),FVector(13,179,248),Shade*Shade);
				Surface.Point(Point,Pigment,.12,bStrip ? .29 : .21);
			});
		}
		if (Renderer)
		{
			Surface.Submit(Renderer,Slot);
			Renderer->SetMeshSectionVisible(Slot,true);
		}
	}
	if (!Renderer)
		for (auto& Layer : Stones) Layer.Flush();
	else if (Renderer->IsVisible() != bActive) Renderer->SetVisibility(bActive);
}
