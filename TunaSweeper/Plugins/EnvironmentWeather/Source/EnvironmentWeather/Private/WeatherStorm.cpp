#include "WeatherRig.h"
#include "WeatherExposure.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

bool AWeatherRig::Ground(FVector& Point,bool& bWater) const
{
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(WeatherSurface),false,this);
    Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    if (!GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0,0,700),Point-FVector(0,0,1500),ECC_Visibility,Params))
        return false;
    Point=Hit.ImpactPoint;
    double Height=0;
    bWater=Weather->FindWater.IsBound() && Weather->FindWater.Execute(Point,Height);
    if (bWater) Point.Z=Height;
    return Weather->GetExposureAt(Point)>0 && (bWater || Hit.ImpactNormal.Z>.55);
}

bool AWeatherRig::SafeTarget(float Distance,bool bExposed,bool bOnScreen,bool bClearSight)
{
    return Distance>=185 && bExposed && bOnScreen && bClearSight;
}

bool AWeatherRig::Strike(bool bNear,FVector Target)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !Weather || !PC->GetPawn() || Age<2 || GetWorldTimerManager().IsTimerActive(ThunderTimer)) return false;
    const FVector Focus=PC->GetPawn()->GetActorLocation();
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
    bLocal=false;
    Bolts.Reset();
    for (int i=0;bNear && i<(Target.IsZero()?16:1);++i)
    {
        FVector P=Target;
        if (P.IsZero()) P=Focus+FVector(Stream.FRandRange(-230,115),Stream.FRandRange(-490,490),0);
        if (!Ground(P,bWetHit)) continue;
        FVector2D XY;
        const bool InFrame=PC->ProjectWorldLocationToScreen(P,XY,true) &&
            XY.X>W*.10 && XY.X<W*.90 && XY.Y>H*.28 && XY.Y<H*.90;
        FCollisionQueryParams Sight(SCENE_QUERY_STAT(StrikeView),false,this);
        Sight.AddIgnoredActor(PC->GetPawn());
        const bool Visible=!GetWorld()->LineTraceTestByChannel(Eye,P+FVector(0,0,8),ECC_Visibility,Sight);
        if (!SafeTarget(FVector::Dist2D(P,Focus),Weather->GetExposureAt(P)>0,InFrame,Visible)) continue;
        Contact=P;
        bLocal=true;
        break;
    }
    if (bLocal)
    {
        FVector Top=Contact+FVector(325,Stream.FRandRange(-65,65)+(Contact.Y<Focus.Y?380:-380),1200);
        AddBranch(Contact,Top,5,6);
        for (int32 i=0;i<5;++i)
        {
            const FVector P=Bolts[Stream.RandRange(8,14)+i*6].Start;
            const float Sign=i%2?1.f:-1.f;
            const FVector End=P+FVector(-55,Sign*Stream.FRandRange(80,215),-Stream.FRandRange(30,165));
            AddBranch(P,End,2.05f,4);
            AddBranch(Bolts[Bolts.Num()-8].Start,End+FVector(-30,Sign*40,60),.75f,3);
        }
        Hits.Add({Contact,0,100,bWetHit});
    }
    else
    {
        const double Angle=Stream.FRandRange(-PI,PI);
        Contact=Focus+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Stream.FRandRange(44000,86000);
    }
    Age=0;
    const FVector Dir=(Contact-Focus).GetSafeNormal2D();
    StrikeLight->SetWorldLocation(bLocal?Contact+FVector(0,0,135):Focus+Dir*840+FVector(0,0,420));
    StrikeLight->SetAttenuationRadius(bLocal?925:1950);
    const float Delay=FMath::Max(.055f,float(FVector::Dist(Contact,Focus)/34300.));
    GetWorldTimerManager().SetTimer(ThunderTimer,this,&AWeatherRig::PlayThunder,Delay,false);
    NextStrike=Stream.FRandRange(7,14);
    UE_LOG(LogTemp,Verbose,TEXT("Weather strike near=%d water=%d delay=%.3f impact=%s"),bLocal,bLocal&&bWetHit,Delay,*Contact.ToString());
    return bLocal;
}

void AWeatherRig::PlayThunder()
{
    const FVector Listener=UGameplayStatics::GetPlayerPawn(this,0)?UGameplayStatics::GetPlayerPawn(this,0)->GetActorLocation():Eye;
    const FVector Source=Listener+(Contact-Listener).GetSafeNormal()*350;
    UGameplayStatics::PlaySoundAtLocation(this,bLocal?ThunderNear:ThunderFar,Source,
        (bLocal?1.f:.72f)*(1.f-.37f*Inside),Stream.FRandRange(.96f,1.04f));
}

void AWeatherRig::AddBranch(FVector Start,FVector End,float Width,int32 Levels)
{
    if (Levels==0)
    {
        Bolts.Add({Start,End,Width});
        return;
    }
    const double S=FVector::Dist(Start,End)*.125;
    const FVector Mid=(Start+End)*.5+FVector(Stream.FRandRange(-S,S)*.72,Stream.FRandRange(-S,S),Stream.FRandRange(-S,S)*.32);
    AddBranch(Start,Mid,Width,Levels-1);
    AddBranch(Mid,End,Width,Levels-1);
}

void AWeatherRig::UpdateStorm(float Seconds)
{
    Age+=Seconds;
    if (bAutomaticLightning && Blend.Current.Storm>.05f)
    {
        NextStrike-=Seconds*Blend.Current.Storm;
        if (NextStrike<=0) Strike(Stream.FRand()<.42f,FVector::ZeroVector);
    }
    const float Pulse=Age<1.f?FMath::Exp(-Age*8.f)+.53f*FMath::Exp(-FMath::Square((Age-.145f)/.047f)):0.f;
    Flash=Pulse*FMath::Clamp(FlashStrength,0.f,1.f)*(bLocal?1.f:.56f);
    StrikeLight->SetVisibility(Flash>.002f);
    StrikeLight->SetIntensity((bLocal?18000.f:88000.f)*Flash);
}
