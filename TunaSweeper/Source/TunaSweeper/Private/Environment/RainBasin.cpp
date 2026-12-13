#include "Environment/RainBasin.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "WeatherExposure.h"
#include "Environment/TunaSweeperShallowPuddleActor.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace RainPool { constexpr int32 Side=48; }

ARainBasin::ARainBasin()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("LowPoint")));
    Sheet=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RainWater"));
    Sheet->SetupAttachment(RootComponent);
    Sheet->SetAbsolute(false,true,true);
    Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sheet->SetGenerateOverlapEvents(false);
    Sheet->SetCanEverAffectNavigation(false);
    Sheet->SetCastShadow(false);
    Sheet->SetReceivesDecals(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    Sheet->SetStaticMesh(Plane.Object);
}

void ARainBasin::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Water=GetWorld()->GetSubsystem<UForestWaterContactSubsystem>()) Water->RegisterBasin(this);
}

void ARainBasin::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Radius=Radius.ComponentMax(FVector2D(10,10));
    Depth=FMath::Clamp(Depth,1.f,10.f);
    Sheet->SetWorldScale3D(FVector(Radius.X/50.,Radius.Y/50.,1));
    Sheet->SetMaterial(0,WaterMaterial);
    Sheet->SetVisibility(false);
}

// Keep the contour in sync with M_RainBasin and the ground material masks.
double ARainBasin::Edge(double X,double Y)
{
    const double A=FMath::Atan2(Y,X);
    return .91+.057*FMath::Sin(3*A)+.031*FMath::Cos(7*A);
}

void ARainBasin::RefreshMask(UForestWaterContactSubsystem& Water, float Elapsed)
{
    using namespace RainPool;
    const FVector Base=GetActorLocation();
    const auto* Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>();
    const bool First=LocalFill.IsEmpty();
    const bool Survey=First || (Weather && Weather->CoverRevision()!=MaskRevision);
    if (!Survey && !bAdjusting) return;
    MaskRevision=Weather?Weather->CoverRevision():0;
    if (First)
    {
        LocalFill.SetNumZeroed(Side*Side);
        Cells.Init(FColor::Black,Side*Side);
        OpenCells.Init(false,Side*Side);
    }

    bAdjusting=false;
    bool Changed=First;
    for(int32 Y=0;Y<Side;++Y)
        for(int32 X=0;X<Side;++X)
        {
            const int32 I=Y*Side+X;
            const double U=(X+.5)*2/Side-1, V=(Y+.5)*2/Side-1;
            float& Limit=LocalFill[I];
            if (Survey)
            {
                const FVector P=Base+FVector(U*Radius.X,V*Radius.Y,0);
                double Z;
                const bool Open=(!Weather || Weather->GetExposureAt(P)>0) &&
                    !Water.FindSurface(P-FVector(0,0,.1),0,Z);
                if (First) Limit=Open?1.f:0.f;
                else if (OpenCells[I] && !Open) Limit=FMath::Min(Limit,Fraction);
                OpenCells[I]=Open;
            }
            // The global plane stays level. Its wetted area recedes under closing awnings.
            const float Target=OpenCells[I]?1.f:0.f;
            if (Limit!=Target)
            {
                Limit=FMath::FInterpConstantTo(Limit,Target,Elapsed,OpenCells[I]?.17f:.055f);
                bAdjusting|=Limit!=Target;
            }
            const bool Visible=Limit>=1 || (Limit*Depth>.18f && U*U+V*V<=Limit*FMath::Square(Edge(U,V)));
            const FColor Pixel=Visible?FColor::White:FColor::Black;
            Changed|=Pixel!=Cells[I];
            Cells[I]=Pixel;
        }
    if (!Changed) return;
    if (!Mask) Mask=UTexture2D::CreateTransient(Side,Side,PF_B8G8R8A8);
    Mask->Filter=TF_Nearest;
    Mask->NeverStream=true;
    auto& Mip=Mask->GetPlatformData()->Mips[0];
    void* Data=Mip.BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(Data,Cells.GetData(),Cells.Num()*sizeof(FColor));
    Mip.BulkData.Unlock();
    Mask->UpdateResource();
}

void ARainBasin::Initialize(UForestWaterContactSubsystem& Water)
{
    Surface=UMaterialInstanceDynamic::Create(WaterMaterial,this);
    Sheet->SetMaterial(0,Surface);
    const FVector Base=GetActorLocation();
    // Only inspect water overlays indexed once at world start, never the whole level per basin.
    for (const auto& Weak:Water.PuddleDecals)
    {
        auto* C=Weak.Get();
        if (!C || FVector::Dist2D(Base,C->GetComponentLocation())>Radius.GetMax()+C->Bounds.SphereRadius) continue;
        auto* MID=Cast<UMaterialInstanceDynamic>(C->GetDecalMaterial());
        if (!MID) MID=C->CreateDynamicMaterialInstance();
        if (MID) Overlays.AddUnique(MID);
    }
    for (const auto& Weak:Water.Puddles)
    {
        auto* Puddle=Weak.Get();
        if (!Puddle || FVector::Dist2D(Base,Puddle->GetActorLocation())>Radius.GetMax()+Puddle->GetSurface()->Bounds.SphereRadius) continue;
        if (auto* MID=Cast<UMaterialInstanceDynamic>(Puddle->GetSurface()->GetMaterial(0))) Overlays.AddUnique(MID);
    }
}

void ARainBasin::Apply(UMaterialInstanceDynamic* MID,bool Show) const
{
    const FVector P=GetActorLocation();
    const double Scale=FMath::Sqrt(FMath::Max(.001f,Fraction));
    MID->SetVectorParameterValue(TEXT("FloodCenter"),FLinearColor(P.X,P.Y,WaterZ,1));
    MID->SetVectorParameterValue(TEXT("FloodShape"),FLinearColor(Radius.X,Radius.Y,Show?Scale:0.,1));
    MID->SetTextureParameterValue(TEXT("FloodMask"),Mask);
}

void ARainBasin::UpdateLevel(float Fill,UForestWaterContactSubsystem& Water)
{
    if (!WaterMaterial) return;
    const float New=Fill*Depth>(Fraction>0?.18f:.32f)?FMath::Min(Fill,1.f):0.f;
    if (New>0)
    {
        if (!Surface) Initialize(Water);
        const double Now=GetWorld()->GetTimeSeconds();
        RefreshMask(Water,FMath::Clamp(float(Now-LastSample),0.f,.25f));
        LastSample=Now;
    }
    else if (Fraction>0) LocalFill.Reset();
    if (FMath::IsNearlyEqual(Fraction,New)) return;
    Fraction=New;
    WaterZ=GetActorLocation().Z+Fraction*Depth;
    Sheet->SetWorldLocation(FVector(GetActorLocation().X,GetActorLocation().Y,WaterZ));
    Sheet->SetVisibility(Fraction>0);
    Apply(Surface,Fraction>0);
    for (UMaterialInstanceDynamic* MID:Overlays) Apply(MID,Fraction>0);
}

bool ARainBasin::Sample(const FVector& Ground,double& Height) const
{
    using namespace RainPool;
    // A depression can extend below the plane's authored origin. The decal shader
    // uses the same 10 cm band to keep a lower floor out of this surface.
    if (!IsActive() || WaterZ-Ground.Z<.1 || WaterZ-Ground.Z>10.) return false;
    const FVector Delta=Ground-GetActorLocation();
    const double X=Delta.X/Radius.X,Y=Delta.Y/Radius.Y;
    if (X*X+Y*Y>Fraction*FMath::Square(Edge(X,Y))) return false;
    const int32 I=FMath::FloorToInt((X+1)*Side*.5),J=FMath::FloorToInt((Y+1)*Side*.5);
    if (!Cells.IsValidIndex(J*Side+I) || !Cells[J*Side+I].R) return false;
    Height=WaterZ;
    return true;
}

void ARainBasin::EndPlay(const EEndPlayReason::Type Reason)
{
    for (UMaterialInstanceDynamic* MID:Overlays) if(IsValid(MID)) Apply(MID,false);
    Super::EndPlay(Reason);
}
