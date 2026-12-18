#include "Interaction/LiftLaunchShot.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/TunaSweeperPlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWave.h"
#include "UI/TunaSweeperGameHudWidget.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 RadialPuffs = 10;
    constexpr int32 TrailPuffs = 7;
}

float LiftLaunch::ChairHeight(float Time)
{
    if (Time < EnterShaft)
    {
        const float Start = FMath::Max(0.f, (Time-.22f)/(EnterShaft-.22f));
        return 62.f*Start*Start;
    }
    // Cut past the ceiling at the cabin's exit velocity. Keep accelerating until
    // the chair clears the bore, carrying the same speed across both camera cuts.
    constexpr float StartZ = ShaftBase + 470.f, FireZ = MuzzleHeight - 100.f;
    constexpr float Duration = Fire-EnterShaft;
    constexpr float EntrySpeed = 124.f/(EnterShaft-.22f);
    constexpr float FinalStroke = 1130.f;
    constexpr float Boost = FireZ-StartZ-EntrySpeed*Duration-FinalStroke;
    if (Time < Fire)
    {
        const float U = (Time-EnterShaft)/Duration;
        const float Stroke = FMath::Max(0.f, (Time-Surge)/(Fire-Surge));
        return StartZ + EntrySpeed*(Time-EnterShaft) + Boost*FMath::Square(FMath::Square(U))
            + FinalStroke*Stroke*Stroke;
    }

    constexpr float LaunchSpeed = EntrySpeed+4.f*Boost/Duration+2.f*FinalStroke/(Fire-Surge);
    constexpr float Stroke = .38f, Speed = 15000.f;
    const float T = Time-Fire;
    if (T <= Stroke) return FireZ + LaunchSpeed*T + .5f*(Speed-LaunchSpeed)*T*T/Stroke;
    const float Coast = T-Stroke;
    return FireZ + .5f*(LaunchSpeed+Speed)*Stroke + Speed*Coast - 490.f*Coast*Coast;
}

ALiftLaunchShot::ALiftLaunchShot()
{
    auto* Base = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
    SetRootComponent(Base);
    Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("TrackingLens"));
    Lens->SetupAttachment(Base);
    Lens->bConstrainAspectRatio = false;
    Lens->SetPostProcessBlendWeight(1.f);
    auto& Grade = Lens->PostProcessSettings;
    Grade.bOverride_MotionBlurAmount = true;
    Grade.MotionBlurAmount = .13f;
    Grade.bOverride_LensFlareIntensity = true;
    Grade.LensFlareIntensity = 0.f;
    Grade.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Grade.AutoExposureApplyPhysicalCameraExposure = false;
    Grade.bOverride_AutoExposureMethod = true;
    Grade.AutoExposureMethod = AEM_Manual;
    Grade.bOverride_AutoExposureBias = true;
    Grade.AutoExposureBias = 0.f;

    Shaft = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LiftShaft"));
    Barrel = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LaunchBarrel"));
    PressureRing = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PressureRing"));
    Horizon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sky"));
    Lap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeatedSkirt"));
    for (UPrimitiveComponent* Mesh : TArray<UPrimitiveComponent*>{Shaft,Barrel,PressureRing,Horizon,Lap})
    {
        Mesh->SetupAttachment(Base);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetVisibility(false);
        Mesh->SetCastShadow(false);
        Mesh->SetReceivesDecals(false);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Prototype/M_Voxel_VertexColor.M_Voxel_VertexColor"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Effects/M_LedExpression_VertexColorEmissive.M_LedExpression_VertexColorEmissive"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    MaidDrape = FSoftObjectPath(TEXT("/Game/Interaction/RaidLift/Chair/SM_LiftLap_Maid.SM_LiftLap_Maid"));
    UniformDrape = FSoftObjectPath(TEXT("/Game/Interaction/RaidLift/Chair/SM_LiftLap_SchoolUniform.SM_LiftLap_SchoolUniform"));
    Lap->SetOnlyOwnerSee(true);
    Metal = Surface.Object;
    Lamps = Glow.Object;
    Horizon->SetStaticMesh(Plane.Object);
    Horizon->SetBoundsScale(2.f);
    Key = CreateDefaultSubobject<UPointLightComponent>(TEXT("CarriageLight"));
    Rim = CreateDefaultSubobject<UPointLightComponent>(TEXT("PilotLight"));
    Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("StructureLight"));
    for (auto* Light : {Key.Get(),Rim.Get(),Fill.Get()})
    {
        Light->SetupAttachment(Base);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(305.f);
        Light->SetSourceRadius(19.f);
        Light->SetIntensity(0.f);
    }
    // Light the wider set independently; don't wash out the rider or the room.
    Fill->SetAttenuationRadius(1480.f);
    Fill->SetLightingChannels(false,true,false);
    Shaft->SetLightingChannels(true,true,false);
    Barrel->SetLightingChannels(true,true,false);
    Sky = FSoftObjectPath(TEXT("/Game/Effects/SSTOEnding/T_SSTOCloudHorizon.T_SSTOCloudHorizon"));
    Backdrop = FSoftObjectPath(TEXT("/Game/Effects/SSTOEnding/M_SSTOEndingBackdrop.M_SSTOEndingBackdrop"));
    Vapor = FSoftObjectPath(TEXT("/Game/Effects/SSTOEnding/M_SSTOEndingVapor.M_SSTOEndingVapor"));
    Track = FSoftObjectPath(LiftLaunch::SoundPath);
}

void ALiftLaunchShot::Start(ATunaSweeperPlayerController* Controller)
{
    Viewer = Controller;
    PreviousView = Controller->GetViewTarget();
    // Use the last rendered game view. Attaching the rider changes the pawn transform
    // before this shot starts, so reading the camera component's position here would pop.
    const APawn* Pawn = Controller->GetPawn();
    const auto* Arm = Pawn ? Pawn->FindComponentByClass<USpringArmComponent>() : nullptr;
    if (Arm && Arm->TargetArmLength > 0.f) ViewDistance = Arm->TargetArmLength;
    if (const auto* Manager = Controller->PlayerCameraManager.Get())
    {
        const FTransform Seat = GetActorTransform();
        const FVector StartEye = Seat.InverseTransformPosition(Manager->GetCameraLocation());
        BoardingDirection = Seat.InverseTransformVectorNoScale(Manager->GetCameraRotation().Vector());
        BoardingFocus = StartEye + BoardingDirection*ViewDistance;
        Lens->SetFieldOfView(Manager->GetFOVAngle());
    }
    ViewWidth = 2.f*ViewDistance*FMath::Tan(FMath::DegreesToRadians(.5f*Lens->FieldOfView));
    int32 Width = 0, Height = 0;
    Controller->GetViewportSize(Width, Height);
    ViewHeight = ViewWidth * (Width > 0 && Height > 0 ? float(Height)/Width : 9.f/16.f);
    if (auto* HUD = Controller->GetGameHudWidget())
    {
        PreviousHud = HUD->GetVisibility();
        HUD->SetVisibility(ESlateVisibility::Hidden);
    }
    FitSeatedSkirt(Controller->GetPawn());
    Lap->SetVisibility(Garment.IsValid());
    BuildMechanism();
    if (Backdrop.LoadSynchronous() && Sky.LoadSynchronous())
    {
        auto* Plate = Horizon->CreateDynamicMaterialInstance(0, Backdrop.Get());
        Plate->SetTextureParameterValue(TEXT("Plate"),Sky.Get());
    }
    if (auto* Master = Vapor.LoadSynchronous())
    {
        for (int32 I=0; I<RadialPuffs+TrailPuffs; ++I)
        {
            auto* Puff = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            Puff->SetupAttachment(RootComponent);
            Puff->SetStaticMesh(Horizon->GetStaticMesh());
            Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Puff->SetCanEverAffectNavigation(false);
            Puff->SetCastShadow(false);
            Puff->SetVisibility(false);
            Puff->RegisterComponent();
            auto* Mat = Puff->CreateDynamicMaterialInstance(0,Master);
            Mat->SetScalarParameterValue(TEXT("Seed"), .73f+1.337f*I);
            Steam.Add(Puff);
        }
    }
    Frame(0.f);
    Controller->SetViewTarget(this);
    if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
    if (auto* Sound = Track.LoadSynchronous())
        UGameplayStatics::SpawnSoundAttached(Sound, RootComponent, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true);
}

void ALiftLaunchShot::Stop(bool bRestore)
{
    if (!bRestore) Viewer.Reset();
    Destroy();
}

void ALiftLaunchShot::EndPlay(const EEndPlayReason::Type Reason)
{
    RestoreSkirt();
    // Also release the view and HUD if the shot is removed independently of its lift.
    auto* PC = Viewer.Get();
    if (PC && (Reason == EEndPlayReason::Destroyed || Reason == EEndPlayReason::RemovedFromWorld))
    {
        if (PC->GetViewTarget() == this)
            PC->SetViewTarget(PreviousView.IsValid() ? PreviousView.Get() : PC->GetPawn());
        auto* HUD = PC->GetGameHudWidget();
        if (HUD && PreviousHud.IsSet() && HUD->GetVisibility() == ESlateVisibility::Hidden)
            HUD->SetVisibility(PreviousHud.GetValue());
    }
    Super::EndPlay(Reason);
}

void ALiftLaunchShot::Frame(float Time)
{
    using namespace LiftLaunch;
    AnimateHem(Time);
    const bool bTunnel = Time>=EnterShaft && Time<Exterior;
    const bool bOutside = Time>=Exterior;
    // The shaft is above the cabin. Let its surfaces render before the match cut.
    Shaft->SetVisibility(!bOutside);
    Lens->SetPostProcessBlendWeight(Time < EnterShaft ? 0.f : 1.f);
    Lens->PostProcessSettings.MotionBlurAmount = bOutside ? .055f : .13f;
    Barrel->SetVisibility(bOutside);
    // Prime sky visibility and texture streaming behind the closed shaft before the cut.
    Horizon->SetVisibility(Time>=EnterShaft && Sky.IsValid() && Backdrop.IsValid());

    const float Z = ChairHeight(Time);
    FVector Direction, Aim;
    if (Time < EnterShaft)
    {
        const float Pan = FMath::SmoothStep(0.f, EnterShaft, Time);
        Direction = BoardingDirection;
        Aim = FMath::Lerp(BoardingFocus, FVector(0,0,67), Pan) + FVector(0,0,Z*.88f);
    }
    else if (bTunnel)
    {
        const float Move = FMath::SmoothStep(EnterShaft,Surge,Time);
        Direction = -FRotator(13.f*(1.f-Move), 12.f-21.f*Move, 0).Vector();
        // Ease the tracking camera to a fixed point on the rails. The whole chair
        // passes the top edge one film frame before the cut to the muzzle.
        const float Lead = ViewHeight*.086f;
        const float ExitStep = ChairHeight(ClearShaft) - ChairHeight(ClearShaft-1.f/24.f);
        const float HoldZ = ChairHeight(ClearShaft) - (.5f*ViewHeight + Lead + 67.f + .62f*ExitStep);
        const float Past = Z-HoldZ;
        constexpr float Blend = 135.f;
        const float Slip = Past > Blend ? Past : FMath::Square(FMath::Max(0.f,Past+Blend))/(4.f*Blend);
        Aim = FVector(0,0,Z+67.f+Lead-Slip);
        const float Pulse = FMath::Square(FMath::Cos((Z-ShaftBase-440)*UE_PI/185.f));
        Fill->SetRelativeLocation({372,90,Z+199.});
        Fill->SetLightColor(FLinearColor(.49f,.74f,1.f));
        Fill->SetIntensity(16500.f);
        Key->SetLightColor(FLinearColor(.81f,.89f,1));
        Key->SetRelativeLocation({69,37,Z+136.});
        Key->SetIntensity(1100.f+720.f*Pulse);
        Rim->SetLightColor(FLinearColor(1,.34f,.085f));
        Rim->SetRelativeLocation({-18,-68,Z+126.});
        Rim->SetIntensity(650.f+1000.f*Pulse+900.f*FMath::SmoothStep(Surge,ClearShaft,Time));
    }
    else
    {
        const float T = FMath::Max(0.f,Time-Fire);
        const float Kick = FMath::Exp(-10.f*T);
        const float Rise = FMath::Max(0.f,Z-MuzzleHeight);
        if (Time < FlyBy)
        {
            // Recoil against the initial ascent. Let the chair break out of the top of the frame.
            Direction = -FRotator(10.f, -33.f, 0).Vector();
            Aim = FVector(0,0,MuzzleHeight+ViewWidth*.050f+Rise*.25f);
            Aim += FVector(0,17*FMath::Sin(T*89),-30*FMath::Sin(T*72))*Kick;
        }
        else
        {
            // A fixed camera above the launch tube whips up as the chair races past.
            // Keep the gameplay lens. Perspective alone turns the rider into a speck.
            const float Age = Time-FlyBy;
            const float EyeZ = ChairHeight(FlyBy)+67.f-ViewDistance*.10f;
            const FVector Eye = FRotator(0,29,0).Vector()*ViewDistance + FVector(0,0,EyeZ);
            const float HalfAngle = FMath::Atan2(.5f*ViewHeight,ViewDistance);
            const float Offset = .59f*FMath::Exp(-20.f*Age) - .45f*(1.f-FMath::Exp(-13.f*Age))*FMath::Exp(-1.6f*Age);
            const float Pitch = FMath::Atan2(Z+67.f-EyeZ,ViewDistance) + Offset*HalfAngle;
            Direction = FRotator(FMath::RadiansToDegrees(Pitch),-151.f,0).Vector();
            Aim = Eye + Direction*ViewDistance;
        }
        Barrel->SetRelativeLocation({0,0,MuzzleHeight - 69.*FMath::Sin(FMath::Min(1.f,T/.4f)*UE_PI)});
        const bool bAirborne = Time>=FlyBy;
        Fill->SetRelativeLocation({288,-380,MuzzleHeight+240.});
        Fill->SetLightColor(FLinearColor(.98f,.79f,.69f));
        Fill->SetIntensity(bAirborne ? 0.f : 39000.f);
        Key->SetRelativeLocation({103,bAirborne ? 64. : -64.,Z+150.});
        Key->SetLightColor(FLinearColor(1,.83f,.67f));
        Key->SetIntensity(bAirborne ? 3450.f : 3700.f);
        Rim->SetRelativeLocation(bAirborne ? FVector(-55,-63,Z+134.) : FVector(65,38,MuzzleHeight+47.));
        Rim->SetLightColor(FLinearColor(1,.34f,.085f));
        Rim->SetIntensity(bAirborne ? 2100.f : (Time<Fire ? 1900.f : 90000.f*Kick));
    }
    if (Time >= EnterShaft && Time < FlyBy)
    {
        // An off-centre target on a pitched view can pull the chair closer as it rises.
        // Keep the screen offset, but measure the gameplay depth at the passenger.
        const FVector Rider(0,0,Z+67.f);
        Aim += Direction*FVector::DotProduct(Rider-Aim,Direction);
    }
    Lens->SetRelativeLocationAndRotation(Aim-Direction*ViewDistance,Direction.Rotation());
    if (Time>=EnterShaft) DrawBlast(Time-Fire);
    if (Viewer.IsValid() && Viewer->PlayerCameraManager &&
        ((LastTime<EnterShaft && Time>=EnterShaft) || (LastTime<Exterior && Time>=Exterior) || (LastTime<FlyBy && Time>=FlyBy)))
        Viewer->PlayerCameraManager->SetGameCameraCutThisFrame();
    LastTime = Time;
}

void ALiftLaunchShot::DrawBlast(float Flight)
{
    using namespace LiftLaunch;
    const FQuat Facing = FRotationMatrix::MakeFromXY(Lens->GetRightVector(),-Lens->GetUpVector()).ToQuat();
    const float T = FMath::Max(0.f, Flight);
    const FVector Eye = Lens->GetComponentLocation();
    constexpr double Distance = 42000.;
    int32 SizeX = 0, SizeY = 0;
    if (Viewer.IsValid()) Viewer->GetViewportSize(SizeX,SizeY);
    constexpr double PlateAspect = 16./9.;
    const double Aspect = SizeY > 0 && SizeX > 0 ? double(SizeX)/SizeY : PlateAspect;
    // Allow for both horizontal and vertical FOV constraints and for the upward tilt.
    const bool bLookingUp = Flight >= FlyBy-Fire;
    const double Tilt = bLookingUp ? FMath::Clamp((Lens->GetRelativeRotation().Pitch-16.)/66.,0.,1.) : 0.;
    const double Overscan = FMath::Max((1.44+.67*Tilt)*FMath::Max(1.,PlateAspect/Aspect), Aspect/PlateAspect);
    const double Width = Distance * 2. * Overscan * FMath::Tan(FMath::DegreesToRadians(.5*Lens->FieldOfView));
    const double Height = Width / PlateAspect;
    const double Drift = bLookingUp ? -.04-.195*Tilt : .13;
    Horizon->SetWorldTransform(FTransform(Facing, Eye+Lens->GetForwardVector()*Distance+Lens->GetUpVector()*Height*Drift,
        FVector(Width*.01, Height*.01, 1)));
    if (Flight < 0.f) return;
    if (bLookingUp)
    {
        PressureRing->SetVisibility(false);
        DrawWake(Flight+Fire, Facing);
        return;
    }
    PressureRing->SetVisibility(T<.25f);
    if (PressureRing->IsVisible())
    {
        const float Radius = 1.f + T*15.f;
        PressureRing->SetRelativeLocation({0,0,MuzzleHeight+T*346.});
        PressureRing->SetRelativeScale3D({Radius,Radius,1.});
    }
    for (int32 I=0; I<Steam.Num(); ++I)
    {
        // A radial pressure cloud, followed by a staggered column of expanding exhaust.
        const bool bRadial = I<RadialPuffs;
        const float Delay = bRadial ? (I%3)*.009f : (I-RadialPuffs)*.021f;
        const float Age = Flight-Delay;
        auto* Puff = Steam[I].Get();
        Puff->SetVisibility(Age>=0 && Age<1.15f);
        if (!Puff->IsVisible()) continue;
        const FVector Out = FRotator(0,I*137.51,0).Vector();
        const float Radius = bRadial ? 95+565*Age : 12+95*Age;
        const float StartZ = bRadial ? MuzzleHeight : ChairHeight(Fire+Delay)-34;
        const float PuffWidth = (bRadial ? 125.f : 73.f) + 476.f*Age;
        const float PuffHeight = bRadial ? PuffWidth*.81f : 325.f+Age*380.f;
        const FVector Point = FVector(0,0,StartZ+Age*(bRadial?205.:100.))+Out*Radius;
        Puff->SetWorldTransform(FTransform(Facing,GetActorTransform().TransformPosition(Point),
            FVector(PuffWidth*.01,PuffHeight*.01,1.)));
        auto* Mat = CastChecked<UMaterialInstanceDynamic>(Puff->GetMaterial(0));
        Mat->SetVectorParameterValue(TEXT("Tint"), FMath::Lerp(FLinearColor(9,2.4f,.28f),FLinearColor(1.48f,1.18f,1.04f),
            FMath::SmoothStep(0.f,.17f,Age)));
        Mat->SetScalarParameterValue(TEXT("Density"), (1.f-FMath::SmoothStep(.06f,1.15f,Age))*(bRadial?.90f:.72f));
    }
}

void ALiftLaunchShot::DrawWake(float Time, const FQuat& Facing)
{
    using namespace LiftLaunch;
    const float Age = Time-FlyBy;
    const float Z = ChairHeight(Time);
    const float Range = FVector::Distance(FVector(0,0,Z),Lens->GetRelativeLocation());
    const float Fade = 1.f-FMath::SmoothStep(.94f,1.35f,Age);
    const float Glint = FMath::Square(FMath::Max(0.f,1.f-FMath::Abs(Age-.91f)/.16f));
    const float Foreshortening = ViewDistance/Range;
    // Reuse the muzzle vapor cards as a short world-space trail behind the seat.
    // At long range a brief glint keeps the departing point readable.
    for (int32 I=0; I<Steam.Num(); ++I)
    {
        auto* Puff = Steam[I].Get();
        float Width, Height, Density;
        FVector Point(0,0,Z-28.f);
        FLinearColor Color;
        if (I < 3)
        {
            const float Glow = FMath::SmoothStep(.05f,.30f,Age)*Fade;
            Width = Height = 76.f+Range*.004f;
            Density = .95f*Glow;
            if (I > 0)
            {
                Width = Range*(I==1 ? .125f : .003f);
                Height = Range*(I==1 ? .003f : .078f);
                Density = Glint;
            }
            Color = FLinearColor(11.f,6.f,1.8f);
        }
        else
        {
            const float U = float(I-3)/(Steam.Num()-4);
            const float Lag = .135f*U;
            Point.Z = ChairHeight(Time-Lag)-44.f;
            Point.Y += 17.f*U*FMath::Sin(I*2.71f+Age*9.f);
            Width = 50.f+126.f*U;
            Height = Width+334.f*Foreshortening;
            // Keep the leading edge under the footrest as the lens tilts up.
            const float Separation = 1.f-FMath::SmoothStep(.14f,.34f,Age);
            Point.Z -= .29f*Height*Separation/FMath::Max(.35f,Foreshortening);
            Color = FMath::Lerp(FLinearColor(7.f,2.2f,.38f),FLinearColor(1.52f,1.22f,1.14f),FMath::SmoothStep(0.f,.69f,U));
            Density = .84f*FMath::Square(1.f-U)*Fade;
        }
        Puff->SetVisibility(Density>.002f);
        if (!Puff->IsVisible()) continue;
        Puff->SetWorldTransform(FTransform(Facing,GetActorTransform().TransformPosition(Point),
            FVector(Width*.01,Height*.01,1.)));
        auto* Mat = CastChecked<UMaterialInstanceDynamic>(Puff->GetMaterial(0));
        Mat->SetVectorParameterValue(TEXT("Tint"),Color);
        Mat->SetScalarParameterValue(TEXT("Density"),Density);
    }
}
