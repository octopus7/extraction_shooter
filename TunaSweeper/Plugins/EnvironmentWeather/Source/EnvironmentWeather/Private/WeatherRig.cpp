#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void FWeatherBlend::Set(FWeatherSample State,float Seconds)
{
    Start=Current;
    Target={FMath::Clamp(State.Cloud,0.f,1.f),FMath::Clamp(State.Rain,0.f,1.f),
            FMath::Clamp(State.Storm,0.f,1.f),FMath::Clamp(State.Wind,0.f,1.f),
            FMath::Clamp(State.Snow,0.f,1.f),FMath::Clamp(State.AccumulationRate,0.f,1.f)};
    Duration=FMath::Max(0.f,Seconds);
    Elapsed=0;
    if (Duration==0) Current=Target;
}

void FWeatherBlend::Advance(float Seconds)
{
    if (Seconds<=0) return;
    if (Elapsed<Duration)
    {
        Elapsed=FMath::Min(Elapsed+Seconds,Duration);
        const float T=FMath::SmoothStep(0.f,Duration,Elapsed);
        Current={FMath::Lerp(Start.Cloud,Target.Cloud,T),FMath::Lerp(Start.Rain,Target.Rain,T),
                 FMath::Lerp(Start.Storm,Target.Storm,T),FMath::Lerp(Start.Wind,Target.Wind,T),
                 FMath::Lerp(Start.Snow,Target.Snow,T),FMath::Lerp(Start.AccumulationRate,Target.AccumulationRate,T)};
    }
    const float Fresh=Current.Snow*Current.AccumulationRate*(1-Current.Rain)*Seconds;
    const float Thaw=FMath::Min(SnowDepth,Seconds*(.14f*Current.Rain+.012f*(1-Current.Snow)));
    SnowDepth=FMath::Clamp(SnowDepth+Fresh-Thaw,0.f,1.f);
    // New powder continues to fill tracks even when the underlying layer is saturated.
    Deposited+=Fresh;
    Wetness=FMath::Clamp(Wetness+Thaw*3.7f+Seconds*(.40f*Current.Rain-.035f*(1-Current.Rain)),0.f,1.f);
    Fill=FMath::Clamp(Fill+Seconds*(.17f*Current.Rain*Wetness-.055f*(1-Current.Rain)),0.f,1.f);
}

AWeatherRig::AWeatherRig()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Weather")));
    Lines=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StormGeometry"));
    Lines->SetupAttachment(RootComponent);
    Lines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Lines->SetCanEverAffectNavigation(false);
    Lines->SetCastShadow(false);
    Lines->SetVisibleInRayTracing(false);
    Lines->SetTranslucentSortPriority(11);
    StrikeLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("Lightning"));
    StrikeLight->SetupAttachment(RootComponent);
    StrikeLight->SetCastShadows(false);
    StrikeLight->SetLightColor(FLinearColor(.5f,.74f,1));
    StrikeLight->SetIntensity(0);
    StrikeLight->SetAttenuationRadius(1200);
    StrikeLight->SetVisibility(false);
    WetGround=CreateDefaultSubobject<UDecalComponent>(TEXT("RainWetness"));
    WetGround->SetupAttachment(RootComponent);
    WetGround->SetVisibility(false);
    WetGround->SetRelativeRotation(FRotator(-90,0,0));
    WetGround->DecalSize=FVector(720,1500,1500);
    WetGround->SetFadeScreenSize(0.f);
    SnowGround=CreateDefaultSubobject<UDecalComponent>(TEXT("SnowCover"));
    SnowGround->SetupAttachment(RootComponent);
    SnowGround->SetVisibility(false);
    SnowGround->SetRelativeRotation(FRotator(-90,0,0));
    SnowGround->DecalSize=FVector(800,1490,1490);
    SnowGround->SetFadeScreenSize(0.f);
    SnowGround->SetSortOrder(16);
    RainAudio=CreateDefaultSubobject<UAudioComponent>(TEXT("Rain"));
    WindAudio=CreateDefaultSubobject<UAudioComponent>(TEXT("Wind"));
    for (auto* Audio:{RainAudio.Get(),WindAudio.Get()})
    {
        Audio->SetupAttachment(RootComponent);
        Audio->bAutoActivate=false;
        Audio->bAllowSpatialization=false;
    }
}

void AWeatherRig::BeginPlay()
{
    Super::BeginPlay();
    Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if (!Weather || Weather->Rig.IsValid() || GetNetMode()==NM_DedicatedServer)
    {
        SetActorTickEnabled(false);
        return;
    }
    Weather->Rig=this;
    SetWeather(Preset,0);
    Lines->SetMaterial(0,RainMaterial);
    RainAudio->SetSound(RainLoop);
    WindAudio->SetSound(WindLoop);
    if (WetMaterial)
    {
        WetMID=UMaterialInstanceDynamic::Create(WetMaterial,this);
        WetGround->SetDecalMaterial(WetMID);
    }
}

void AWeatherRig::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(ThunderTimer);
    if (Weather && Weather->Rig==this)
    {
        Weather->SetGroundActive(false);
        Weather->Rig.Reset();
    }
    RainAudio->Stop();
    WindAudio->Stop();
    Super::EndPlay(Reason);
}

void AWeatherRig::SetWeather(UWeatherPreset* Target,float Seconds)
{
    Applied=Preset=Target;
    Blend.Set(Target?Target->State:FWeatherSample(),Seconds);
}
void AWeatherRig::SetConditions(FWeatherSample Target,float Seconds)
{
    Applied.Reset();
    Preset=nullptr;
    Blend.Set(Target,Seconds);
}

void AWeatherRig::Resume(const FWeatherBlend& State, UWeatherPreset* Previous)
{
    Applied=Preset=Previous;
    Blend=State;
}

void AWeatherRig::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (DeltaSeconds<=0 || !Weather) return;
    if (Preset!=Applied.Get()) SetWeather(Preset,BlendSeconds);
    Blend.Advance(DeltaSeconds);
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->IsLocalController()) return;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const FVector Focus=PC->GetPawn()?PC->GetPawn()->GetActorLocation():Eye+View.Vector()*950;
    Weather->RefreshMovingCovers();
    Inside=FMath::FInterpTo(Inside,1.f-Weather->GetExposureAt(Focus),DeltaSeconds,4.f);
    UpdateAudio(DeltaSeconds);
    Weather->SetGroundActive(Blend.Wetness>0 || Blend.SnowDepth>0);
    UpdateGround(Focus,DeltaSeconds);
    UpdateSnow(Focus,DeltaSeconds);
    UpdateStorm(DeltaSeconds);
    DrawStorm(DeltaSeconds,Focus);
}

void AWeatherRig::UpdateAudio(float)
{
    auto Loop=[this](UAudioComponent* Audio,float Gain)
    {
        if (!Audio->Sound) return;
        if (Gain<.001f)
        {
            if (Audio->IsPlaying()) Audio->Stop();
            return;
        }
        Audio->SetVolumeMultiplier(Gain);
        Audio->SetLowPassFilterEnabled(Inside>.01f);
        Audio->SetLowPassFilterFrequency(FMath::Lerp(18000.f,1300.f,Inside));
        if (!Audio->IsPlaying()) Audio->Play();
    };
    Loop(RainAudio,.72f*Blend.Current.Rain*(1-.61f*Inside));
    Loop(WindAudio,.55f*Blend.Current.Wind*(1-.76f*Inside));
}

void AWeatherRig::UpdateGround(const FVector& Focus,float Dt)
{
    if (!WetMID) return;
    if (Blend.Wetness<=0)
    {
        WetGround->SetVisibility(false);
        MaskTimer=0;
        Residual.Reset();
        return;
    }
    WetMID->SetScalarParameterValue(TEXT("Wetness"),Blend.Wetness);
    MaskTimer-=Dt;
    if (MaskTimer>0 && FVector::DistSquared2D(Focus,WetGround->GetComponentLocation())<400.*400.) return;
    MaskTimer=.24f;
    // Surface heights are encoded in two bytes, independent of the camera and scene depth.
    constexpr int32 Size=128;
    constexpr double Step=24;
    FIntPoint Center(FMath::RoundToInt(Focus.X/Step),FMath::RoundToInt(Focus.Y/Step));
    FVector Origin(Center.X*Step,Center.Y*Step,Focus.Z);
    if (!HeightMap)
    {
        HeightMap=UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8);
        HeightMap->SRGB=false;
        HeightMap->Filter=TF_Nearest;
        HeightMap->NeverStream=true;
        HeightMap->UpdateResource();
        WetMID->SetTextureParameterValue(TEXT("CoverMap"),HeightMap);
    }
    const int32 RefZ=FMath::RoundToInt(Focus.Z)-32768;
    FColor* Pixels=new FColor[Size*Size];
    TMap<FIntPoint,float> NewResidual;
    NewResidual.Reserve(Size*Size);
    for(int32 Y=0;Y<Size;++Y)
        for(int32 X=0;X<Size;++X)
        {
            const FIntPoint Key=Center+FIntPoint(X-Size/2,Y-Size/2);
            const double H=Weather->RoofHeight(FVector((Key.X+.5)*Step,(Key.Y+.5)*Step,0));
            const int32 Code=FMath::Clamp(FMath::RoundToInt(H)-RefZ,0,65535);
            float Lower=0;
            if (Code)
            {
                // Closing a moving cover stops new rain but does not instantly dry the floor.
                if (const float* Old=Residual.Find(Key)) Lower=FMath::Max(0.f,*Old-.009f);
                NewResidual.Add(Key,Lower);
            }
            else NewResidual.Add(Key,Blend.Wetness);
            Pixels[Y*Size+X]=FColor(Code&255,Code>>8,FMath::RoundToInt(255*Lower));
        }
    Residual=MoveTemp(NewResidual);
    HeightMap->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,Size,Size),Size*4,4,
        reinterpret_cast<uint8*>(Pixels),[](uint8* Data,const FUpdateTextureRegion2D* Region)
        {delete[] reinterpret_cast<FColor*>(Data); delete Region;});
    WetMID->SetVectorParameterValue(TEXT("WeatherOrigin"),FLinearColor(Origin.X,Origin.Y,RefZ,1));
    WetGround->SetWorldLocation(Origin);
    WetGround->SetVisibility(true);
}
