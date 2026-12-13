#include "WeatherExposure.h"
#include "WeatherRig.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, EnvironmentWeather)

namespace
{
    FIntPoint CellAt(FVector P) { return {FMath::FloorToInt32(P.X/500.), FMath::FloorToInt32(P.Y/500.)}; }

    // Intersect an oriented box in its local frame. A sloped roof keeps its actual pitch.
    bool Clip(FVector A, FVector D, FVector Extent, double& Near, double& Far)
    {
        for (int32 Axis=0; Axis<3; ++Axis)
        {
            if (FMath::Abs(D[Axis]) < 1.e-8)
            {
                if (FMath::Abs(A[Axis]) > Extent[Axis]) return false;
                continue;
            }
            double T0=(-Extent[Axis]-A[Axis])/D[Axis], T1=(Extent[Axis]-A[Axis])/D[Axis];
            if (T0>T1) Swap(T0,T1);
            Near=FMath::Max(Near,T0);
            Far=FMath::Min(Far,T1);
            if (Near>Far) return false;
        }
        return true;
    }

    FWeatherCover MakeRoof(const FTransform& T, const FBox& Box)
    {
        return FWeatherCover(FTransform(T.GetRotation(),T.TransformPosition(Box.GetCenter())),Box.GetExtent()*T.GetScale3D().GetAbs());
    }
}

FWeatherCover::FWeatherCover(const FTransform& Transform,FVector HalfSize)
    : Pose(Transform), Extent(HalfSize.ComponentMax(FVector(1))) {}

double FWeatherCover::TopAt(FVector Point) const
{
    double Near=-1.e9, Far=1.e9;
    return Clip(Pose.InverseTransformPosition(Point),Pose.InverseTransformVector(FVector::UpVector),Extent,Near,Far)
        ? Point.Z+Far : -1.e9;
}

bool FWeatherCover::Intersects(FVector Start,FVector End) const
{
    double Near=0, Far=1;
    return Clip(Pose.InverseTransformPosition(Start),Pose.InverseTransformVector(End-Start),Extent,Near,Far);
}

AWeatherShelter::AWeatherShelter()
{
    Roof=CreateDefaultSubobject<UBoxComponent>(TEXT("WeatherRoof"));
    SetRootComponent(Roof);
    Roof->SetBoxExtent(FVector(250,250,5));
    Roof->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Roof->SetGenerateOverlapEvents(false);
    Roof->SetCanEverAffectNavigation(false);
}
void AWeatherShelter::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>())
        Weather->RegisterRoof(Roof,FBox(-Roof->GetUnscaledBoxExtent(),Roof->GetUnscaledBoxExtent()));
}
void AWeatherShelter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>()) Weather->UnregisterRoof(Roof);
    Super::EndPlay(Reason);
}

void UWeatherSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (World.GetNetMode()==NM_DedicatedServer) return;
    for (TActorIterator<AActor> It(&World);It;++It)
    {
        if (It->ActorHasTag(TEXT("WeatherPass"))) continue;
        It->ForEachComponent<UStaticMeshComponent>(false,[this](UStaticMeshComponent* C)
        {
            const UStaticMesh* Mesh=C->GetStaticMesh();
            if (!Mesh || C->ComponentHasTag(TEXT("WeatherPass"))) return;
            const FSoftObjectPath Path(Mesh);
            if (!C->bReceivesDecals && GroundMeshes.Contains(Path) &&
                !C->ComponentHasTag(TEXT("WeatherNoSnow")) && !C->GetOwner()->ActorHasTag(TEXT("WeatherNoSnow")))
                GroundReceivers.Add(C);

            const FWeatherDeck* Deck=Decks.FindByPredicate([&Path](const FWeatherDeck& D){ return D.Mesh==Path; });
            const FString Name=Mesh->GetName();
            if (!Deck && !C->ComponentHasTag(TEXT("WeatherRoof")) && !C->GetOwner()->ActorHasTag(TEXT("WeatherRoof")) &&
                !Name.Contains(TEXT("Roof")) && !Name.Contains(TEXT("Awning")) && !Name.Contains(TEXT("BridgeDeck"))) return;
            FBox Bounds=Mesh->GetBoundingBox();
            if (Deck) Bounds.Max.Z=FMath::Clamp(double(Deck->TopZ),Bounds.Min.Z,Bounds.Max.Z);
            if (auto* ISM=Cast<UInstancedStaticMeshComponent>(C))
            {
                for (int32 i=0;i<ISM->GetInstanceCount();++i)
                {
                    FTransform T;
                    if (ISM->GetInstanceTransform(i,T,true)) AddStaticRoof(T,Bounds);
                }
            }
            else if (C->Mobility==EComponentMobility::Static) AddStaticRoof(C->GetComponentTransform(),Bounds);
            else RegisterRoof(C,Bounds);
        });
    }
    RefreshMovingCovers();
}

void UWeatherSubsystem::SetGroundActive(bool Active)
{
    if (Active==bGroundActive) return;
    bGroundActive=Active;
    for (auto Weak:GroundReceivers)
        if (auto* C=Weak.Get()) C->SetReceivesDecals(Active);
}

bool UWeatherSubsystem::HasGroundOverlayAt(FVector Point) const
{
    if (!bGroundActive) return false;
    for (auto Weak:GroundReceivers)
        if (auto* C=Weak.Get(); C && C->IsVisible() && C->Bounds.GetBox().ExpandBy(FVector(0,0,4)).IsInsideOrOn(Point))
            return true;
    return false;
}

void UWeatherSubsystem::AddStaticRoof(const FTransform& T,const FBox& Bounds)
{
    const FBox Area=Bounds.TransformBy(T);
    FIntPoint Min=CellAt(Area.Min), Max=CellAt(Area.Max);
    for(int32 X=Min.X;X<=Max.X;++X)
        for(int32 Y=Min.Y;Y<=Max.Y;++Y) Static.FindOrAdd(FIntPoint(X,Y)).Add(MakeRoof(T,Bounds));
}

void UWeatherSubsystem::RegisterRoof(UPrimitiveComponent* C,FBox Box)
{
    UnregisterRoof(C);
    Moving.Add(FMoving{C,Box});
    RefreshMovingCovers();
}

void UWeatherSubsystem::UnregisterRoof(UPrimitiveComponent* C)
{
    Moving.RemoveAll([C](const FMoving& R){return R.Component.Get()==C;});
    RefreshMovingCovers();
}

void UWeatherSubsystem::RefreshMovingCovers()
{
    int32 Index=0;
    bool Changed=false;
    for (const FMoving& Entry:Moving)
    {
        auto* C=Entry.Component.Get();
        if (!C || !C->IsRegistered()) continue;
        const auto* Shelter=Cast<AWeatherShelter>(C->GetOwner());
        if (Shelter && !Shelter->bClosed) continue;
        const auto* Box=Cast<UBoxComponent>(C);
        const FBox Bounds=Box?FBox(-Box->GetUnscaledBoxExtent(),Box->GetUnscaledBoxExtent()):Entry.Box;
        const FWeatherCover Cover=MakeRoof(C->GetComponentTransform(),Bounds);
        if (Index>=Live.Num()) { Live.Add(Cover); Changed=true; }
        else if (!Live[Index].Pose.Equals(Cover.Pose) || !Live[Index].Extent.Equals(Cover.Extent))
        {
            Live[Index]=Cover;
            Changed=true;
        }
        ++Index;
    }
    if (Changed || Index!=Live.Num()) ++Revision;
    Live.RemoveAt(Index,Live.Num()-Index,EAllowShrinking::No);
}

double UWeatherSubsystem::RoofHeight(FVector P) const
{
    double H=-1.e9;
    if (const auto* Tile=Static.Find(CellAt(P)))
        for (const auto& R:*Tile) H=FMath::Max(H,R.TopAt(P));
    for (const auto& R:Live) H=FMath::Max(H,R.TopAt(P));
    return H;
}
float UWeatherSubsystem::GetExposureAt(FVector P) const { return RoofHeight(P)>P.Z+2. ? 0.f : 1.f; }
AWeatherRig* UWeatherSubsystem::GetWeatherRig() const { return Rig.Get(); }

float UWeatherSubsystem::FitRing(float Radius,TFunctionRef<bool(FVector)> IsWater)
{
    // The farthest points of an octagon plus a conservative margin at diagonal banks.
    const FVector Directions[]={{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},
        {.7071,.7071,0},{-.7071,.7071,0},{.7071,-.7071,0},{-.7071,-.7071,0}};
    for (; Radius>=.5f; Radius*=.5f)
    {
        bool Inside=true;
        for (FVector Direction:Directions)
            if (!IsWater(Direction*(Radius*1.083f))) { Inside=false; break; }
        if (Inside) return Radius;
    }
    return 0;
}

bool UWeatherSubsystem::Blocked(FVector A,FVector B) const
{
    if (!GetExposureAt(B) || !GetExposureAt(A)) return true;
    const auto Min=CellAt(A.ComponentMin(B)), Max=CellAt(A.ComponentMax(B));
    for(int32 X=Min.X;X<=Max.X;++X)
        for(int32 Y=Min.Y;Y<=Max.Y;++Y)
            if (const auto* Tile=Static.Find(FIntPoint(X,Y)))
                for(const auto& R:*Tile) if(R.Intersects(A,B)) return true;
    for (const auto& R:Live) if (R.Intersects(A,B)) return true;
    return false;
}
