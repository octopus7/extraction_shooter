#include "Title/TitleTransfer.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr float AssemblySeconds = 1.f;
	constexpr float FadeSeconds = .08f;
	constexpr float CoolSeconds = 3.5f;
	constexpr float FinishSeconds = 4.7f;
	const FName TransferSeconds(TEXT("TransferSeconds"));

	constexpr float MaxSparkLife = .30f;
	constexpr int32 TrailInterval = 5;

	FVector ArcPosition(const FVector& Start, const FVector& Travel, float Apex, float U)
	{
		return Start + Travel * U + FVector::UpVector * (4.f * Apex * U * (1.f - U));
	}

	// Bake strips along the flight curves once for the fixed camera at the origin.
	// M_TransferTrail moves the glow along them using the shared transfer clock.
	void AppendArc(FProcMeshSection& Section, const FVector& Start, const FVector& Travel,
		float Apex, float Arrival, float Duration, float HalfWidth, bool bSpark)
	{
		const int32 Steps = bSpark ? 5 : 12;
		const FVector2D Timing(Arrival, Duration);
		const float Length = Travel.Size();
		const float Extent = bSpark ? HalfWidth : FMath::Min(HalfWidth * 11.f, Length * .4f);
		const FVector2D Shape(Extent / Length, bSpark ? 1. : 0.);
		FVector Side = FVector::RightVector;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float U = float(Step) / Steps;
			const FVector P = ArcPosition(Start, Travel, Apex, U);
			const FVector Tangent = Travel + FVector::UpVector * (4.f * Apex * (1.f - 2.f * U));
			FVector Cross = FVector::CrossProduct(P, Tangent);
			if (Cross.Normalize()) Side = FVector::DotProduct(Cross, Side) < 0. ? -Cross : Cross;

			const uint32 Base = Section.ProcVertexBuffer.Num();
			for (float Sign : {-1.f, 1.f})
			{
				FProcMeshVertex& V = Section.ProcVertexBuffer.AddDefaulted_GetRef();
				V.Position = P + Side * (Sign * HalfWidth);
				V.UV0 = FVector2D(U, Sign);
				V.UV1 = Timing;
				V.UV2 = Shape;
				Section.SectionLocalBox += V.Position;
			}
			if (Step > 0)
				Section.ProcIndexBuffer.Append({Base - 2, Base - 1, Base, Base, Base - 1, Base + 1});
		}
	}

	// M_TransferBody and M_TransferFace use this same lattice on the camera's
	// 300 cm reference plane. All depths in a cell appear at once, including
	// the blink mesh. The tile hash makes the front uneven without frame noise.
	float ArrivalSeconds(const FVector& P)
	{
		const float Project = 300.f / P.X;
		const int32 Row = FMath::Clamp(FMath::FloorToInt((P.Z * Project + 78.) / 3.), 0, 47);
		const float Pitch = Row < 14 ? 3.75f : (Row < 36 ? 3.f : 2.5f);
		const int32 Col = FMath::FloorToInt(P.Y * Project / Pitch);
		const int32 Seed = (Col * 93 + Row * 127 + Col * Row * 29) & 255;
		const float Spread = FMath::Min(1.f, FMath::Min(Row, 47 - Row) * .25f);
		const float Drift = 1.45f * FMath::Sin(Col * .59f + Row * .19f) + 1.4f * (Seed / 255.f - .5f);
		return .14f + (Row + Seed / 255.f + Spread * Drift) * (.86f / 48.f);
	}
}

UTitleTransfer::UTitleTransfer()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UTitleTransfer::Prepare(APlayerController& Player)
{
	if (!Player.IsLocalController()) return;
	UStaticMeshComponent* Body = nullptr;
	for (TActorIterator<AStaticMeshActor> It(Player.GetWorld()); It; ++It)
	{
		auto* Candidate = It->GetStaticMeshComponent();
		if (Candidate->GetStaticMesh() && Candidate->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/TitleScene/Character/Body/")))
		{
			Body = Candidate;
			break;
		}
	}
	if (!Body) return;

	TArray<AActor*> Attached;
	Body->GetOwner()->GetAttachedActors(Attached);
	USkeletalMeshComponent* Face = nullptr;
	for (AActor* Part : Attached)
	{
		Face = Part->FindComponentByClass<USkeletalMeshComponent>();
		if (Face) break;
	}
	if (!Face) return;

	auto* Grid = LoadObject<UTitleTransferGrid>(nullptr, TEXT("/Game/Effects/TitleTransfer/DA_TitleGrid.DA_TitleGrid"));
	auto* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* CubeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/TitleTransfer/M_TransferCube.M_TransferCube"));
	auto* BodyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/TitleTransfer/M_TransferBody.M_TransferBody"));
	auto* FaceMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/TitleTransfer/M_TransferFace.M_TransferFace"));
	if (!Grid || Grid->SurfaceSamples.IsEmpty() || !CubeMesh || !CubeMaterial || !BodyMaterial || !FaceMaterial) return;

#if WITH_EDITOR
	// Hidden components may not request their first shader permutations until the
	// reveal. Complete those requests during map setup, before the entry fade.
	for (auto* Material : {BodyMaterial, FaceMaterial, CubeMaterial})
		Material->EnsureIsComplete();
#endif

	auto* Effect = NewObject<UTitleTransfer>(&Player);
	Effect->RegisterComponent();
	if (auto* Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Effects/TitleTransfer/MPC_TitleTransfer.MPC_TitleTransfer")))
		Effect->Lighting = Player.GetWorld()->GetParameterCollectionInstance(Collection);
	Effect->Parts = {Body, Face};
	const FVector Origin = Body->GetComponentLocation();
	for (auto* Part : {static_cast<UMeshComponent*>(Body), static_cast<UMeshComponent*>(Face)})
	{
		Effect->Originals.Add(Part->GetMaterial(0));
		auto* Surface = UMaterialInstanceDynamic::Create(Part == Body ? BodyMaterial : FaceMaterial, Effect);
		Surface->SetVectorParameterValue(TEXT("Grid"), FLinearColor(Origin.X, Origin.Y, Origin.Z));
		Effect->Surfaces.Add(Surface);
		Part->SetVisibility(false);
		Part->SetMaterial(0, Surface);
	}

	// Owned by the body so the menu's existing background snapshot excludes the entire effect.
	auto* Instances = NewObject<UInstancedStaticMeshComponent>(Body->GetOwner());
	Effect->Cubes = Instances;
	Instances->SetMobility(EComponentMobility::Movable);
	Instances->SetStaticMesh(CubeMesh);
	Instances->SetMaterial(0, CubeMaterial);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetGenerateOverlapEvents(false);
	Instances->SetCanEverAffectNavigation(false);
	Instances->SetCastShadow(false);
	Instances->SetNumCustomDataFloats(2);
	Instances->RegisterComponent();
	Instances->SetVisibility(false);

	// Samples were depth-tested against the forest and both meshes at bake time.
	// The camera faces +X with +Y to the right. Start off the surface towards
	// the viewer so the incoming arc stays in front of already revealed parts.
	FRandomStream Random(4731);
	FRandomStream SpinRandom(9301); // Keep the authored paths independent of spin.
	const FVector Center = Body->Bounds.Origin;
	for (const FVector4& Sample : Grid->SurfaceSamples)
	{
		const FVector Target(Sample.X, Sample.Y, Sample.Z);
		const float Size = Sample.W;
		const float Arrival = ArrivalSeconds(Target);
		const float Side = FMath::Clamp((Target.Y - Center.Y) / 32., -1., 1.);
		const float Angle = Side * .76f + Random.FRandRange(-.83f, .83f);
		const FVector Direction(-FMath::Cos(Angle), FMath::Sin(Angle), Random.FRandRange(-.14f, .28f));
		FVector Offset = Direction.GetSafeNormal() * Random.FRandRange(28.f, 50.f);
		Offset.Z = FMath::Max(Offset.Z, -73. + Size * .5 - Target.Z);
		const float Tilt = Random.FRandRange(-26.f, -12.f);
		const float Yaw = Random.FRandRange(15.f, 37.f) * (Side > 0.f ? 1.f : -1.f);
		const FQuat LandingRotation = FRotator(Tilt, Yaw, Random.FRandRange(-6.f, 6.f)).Quaternion();
		const FVector Axis = SpinRandom.GetUnitVector();
		const float AngleRadians = FMath::DegreesToRadians(SpinRandom.FRandRange(45.f, 100.f));
		const FQuat LaunchRotation = FQuat(Axis, AngleRadians) * LandingRotation;
		const float Duration = Random.FRandRange(.18f, .24f);
		const float Apex = Random.FRandRange(5.f, 10.f);
		Effect->Flights.Add({Target, Offset, LaunchRotation, LandingRotation, Size, Apex, Arrival, FMath::Min(Duration, Arrival)});
	}
	Effect->CreateTrails();
	Effect->Flights.Sort([](const FFlight& A, const FFlight& B)
	{
		return A.Target.SizeSquared() > B.Target.SizeSquared();
	});
	for (const FFlight& Flight : Effect->Flights)
		Effect->Transforms.Emplace(Flight.LaunchRotation, Flight.Target, FVector(.00001));
	Instances->AddInstances(Effect->Transforms, false, false, false);
}

void UTitleTransfer::CreateTrails()
{
	if (!Lighting || Flights.Num() < TrailInterval) return;
	auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/TitleTransfer/M_TransferTrail.M_TransferTrail"));
	if (!Material) return;
#if WITH_EDITOR
	Material->EnsureIsComplete();
#endif

	// One sample per group of five in surface order, before the translucent depth sort.
	FRandomStream Random(6157);
	FProcMeshSection Section;
	for (int32 Start = 0; Start + TrailInterval <= Flights.Num(); Start += TrailInterval)
	{
		const FFlight& Flight = Flights[Start + Random.RandRange(0, TrailInterval - 1)];
		AppendArc(Section, Flight.Target + Flight.Offset, -Flight.Offset, Flight.Apex,
			Flight.Arrival, Flight.Duration, Flight.Size * .26f, false);

		if (Random.FRand() > .32f) continue;
		// Keep the lateral momentum of the incoming cube and scatter off the surface.
		const FVector View = Flight.Target.GetSafeNormal();
		const FVector Incoming = -Flight.Offset - FVector::UpVector * (4.f * Flight.Apex);
		const FVector Drift = FVector::VectorPlaneProject(Incoming, View).GetSafeNormal();
		const int32 Count = Random.RandRange(1, 2);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Direction = Drift.RotateAngleAxis(Random.FRandRange(-72.f, 72.f), View);
			const FVector Travel = Direction * Random.FRandRange(3.5f, 8.f) - View * 4.f;
			const float Apex = Random.FRandRange(.9f, 2.2f);
			const float Life = Random.FRandRange(.15f, MaxSparkLife);
			AppendArc(Section, Flight.Target - View, Travel, Apex, Flight.Arrival,
				Life, Random.FRandRange(.27f, .51f), true);
		}
	}

	Trails = NewObject<UProceduralMeshComponent>(Cubes->GetOwner());
	Trails->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trails->SetCanEverAffectNavigation(false);
	Trails->SetCastShadow(false);
	Trails->SetVisibleInRayTracing(false);
	Trails->SetVisibility(false);
	Trails->SetTranslucentSortPriority(-1);
	Trails->SetMaterial(0, Material);
	Trails->SetProcMeshSection(0, Section);
	Trails->RegisterComponent();
}

void UTitleTransfer::Start(float EntryFadeSeconds)
{
	Elapsed = -EntryFadeSeconds;
	SetComponentTickEnabled(true);
}

void UTitleTransfer::SetCapturingBackdrop(bool bCapturing)
{
	bCapturingBackdrop = bCapturing;
	UpdateSpill();
}

void UTitleTransfer::UpdateSpill()
{
	if (Lighting)
	{
		const bool bLit = !bCapturingBackdrop && Elapsed > 0.f && Elapsed < CoolSeconds;
		Lighting->SetScalarParameterValue(TransferSeconds, bLit ? Elapsed : -1.f);
	}
}

void UTitleTransfer::AnimateCubes(float Previous)
{
	for (int32 Index = 0; Index < Flights.Num(); ++Index)
	{
		const FFlight& Flight = Flights[Index];
		const float Age = Elapsed - Flight.Arrival;
		if (Age < -Flight.Duration || Previous >= Flight.Arrival + FadeSeconds) continue;

		const float T = FMath::Clamp(1.f + Age / Flight.Duration, 0.f, 1.f);
		const float Growth = T * (2.f - T);
		const float Alpha = FMath::SmoothStep(0.f, .82f, T) * (1.f - FMath::SmoothStep(0.f, FadeSeconds, Age));
		const float Flash = 1.f - FMath::SmoothStep(0.f, .041f, FMath::Abs(Age));
		// Accelerate along the arc while easing rotation to rest at contact.
		const float Travel = T * (.5f + .5f * T);
		const FVector Position = ArcPosition(Flight.Target + Flight.Offset, -Flight.Offset, Flight.Apex, Travel);
		Transforms[Index].SetTranslation(Position);
		Transforms[Index].SetRotation(Age >= 0.f ? Flight.LandingRotation :
			FQuat::Slerp(Flight.LaunchRotation, Flight.LandingRotation, FMath::SmoothStep(0.f, 1.f, T)));
		// The engine cube has 100 cm sides. Hold full size through the fade.
		const float Scale = Age < FadeSeconds ? .01f * Flight.Size * Growth : 0.f;
		Transforms[Index].SetScale3D(FVector(FMath::Max(.00001f, Scale)));
		const float Data[] = {Alpha, Flash};
		Cubes->SetCustomData(Index, MakeArrayView(Data), false);
	}
	Cubes->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
}

void UTitleTransfer::TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Delta, Type, Tick);
	const float Previous = Elapsed;
	Elapsed += Delta;
	if (Elapsed < 0.f) return;
	if (Elapsed >= FinishSeconds)
	{
		Finish();
		DestroyComponent();
		return;
	}
	for (auto& Surface : Surfaces)
		Surface->SetScalarParameterValue(TEXT("Elapsed"), Elapsed);
	if (Previous <= 0.f && Cubes)
	{
		for (auto& Part : Parts) Part->SetVisibility(true);
		Cubes->SetVisibility(true);
		if (Trails) Trails->SetVisibility(true);
	}
	if (Previous < CoolSeconds) UpdateSpill();
	if (Elapsed < AssemblySeconds + FadeSeconds)
	{
		AnimateCubes(Previous);
	}
	else if (Cubes)
	{
		Cubes->DestroyComponent();
		Cubes = nullptr;
		Flights.Empty();
		Transforms.Empty();
	}
	if (Trails && Elapsed >= AssemblySeconds + MaxSparkLife)
	{
		Trails->DestroyComponent();
		Trails = nullptr;
	}
}

void UTitleTransfer::Finish()
{
	if (IsValid(Lighting)) Lighting->SetScalarParameterValue(TransferSeconds, -1.f);
	Lighting = nullptr;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (IsValid(Parts[Index]) && Parts[Index]->GetMaterial(0) == Surfaces[Index])
		{
			Parts[Index]->SetVisibility(true);
			Parts[Index]->SetMaterial(0, Originals[Index]);
		}
	}
	Parts.Reset();
	if (IsValid(Trails)) Trails->DestroyComponent();
	Trails = nullptr;
	if (IsValid(Cubes)) Cubes->DestroyComponent();
	Cubes = nullptr;
}

void UTitleTransfer::EndPlay(const EEndPlayReason::Type Reason)
{
	Finish();
	Super::EndPlay(Reason);
}
