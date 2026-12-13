#include "Environment/SnowFootprints.h"
#include "Environment/ForestWaterContactSubsystem.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WeatherExposure.h"
#include "WeatherRig.h"

TStatId USnowFootprints::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(USnowFootprints,STATGROUP_Tickables);
}

bool USnowFootprints::Accept(float Depth,double Up,bool Exposed,bool Water)
{
    return Depth>.15f && Up>.60 && Exposed && !Water;
}

bool USnowFootprints::Walking(bool Grounded,bool Rolling,float Speed)
{
    return Grounded && !Rolling && Speed>=30.f;
}

int32 USnowFootprints::PlantedSide(int32 Last,double Left,double Right)
{
    if (Last!=-1 && Left+1.25<Right) return -1;
    if (Last!=1 && Right+1.25<Left) return 1;
    return 0;
}

float USnowFootprints::Impression(float Depth,float Initial,float NewPowder)
{
    return FMath::SmoothStep(.08f,FMath::Max(.16f,Initial),Depth)*
        (1.f-FMath::SmoothStep(.025f,.48f,NewPowder));
}

void USnowFootprints::SetReceivers(bool Snow)
{
    if (Snow==bSnowActive) return;
    bSnowActive=Snow;
    if (!Snow)
    {
        for (auto Weak:Disabled) if (auto* C=Weak.Get()) C->SetReceivesDecals(true);
        for (auto Weak:Enabled) if (auto* C=Weak.Get()) C->SetReceivesDecals(false);
        Disabled.Reset();
        Enabled.Reset();
        return;
    }
    // The river and the player must retain their own shading. A few hand-built
    // Wildwood meshes opt out of ordinary decals but can carry the snow layer.
    for (TActorIterator<AActor> It(GetWorld());It;++It)
    {
        const bool Ignore=It->IsA<APawn>() || It->ActorHasTag(TEXT("WeatherNoSnow"));
        const bool Receive=It->ActorHasTag(TEXT("WeatherSnowSurface"));
        It->ForEachComponent<UPrimitiveComponent>(false,[this,Ignore,Receive](UPrimitiveComponent* C)
        {
            const auto* Mesh=Cast<UStaticMeshComponent>(C);
            const FString Name=Mesh && Mesh->GetStaticMesh()?Mesh->GetStaticMesh()->GetName():FString();
            const bool Aquatic=Name.Contains(TEXT("Lotus")) || Name.Contains(TEXT("Lily")) ||
                Name.Contains(TEXT("MarshLeaf")) || Name.Contains(TEXT("Waterlil"));
            if (Ignore || Aquatic || C->ComponentHasTag(TEXT("WeatherNoSnow")) || C->IsA<USkeletalMeshComponent>())
            {
                if (C->bReceivesDecals && C->IsA<UMeshComponent>())
                {
                    Disabled.Add(C);
                    C->SetReceivesDecals(false);
                }
                return;
            }
            if (C->bReceivesDecals) return;
            const bool Allow=Receive || C->ComponentHasTag(TEXT("WeatherSnowSurface")) ||
                Name.StartsWith(TEXT("SM_Bank_")) || Name.StartsWith(TEXT("SM_Rill_"));
            if (Allow)
            {
                Enabled.Add(C);
                C->SetReceivesDecals(true);
            }
        });
    }
}

void USnowFootprints::Clear()
{
    for (UDecalComponent* Decal:Decals) if (IsValid(Decal)) Decal->DestroyComponent();
    Decals.Reset();
    Tracks.Reset();
    Next=LastSide=0;
    Walker.Reset();
    SinceStep=100;
    bStride=false;
    SetReceivers(false);
}

void USnowFootprints::Deinitialize()
{
    Clear();
    Super::Deinitialize();
}

void USnowFootprints::NotifyStride(ATunaSweeperTopDownCharacter* Character)
{
    if (bSnowActive && Walker.Get()==Character) bStride=true;
}

void USnowFootprints::Tick(float Seconds)
{
    auto* Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>();
    auto* Rig=Weather?Weather->GetWeatherRig():nullptr;
    if (!Rig || Rig->GetSnowDepth()<=0)
    {
        if (bSnowActive) Clear();
        return;
    }
    SetReceivers(true);
    auto* Water=GetWorld()->GetSubsystem<UForestWaterContactSubsystem>();
    for (int32 I=0;I<Tracks.Num();++I)
    {
        auto* Decal=Decals[I].Get();
        if (!IsValid(Decal) || !Decal->IsVisible()) continue;
        auto& Track=Tracks[I];
        Track.Age+=Seconds;
        Rig->ApplySnowMask(Cast<UMaterialInstanceDynamic>(Decal->GetDecalMaterial()));
        const float Alpha=Impression(Rig->GetSnowDepth(),Track.Depth,Rig->GetState().Deposited-Track.Deposited)*
            (1.f-FMath::SmoothStep(90.f,120.f,Track.Age));
        double Z;
        if (Alpha<.01f || Weather->GetExposureAt(Track.Point)<=0 ||
            (Water && Water->ResolveSurface(Track.Point,Z))) Decal->SetVisibility(false);
        else if (FMath::Abs(Decal->DecalColor.A-Alpha)>.012f)
            Decal->SetDecalColor(FLinearColor(1,1,1,Alpha));
    }

    auto* Player=Cast<ATunaSweeperTopDownCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(),0));
    if (Player!=Walker.Get())
    {
        Walker=Player;
        SinceStep=100;
        LastSide=0;
    }
    SinceStep+=Seconds;
    if (Player && !Player->IsDead() && Rig->FootprintMaterial && Rig->GetSnowDepth()>.15f)
        Step(*Player,*Rig);
    bStride=false;
}

void USnowFootprints::Step(ATunaSweeperTopDownCharacter& Player,AWeatherRig& Rig)
{
    auto* Move=Player.GetCharacterMovement();
    if (!Move || !Walking(Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor(),
        Player.IsRolling(),Player.GetVelocity().Size2D())) return;
    const FVector Ground=Move->CurrentFloor.HitResult.ImpactPoint;
    const FVector Front=Player.GetVelocity().GetSafeNormal2D();
    auto* Mesh=Player.GetMesh();
    static const FName Left(TEXT("foot_l")), Right(TEXT("foot_r"));
    const bool HasFeet=Mesh && Mesh->DoesSocketExist(Left) && Mesh->DoesSocketExist(Right);
    const FVector L=HasFeet?Mesh->GetSocketLocation(Left):Ground;
    const FVector R=HasFeet?Mesh->GetSocketLocation(Right):Ground;
    if (SinceStep<.145f || (LastSide!=0 && FVector::DistSquared2D(Ground,Previous)<22.*22.)) return;
    int32 Side=PlantedSide(LastSide,L.Z,R.Z);
    // When animation LOD skips bone evaluation, retain the real gameplay stride event.
    if (!Side && bStride && SinceStep>.31f) Side=LastSide==1?-1:1;
    if (!Side) return;
    const FVector Across=FVector::CrossProduct(FVector::UpVector,Front);
    FVector Sole=HasFeet?(Side<0?L:R):Ground+Across*(Side*8.);
    Sole+=Front*4.;
    if (FVector::Dist2D(Sole,Ground)>50.) return;

    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SnowFootprint),false,&Player);
    FVector Start(Sole.X,Sole.Y,Ground.Z+26);
    if (!GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,50),ECC_Visibility,Params)) return;
    LastSide=Side;
    Previous=Ground;
    SinceStep=0;
    const auto* Surface=Hit.GetComponent();
    if (!Surface || !Surface->bReceivesDecals) return;
    const auto* Weather=GetWorld()->GetSubsystem<UWeatherSubsystem>();
    double Height;
    const bool Water=Weather->FindWater.IsBound() && Weather->FindWater.Execute(Hit.ImpactPoint,Height);
    if (!Accept(Rig.GetSnowDepth(),Hit.ImpactNormal.Z,Weather->GetExposureAt(Hit.ImpactPoint)>0,Water)) return;
    Stamp(Rig,Hit,Front,Side);
}

void USnowFootprints::Stamp(AWeatherRig& Rig,const FHitResult& Hit,FVector Front,int32 Side)
{
    const FVector Point=Hit.ImpactPoint;
    const FVector Normal=Hit.ImpactNormal;
    // The non-colliding village lane sits 2.7 cm above the landscape. Centre
    // the original thin projection between both faces, including masked edges.
    // Keep the actual hit for shelter, water and track lifetime checks.
    const bool Overlay=!Hit.GetComponent()->IsA<UMeshComponent>() &&
        GetWorld()->GetSubsystem<UWeatherSubsystem>()->HasGroundOverlayAt(Point);
    const FVector Origin=Overlay?Point+Normal*1.35:Point;
    const FVector Heading=FVector::VectorPlaneProject(Front,Normal).GetSafeNormal().RotateAngleAxis(Side*6.,Normal);
    const auto Rotation=FRotationMatrix::MakeFromXZ(-Normal,Heading).Rotator();
    UDecalComponent* Decal=Decals.IsValidIndex(Next)?Decals[Next].Get():nullptr;
    if (!IsValid(Decal))
    {
        Decal=UGameplayStatics::SpawnDecalAtLocation(GetWorld(),Rig.FootprintMaterial,FVector(2.7,12,18),Origin,Rotation);
        if (!Decal) return;
        Decal->SetFadeScreenSize(0);
        Decal->SetSortOrder(18);
        Decal->CreateDynamicMaterialInstance();
        if (Next==Decals.Num()) { Decals.Add(Decal); Tracks.AddDefaulted(); }
        else Decals[Next]=Decal;
    }
    Decal->SetWorldLocationAndRotation(Origin,Rotation);
    Decal->SetDecalColor(FLinearColor::White);
    Decal->SetVisibility(true);
    auto* MID=CastChecked<UMaterialInstanceDynamic>(Decal->GetDecalMaterial());
    Rig.ApplySnowMask(MID);
    MID->SetScalarParameterValue(TEXT("DepthAtContact"),Rig.GetSnowDepth());
    MID->SetVectorParameterValue(TEXT("FootOrigin"),FLinearColor(Origin.X,Origin.Y,Origin.Z,Side));
    MID->SetVectorParameterValue(TEXT("FootHeading"),FLinearColor(Heading));
    MID->SetVectorParameterValue(TEXT("FootNormal"),FLinearColor(Normal));
    Tracks[Next]={Point,Rig.GetState().Deposited,Rig.GetSnowDepth(),0};
    Next=(Next+1)%MaxTracks;
    UE_LOG(LogTemp,Verbose,TEXT("Snow step %d at %s"),Side,*Point.ToString());
}
