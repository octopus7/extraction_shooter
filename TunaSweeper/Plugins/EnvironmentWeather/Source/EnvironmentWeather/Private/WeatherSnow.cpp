#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "Components/DecalComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

void AWeatherRig::ApplySnowMask(UMaterialInstanceDynamic* Material) const
{
    if (!Material || !SnowMap) return;
    const FVector Center=SnowGround->GetComponentLocation();
    Material->SetScalarParameterValue(TEXT("SnowDepth"),Blend.SnowDepth);
    Material->SetTextureParameterValue(TEXT("Heights"),SnowMap);
    Material->SetVectorParameterValue(TEXT("AtlasOrigin"),FLinearColor(Center.X,Center.Y,Center.Z,1));
}

void AWeatherRig::UpdateSnow(const FVector& Focus,float Dt)
{
    if (Blend.SnowDepth<=0 || !SnowMaterial)
    {
        if (SnowGround->IsVisible()) SnowGround->SetVisibility(false);
        return;
    }

    // World-space atlas. Each texel stores two independent elevations in cm relative
    // to the projection origin, leaving a dry floor under a snowy roof or bridge.
    constexpr int32 Size=192;
    constexpr double Step=16.;
    if (!SnowMID)
    {
        SnowMID=UMaterialInstanceDynamic::Create(SnowMaterial,this);
        SnowGround->SetDecalMaterial(SnowMID);
        SnowMap=UTexture2D::CreateTransient(Size,Size,PF_FloatRGBA);
        SnowMap->SRGB=false;
        SnowMap->Filter=TF_Nearest;
        SnowMap->NeverStream=true;
        SnowMap->UpdateResource();
    }
    SnowMID->SetScalarParameterValue(TEXT("SnowDepth"),Blend.SnowDepth);
    SnowMaskTimer-=Dt;
    const bool Flooding=Blend.Fill>0;
    if (SnowGround->IsVisible() && SnowRevision==Weather->CoverRevision() &&
        bSnowWater==Flooding && SnowMaskTimer>0 &&
        FVector::DistSquared(Focus,SnowGround->GetComponentLocation())<280.*280.) return;

    SnowRevision=Weather->CoverRevision();
    bSnowWater=Flooding;
    SnowMaskTimer=Flooding?.28f:2.f;
    const FVector Center(FMath::GridSnap(Focus.X,Step),FMath::GridSnap(Focus.Y,Step),FMath::RoundToDouble(Focus.Z));
    FFloat16Color* Data=new FFloat16Color[Size*Size];
    for (int32 Y=0;Y<Size;++Y)
        for (int32 X=0;X<Size;++X)
        {
            const FVector P=Center+FVector((X+.5-Size/2)*Step,(Y+.5-Size/2)*Step,0);
            const double Roof=Weather->RoofHeight(P);
            double Height=0;
            const bool Wet=Weather->WaterLine.IsBound() && Weather->WaterLine.Execute(P,Height);
            Data[Y*Size+X]=FFloat16Color(FLinearColor(
                FMath::Clamp(Roof-Center.Z,-2048.,2048.),
                Wet?FMath::Clamp(Height-Center.Z,-2048.,2048.):-2048.,0,1));
        }
    SnowMap->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,Size,Size),
        Size*sizeof(FFloat16Color),sizeof(FFloat16Color),reinterpret_cast<uint8*>(Data),
        [](uint8* Bytes,const FUpdateTextureRegion2D* Region)
        { delete[] reinterpret_cast<FFloat16Color*>(Bytes); delete Region; });
    SnowGround->SetWorldLocation(Center);
    ApplySnowMask(SnowMID);
    SnowGround->SetVisibility(true);
}
