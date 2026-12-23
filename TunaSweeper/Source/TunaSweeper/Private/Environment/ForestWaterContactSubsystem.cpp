#include "Environment/ForestWaterContactSubsystem.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Environment/TunaSweeperShallowPuddleActor.h"
#include "Environment/RainBasin.h"
#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "StaticMeshResources.h"
#include "TimerManager.h"

namespace WaterContact
{
	constexpr float SampleSeconds = 0.075f;
	constexpr int32 MaxRings = 8;
	constexpr double RingSeconds = 1.15;
	constexpr double WetSeconds = 3.4;
	constexpr int32 MaxSteps = 8;
	const FName SurfaceTag(TEXT("WaterSurface"));

	// Signed distance in UV0.x and the moving wash in the coastal materials.
	// Follow the large wave and leave a small margin for the broken foam at its edge.
	// No texture readback, extra ground traces or water collision.
	double WaveFront(const FVector& P, double Time, float Period)
	{
		const double Cycle = Time / Period + .105 * FMath::Sin(P.Y * .00086)
			+ .055 * FMath::Sin(P.Y * .0026 + P.X * .00028);
		const double Phase = Cycle - FMath::FloorToDouble(Cycle);
		const double Runup = FMath::SmoothStep(0., .36, Phase) * (1. - FMath::SmoothStep(.36, .96, Phase));
		const double Low = 68. + 17. * FMath::Sin(P.Y * .009 + 1.125) + 15. * FMath::Sin(P.Y * .0038 + 1.3);
		const double Reach = 247. + 54. * FMath::Sin(P.Y * .0015 + 1.) + 21. * FMath::Sin(P.Y * .0027);
		return Low - Reach * Runup + 16.;
	}
}

void UForestWaterContactSubsystem::RegisterSurface(UStaticMeshComponent* Component)
{
	const UStaticMesh* Asset = Component->GetStaticMesh();
	if (!Asset || Component->IsA<UInstancedStaticMeshComponent>()) return;
	const bool bTagged = Component->ComponentHasTag(WaterContact::SurfaceTag);
	const auto& Slots = Asset->GetStaticMaterials();
	if (!Asset->bAllowCPUAccess)
	{
		// An explicitly tagged two-triangle plane is also usable in cooked builds.
		// Never substitute the bounds of a shoreline, irregular mesh or distant backdrop.
		if (bTagged && Slots.Num() == 1 && Asset->GetBoundingBox().GetSize().Z < .01 &&
			Asset->GetRenderData() && !Asset->GetRenderData()->LODResources.IsEmpty() &&
			Asset->GetRenderData()->LODResources.Last().GetNumTriangles() == 2)
		{
			Surfaces.AddDefaulted_GetRef().Mesh = Component;
		}
		return;
	}

	const FStaticMeshRenderData* Render = Asset->GetRenderData();
	if (!Render || Render->LODResources.IsEmpty()) return;
	const FStaticMeshLODResources& LOD = Render->LODResources.Last();
	const auto& Positions = LOD.VertexBuffers.PositionVertexBuffer;
	const auto& UVs = LOD.VertexBuffers.StaticMeshVertexBuffer;
	if (!Positions.GetNumVertices() || !LOD.IndexBuffer.GetNumIndices()) return;
	const FIndexArrayView Indices = LOD.IndexBuffer.GetArrayView();
	FSurface Surface;
	Surface.Mesh = Component;
	bool bHasShore = false;
	for (const FStaticMeshSection& Section : LOD.Sections)
	{
		const int32 Slot = Section.MaterialIndex;
		if (!Slots.IsValidIndex(Slot) || !Section.NumTriangles) continue;
		UMaterialInterface* Material = Component->GetMaterial(Slot);
		const bool bTidal = Material && TidalSurfaceMaterials.Contains(FSoftObjectPath(Material->GetMaterial()));
		if (!bTidal && !bTagged && !WaterSurfaceSlots.Contains(Slots[Slot].MaterialSlotName)) continue;
		if (bTidal && (!UVs.GetNumTexCoords() || UVs.GetNumVertices() != Positions.GetNumVertices())) continue;
		float Period = 0;
		if (bTidal)
		{
			float Seconds = 7.4f;
			Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("WavePeriod")), Seconds);
			Period = FMath::Max(3.f, Seconds);
			bHasShore = true;
		}
		if (Surface.Vertices.IsEmpty())
		{
			Surface.Vertices.Reserve(Positions.GetNumVertices());
			for (uint32 I = 0; I < Positions.GetNumVertices(); ++I)
			{
				Surface.Vertices.Emplace(Positions.VertexPosition(I), 0.f);
			}
			// Bound the grid even if a large plane is authored as two triangles.
			Surface.CellSize = FMath::Max(125., Asset->GetBoundingBox().GetSize().GetMax() / 128.);
		}
		for (uint32 N = 0, I = Section.FirstIndex; N < Section.NumTriangles; ++N, I += 3)
		{
			const FSurface::FTriangle Tri{Indices[I], Indices[I+1], Indices[I+2], Period};
			FBox2f Box(ForceInit);
			float Farthest = -FLT_MAX;
			for (uint32 Id : {Tri.A, Tri.B, Tri.C})
			{
				FVector4f& Vertex = Surface.Vertices[Id];
				if (bTidal)
				{
					Vertex.W = UVs.GetVertexUV(Id, 0).X * 2048.f;
					Farthest = FMath::Max(Farthest, Vertex.W);
				}
				Box += FVector2f(Vertex.X, Vertex.Y);
			}
			if (bTidal && Farthest < -320.f) continue;
			const FIntPoint Min = Surface.Cell(Box.Min), Max = Surface.Cell(Box.Max);
			for (int32 X = Min.X; X <= Max.X; ++X)
				for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
					Surface.Cells.FindOrAdd(FIntPoint(X,Y)).Add(Tri);
		}
	}
	if (Surface.Cells.IsEmpty()) return;
	// The same visible sheet covers dry sand and the submerged landscape.
	if (bHasShore) Component->SetReceivesDecals(true);
	Surfaces.Add(MoveTemp(Surface));
}

bool UForestWaterContactSubsystem::FSurface::Sample(const FVector& Ground, double Time, double& SurfaceZ, FTide& Tide) const
{
	const FTransform& Transform = Mesh->GetComponentTransform();
	FVector Local = Transform.InverseTransformPosition(Ground);
	if (Vertices.IsEmpty())
	{
		const FBox Plane = Mesh->GetStaticMesh()->GetBoundingBox();
		if (!Plane.IsInsideOrOnXY(Local)) return false;
		Local.Z = Plane.GetCenter().Z;
		SurfaceZ = Transform.TransformPosition(Local).Z;
		Tide = {};
		return true;
	}
	const FVector2f Point(Local.X, Local.Y);
	const TArray<FTriangle>* Candidates = Cells.Find(Cell(Point));
	if (!Candidates) return false;
	for (const FTriangle& T : *Candidates)
	{
		const FVector4f& A = Vertices[T.A];
		const FVector4f& B = Vertices[T.B];
		const FVector4f& C = Vertices[T.C];
		const FVector2f AB(B.X-A.X, B.Y-A.Y), AC(C.X-A.X, C.Y-A.Y), AP(Point.X-A.X, Point.Y-A.Y);
		const float Area = FVector2f::CrossProduct(AB, AC);
		if (FMath::IsNearlyZero(Area)) continue;
		const float U = FVector2f::CrossProduct(AP, AC) / Area;
		const float V = FVector2f::CrossProduct(AB, AP) / Area;
		if (U < -KINDA_SMALL_NUMBER || V < -KINDA_SMALL_NUMBER || U + V > 1.f + KINDA_SMALL_NUMBER) continue;
		Tide = {T.WavePeriod, A.W + U*(B.W-A.W) + V*(C.W-A.W)};
		if (Tide.Period > 0 && Tide.Distance < 130.f && Tide.Distance < WaterContact::WaveFront(Ground, Time, Tide.Period))
			continue;
		Local.Z = A.Z + U*(B.Z-A.Z) + V*(C.Z-A.Z);
		SurfaceZ = Transform.TransformPosition(Local).Z;
		return true;
	}
	return false;
}

void UForestWaterContactSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_DedicatedServer) return;
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		// Placed actors receive BeginPlay before World->HasBegunPlay() turns true.
		// Include them in the initial timer decision, even on maps without permanent water.
		if (auto* Basin=Cast<ARainBasin>(*It))
		{
			Basins.AddUnique(Basin);
			continue;
		}
		It->ForEachComponent<UDecalComponent>(false, [this](UDecalComponent* C)
		{
			const auto* Mat = C->GetDecalMaterial();
			if (!Mat || !Mat->GetMaterial()) return;
			const FName Name = Mat->GetMaterial()->GetFName();
			if (Name == TEXT("M_ForestGroundPuddle") || Name == TEXT("M_HollowGround") ||
				Name == TEXT("M_ShallowPuddle_WetEdge")) PuddleDecals.Add(C);
		});
		if (auto* Puddle = Cast<ATunaSweeperShallowPuddleActor>(*It))
		{
			Puddles.Add(Puddle);
			continue;
		}
		It->ForEachComponent<UStaticMeshComponent>(false, [this](UStaticMeshComponent* Component)
		{
			RegisterSurface(Component);
		});
	}
	if (auto* Weather=InWorld.GetSubsystem<UWeatherSubsystem>())
	{
		Weather->FindWater.BindUObject(this,&ThisClass::ResolveSurface);
		Weather->WaterLine.BindUObject(this,&ThisClass::WaterLine);
	}
	const FName Map(*UGameplayStatics::GetCurrentLevelName(&InWorld,true));
	if (const auto* Layout=LoadObject<URainBasinLayout>(nullptr,TEXT("/Game/Environment/Weather/DA_RainBasins.DA_RainBasins")))
	{
		UClass* Class=nullptr;
		for (const auto& Site:Layout->Sites)
		{
			if (Site.Level!=Map) continue;
			if (!Class) Class=LoadClass<ARainBasin>(nullptr,TEXT("/Game/Environment/Weather/BP_RainBasin.BP_RainBasin_C"));
			if (!Class) break;
			const FTransform Pose(Site.Bottom);
			if (auto* Basin=InWorld.SpawnActorDeferred<ARainBasin>(Class,Pose))
			{
				Basin->Radius=Site.Radius;
				Basin->Depth=Site.Depth;
				Basin->FinishSpawning(Pose);
				RegisterBasin(Basin);
			}
		}
	}
	if (Surfaces.Num() || Basins.Num()) StartSampling();
}

void UForestWaterContactSubsystem::RegisterBasin(ARainBasin* Basin)
{
	Basins.AddUnique(Basin);
	if (GetWorld()->HasBegunPlay()) StartSampling();
}

void UForestWaterContactSubsystem::StartSampling()
{
	if (Rings) return;
	UWorld& InWorld=*GetWorld();

	UMaterialInterface* WaterRing = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FX/ForestWater/M_PlayerWaterRing.M_PlayerWaterRing"));
	TrailMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FX/ForestWater/M_WetTrail.M_WetTrail"));
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!WaterRing || !TrailMaterial || !Plane) return;

	Rings = NewObject<UInstancedStaticMeshComponent>(this, TEXT("PlayerWaterRings"), RF_Transient);
	Rings->SetMobility(EComponentMobility::Movable);
	Rings->SetCanEverAffectNavigation(false);
	Rings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rings->SetGenerateOverlapEvents(false);
	Rings->SetCastShadow(false);
	Rings->SetReceivesDecals(false);
	Rings->SetTranslucentSortPriority(7);
	Rings->SetStaticMesh(Plane);
	Rings->SetMaterial(0, WaterRing);
	Rings->SetNumCustomDataFloats(2);
	Rings->RegisterComponentWithWorld(&InWorld);

	FTimerManagerTimerParameters Options;
	Options.bLoop = true;
	Options.bMaxOncePerFrame = true;
	InWorld.GetTimerManager().SetTimer(SampleTimer, this, &ThisClass::SamplePlayer, WaterContact::SampleSeconds, Options);
}

void UForestWaterContactSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(SampleTimer);
	if (IsValid(Rings)) Rings->DestroyComponent();
	Super::Deinitialize();
}

bool UForestWaterContactSubsystem::FindSurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ) const
{
	FTide Tide;
	return QuerySurface(Ground, MinimumDepth, OutSurfaceZ, Tide);
}

double UForestWaterContactSubsystem::TidalCameraLift(const FVector& CapsuleTop) const
{
	// The village seabed drops more than 12 m below the shore. The 4 m contact
	// window used by wheels and footsteps would let the camera fall through it.
	FTide Tide;
	double Z;
	return QuerySurface(CapsuleTop, 0., Z, Tide, TNumericLimits<double>::Max()) && Tide.Period > 0
		? Z - CapsuleTop.Z : 0.;
}

bool UForestWaterContactSubsystem::QuerySurface(const FVector& Ground, double MinimumDepth, double& OutSurfaceZ,
	FTide& Tide, double MaximumDepth) const
{
	const double Time = GetWorld()->GetTimeSeconds();
	for (const FSurface& Entry : Surfaces)
	{
		const UStaticMeshComponent* Surface = Entry.Mesh.Get();
		if (!Surface || !Surface->IsRegistered() || !Surface->GetStaticMesh() || !Surface->IsVisible() ||
			Surface->bHiddenInGame || Surface->GetOwner()->IsHidden() || !Surface->Bounds.GetBox().IsInsideOrOnXY(Ground)) continue;
		double Z;
		if (!Entry.Sample(Ground, Time, Z, Tide)) continue;
		const double Depth = Z - Ground.Z;
		if (Depth < MinimumDepth || Depth > MaximumDepth) continue;
		OutSurfaceZ = Z;
		return true;
	}
	return false;
}

bool UForestWaterContactSubsystem::FindPuddle(const FVector& Ground, double& OutSurfaceZ) const
{
	bool bFound=false;
	for (const auto& Weak : Puddles)
	{
		const auto* Puddle = Weak.Get();
		if (!Puddle || !Puddle->IsWaterSurfaceActive() || !Puddle->ContainsGroundPoint(Ground)) continue;
		const double Z = Puddle->GetActorLocation().Z;
		if (!bFound || Z > OutSurfaceZ) OutSurfaceZ = Z;
		bFound = true;
	}
	return bFound;
}

ARainBasin* UForestWaterContactSubsystem::BasinAt(const FVector& Ground,double& OutZ) const
{
	ARainBasin* Best=nullptr;
	for (const auto& Weak:Basins)
	{
		auto* Basin=Weak.Get();
		double Z;
		if (Basin && Basin->Sample(Ground,Z) && (!Best || Z>OutZ)) { Best=Basin; OutZ=Z; }
	}
	return Best;
}

bool UForestWaterContactSubsystem::WaterLine(const FVector& At, double& Z) const
{
	// The atlas projects 800 cm on either side of the focus. The shallow contact depth
	// window is inappropriate here, notably when the player climbs onto a high bridge.
	bool Found=false;
	const double Time=GetWorld()->GetTimeSeconds();
	auto Higher=[&](double H) {return FMath::Abs(H-At.Z)<=800. && (!Found || H>Z);};
	for (const FSurface& Entry:Surfaces)
	{
		const auto* C=Entry.Mesh.Get();
		if (!C || !C->IsRegistered() || !C->GetStaticMesh() || !C->IsVisible() ||
			C->bHiddenInGame || C->GetOwner()->IsHidden() || !C->Bounds.GetBox().IsInsideOrOnXY(At)) continue;
		double H;
		FTide Tide;
		const FVector Column(At.X,At.Y,C->Bounds.Origin.Z);
		if (Entry.Sample(Column,Time,H,Tide) && Higher(H))
		{
			Z=H;
			Found=true;
		}
	}
	for (const auto& Weak : Puddles)
	{
		const auto* Pool=Weak.Get();
		if (!Pool || !Pool->IsWaterSurfaceActive()) continue;
		const double H=Pool->GetActorLocation().Z;
		if (Higher(H) && Pool->ContainsGroundPoint(FVector(At.X,At.Y,H)))
		{
			Z=H;
			Found=true;
		}
	}
	for (const auto& Weak : Basins)
	{
		const auto* Basin=Weak.Get();
		if (!Basin || !Basin->IsActive()) continue;
		const FVector Base=Basin->GetActorLocation();
		if (FMath::Abs(Base.X-At.X)>Basin->Radius.X || FMath::Abs(Base.Y-At.Y)>Basin->Radius.Y) continue;
		double H;
		if (Basin->Sample(FVector(At.X,At.Y,Base.Z),H) && Higher(H))
		{
			Z=H;
			Found=true;
		}
	}
	return Found;
}

bool UForestWaterContactSubsystem::ResolveSurface(const FVector& Ground,double& OutZ) const
{
	if (FindSurface(Ground,.1,OutZ)) return true;
	const bool bExisting=FindPuddle(Ground,OutZ);
	double Z;
	if (BasinAt(Ground,Z) && (!bExisting || Z>OutZ+.1)) { OutZ=Z; return true; }
	return bExisting;
}

bool UForestWaterContactSubsystem::HandleWaterStep(const FVector& Ground, USoundBase*& OutSound)
{
	double Z, Old;
	OutSound=nullptr;
	if (FindSurface(Ground,.1,Old)) return true;
	auto* Basin=BasinAt(Ground,Z);
	if (!Basin || (FindPuddle(Ground,Old) && Old+.1>=Z)) return false;
	if (Rings)
	{
		const float Radius=UWeatherSubsystem::FitRing(42.f,[&](FVector Offset)
		{
			return Basin->Sample(Ground+Offset,Old);
		});
		if (Radius>0) Ripple(FVector(Ground.X,Ground.Y,Z+.6),FTide{},GetWorld()->GetTimeSeconds(),Radius,.8f);
	}
	OutSound=Basin->Footstep;
	return true;
}

void UForestWaterContactSubsystem::SamplePlayer()
{
	using namespace WaterContact;
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now - LastRippleTime >= RingSeconds && Rings->GetInstanceCount() > 0)
	{
		Rings->ClearInstances();
		NextRing = 0;
	}

	if (!Basins.IsEmpty())
	{
		auto* Weather=World->GetSubsystem<UWeatherSubsystem>();
		auto* Rig=Weather?Weather->GetWeatherRig():nullptr;
		Basins.RemoveAll([](const auto& Weak){return !Weak.IsValid();});
		for (auto Weak:Basins) Weak->UpdateLevel(Rig?Rig->GetFill():0.f,*this);
	}

	ATunaSweeperTopDownCharacter* Player = Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
	if (LastPlayer.Get() != Player || !Player || Player->IsDead())
	{
		LastPlayer = Player;
		bInBasin = bInWater = bHadFloor = false;
		WetUntil = 0;
		if (!Player || Player->IsDead()) return;
	}
	const UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
	if (!Movement || !Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor())
	{
		bHadFloor = false;
		return;
	}

	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	SampleFloor(Movement->CurrentFloor.HitResult, Capsule->GetComponentLocation().Z + Capsule->GetScaledCapsuleHalfHeight(),
		Player->IsSprinting(), Player->IsRolling(), Now);
}

void UForestWaterContactSubsystem::SampleFloor(const FHitResult& Floor, double CapsuleTopZ, bool bSprinting, bool bRolling, double Now)
{
	using namespace WaterContact;
	const FVector Ground = Floor.ImpactPoint;
	const FVector Delta = Ground - LastGround;
	const double Distance = Delta.Size2D();
	if (Distance > 250.0)
	{
		// Do not carry a bank transition across a teleport or a vehicle ride.
		bInBasin = bInWater = false;
		WetUntil = 0;
		bHadFloor = false;
	}

	double RainZ=0, Existing=0;
	const bool bRain=BasinAt(Ground,RainZ) && !FindSurface(Ground,.1,Existing) &&
		(!FindPuddle(Ground,Existing) || RainZ>Existing+.1);
	if (bRain)
	{
		// The character's footfall is the sole emitter for rain basins.
		LastGround=Ground;
		LastSurfaceZ=RainZ;
		bInWater=bInBasin=bHadFloor=true;
		bOnShore=false;
		WetUntil=0;
		return;
	}
	const bool bContinuous = bHadFloor;
	const bool bLeftRain=bInBasin;
	bInBasin=false;
	LastGround = Ground;
	bHadFloor = true;
	if (!bLeftRain && bContinuous && Distance < 0.5 && FMath::Abs(Delta.Z) < 0.5 && !bOnShore && bInWater && Now - LastRippleTime < 1.6) return;

	// The landscape clips the water meshes. Reuse the movement floor hit to distinguish
	// submerged ground from dry banks and stepping stones without a second trace.
	// Swash runs over a thin sheet of wet sand. Keep the usual 3 cm entry threshold elsewhere.
	FTide Tide;
	double Z;
	if (QuerySurface(Ground, 0.5, Z, Tide, TNumericLimits<double>::Max()) &&
		(Tide.Period > 0 || bInWater || Z - Ground.Z >= 3.0))
	{
		if (Z >= CapsuleTopZ)
		{
			// Losing contact below the surface is not a transition onto dry sand.
			if (Rings->GetInstanceCount() > 0)
			{
				Rings->ClearInstances();
				NextRing = 0;
			}
			bInWater = bOnShore = false;
			WetUntil = DistanceSinceMark = 0;
			return;
		}
		bOnShore = Tide.Period > 0;
		LastSurfaceZ = Z;
		const FVector OnWater(Ground.X, Ground.Y, LastSurfaceZ + 0.7);
		WetUntil = 0;
		if (!bInWater || !bContinuous)
		{
			Ripple(OnWater, Tide, Now, 97, 1.0f);
			DistanceSinceMark = 0;
		}
		else
		{
			DistanceSinceMark += Distance;
			if (DistanceSinceMark >= 63.0 && Now - LastRippleTime >= 0.16)
			{
				Ripple(OnWater, Tide, Now, bSprinting ? 91 : 77, 0.84f);
				DistanceSinceMark = 0;
			}
			else if (Now - LastRippleTime >= 1.6)
			{
				Ripple(OnWater, Tide, Now, 55, 0.42f);
			}
		}
		bInWater = true;
		return;
	}

	if (bInWater)
	{
		bInWater = false;
		WetUntil = Now + WetSeconds;
		WetSteps = 0;
		DistanceSinceMark = 0;
	}
	if (Now >= WetUntil || WetSteps >= MaxSteps || !bContinuous || Distance < 0.5 || bRolling) return;
	DistanceSinceMark += Distance;
	if ((!bOnShore && Ground.Z < LastSurfaceZ) || DistanceSinceMark < (WetSteps == 0 ? 19.0 : 64.0)) return;
	const float Wetness = FMath::Min(float((WetUntil - Now) / WetSeconds), 1.0f - float(WetSteps) / MaxSteps);
	WetStep(Ground, Floor.ImpactNormal, Delta, Wetness);
	++WetSteps;
	DistanceSinceMark = 0;
}

void UForestWaterContactSubsystem::Ripple(const FVector& Position, const FTide& Tide, double Time, float Radius, float Strength)
{
	using namespace WaterContact;
	// Limit the growing ring to the water left as the wash retreats. Sample the
	// shader's expanding front at three ages, only at birth near a moving edge.
	if (Tide.Period > 0 && Tide.Distance < 240.f)
	{
		auto Limit = [&](double Seconds, double Fraction)
		{
			return float((Tide.Distance - WaveFront(Position, Time + Seconds, Tide.Period)) / Fraction);
		};
		Radius = FMath::Min(Radius, FMath::Min3(Limit(.22,.40), Limit(.51,.65), Limit(.84,.86)));
		if (Radius < 18.f) return;
		Strength *= FMath::SmoothStep(12.f, 42.f, Radius);
	}
	// The shader reads the birth time and amplitude per quad, so no CPU animation is needed.
	const float Scale = Radius / 50.0f;
	const FTransform Pose(FRotator(0, NextRing * 137.5, 0), Position, FVector(Scale, Scale, 1));
	if (NextRing == Rings->GetInstanceCount()) Rings->AddInstance(Pose, true);
	else Rings->UpdateInstanceTransform(NextRing, Pose, true, false, true);
	Rings->SetCustomDataValue(NextRing, 0, float(Time), false);
	// A pale sheet of water over sand needs more contrast than a deep river.
	Rings->SetCustomDataValue(NextRing, 1, Strength * (bOnShore ? 1.85f : 1.f), true);
	NextRing = (NextRing + 1) % MaxRings;
	LastRippleTime = Time;
}

void UForestWaterContactSubsystem::WetStep(const FVector& Ground, const FVector& Normal, const FVector& Travel, float Wetness)
{
	const FVector Direction = FVector::VectorPlaneProject(Travel, Normal).GetSafeNormal();
	const double Side = WetSteps % 2 == 0 ? -1.0 : 1.0;
	const FVector Contact = Ground + FVector::CrossProduct(Normal, Direction) * (Side * 10.0);
	const FRotator Facing = FRotationMatrix::MakeFromXZ(-Normal, Direction.RotateAngleAxis(Side * 6.0, Normal)).Rotator();
	UDecalComponent* Mark = UGameplayStatics::SpawnDecalAtLocation(GetWorld(), TrailMaterial,
		FVector(9, 16, 24) * (0.72 + 0.28 * Wetness), Contact, Facing);
	if (!Mark) return;
	Mark->SetFadeScreenSize(0.0005f);
	// M_WetTrail uses R for foot side, G for the sand-to-soil finish and A for wetness.
	Mark->SetDecalColor(FLinearColor(Side > 0 ? 1.f : 0.f, bOnShore ? 0.f : 1.f, 1.f, 0.18f + Wetness * 0.82f));
	Mark->SetFadeOut(1.8f, 2.4f, false);
	Mark->SetLifeSpan(4.2f);
}
