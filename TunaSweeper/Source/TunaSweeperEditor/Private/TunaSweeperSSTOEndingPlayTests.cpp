#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "AudioMixerDevice.h"
#include "AudioMixerPlatformNonRealtime.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "FileHelpers.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Widgets/SWindow.h"
#include "UObject/UnrealType.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystemComponent.h"
#include "ParticleEmitterInstances.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "UnrealClient.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Player/TunaSweeperPlayerController.h"
#include "Interaction/TunaSweeperLadderTransferActor.h"
#include "Interaction/TunaSweeperRaidStorageActor.h"
#include "Scenario/TunaSweeperEndingActor.h"
#include "Scenario/SSTOLaunchCinematic.h"
#include "UI/Astra/EndingMonologueGPT62Astra.h"
#include "UI/TunaSweeperIntroMenuWidget.h"
#include "UI/TunaSweeperScreenFadeWidget.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace SSTOEndingPlay
{
template<class T> T* Find(UWorld* World, const TCHAR* Label = nullptr)
{
    if (World) for (TActorIterator<T> It(World); It; ++It)
        if (!Label || It->GetActorLabel() == Label) return *It;
    return nullptr;
}
void Capture(FAutomationTestBase* Test, const FString& Name, bool bCheckBlackScreen = false)
{
    auto* View = GEditor->PlayWorld ? GEditor->PlayWorld->GetGameViewport() : nullptr;
    if (!Test->TestNotNull(TEXT("Rendered PIE viewport"), View)) return;
    const auto Window = View->GetWindow();
    if (!Test->TestTrue(TEXT("Rendered PIE window"), Window.IsValid())) return;
    TArray<FColor> Pixels;
    FIntVector Size;
    if (!Test->TestTrue(TEXT("Read rendered world and Slate UI"), FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size))) return;
    if (bCheckBlackScreen)
    {
        // Leave out the PIE window chrome and sample the rendered game surface.
        for (int32 Y = Size.Y / 10; Y < 9 * Size.Y / 10; Y += 4)
            for (int32 X = Size.X / 10; X < 9 * Size.X / 10; X += 4)
            {
                const FColor& Pixel = Pixels[Y * Size.X + X];
                if (FMath::Max3(Pixel.R, Pixel.G, Pixel.B) > 2)
                {
                    Test->AddError(TEXT("The altitude cut exposed scenery during its full-black interval"));
                    return;
                }
            }
    }
    TArray64<uint8> Png;
    FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
    const FString Dir = FPaths::ProjectSavedDir() / TEXT("SSTOEnding");
    IFileManager::Get().MakeDirectory(*Dir, true);
    Test->TestTrue(TEXT("Saved gameplay screenshot"), FFileHelper::SaveArrayToFile(Png, *(Dir / (Name + TEXT(".png")))));
}
struct FRun
{
    FAutomationTestBase* Test;
    int32 Stage = 0;
    bool bTrue = false;
    bool bCapturedStory = false;
    bool bSawBlack = false;
    int32 CapturedShots = 0;
    int32 ObservedShot = INDEX_NONE;
    FTransform FixedCamera;
    FTransform ParkedShip;
    TWeakObjectPtr<UStaticMeshComponent> BoardingStair;
    TWeakObjectPtr<UStaticMeshComponent> Receiver;
    TWeakObjectPtr<UStaticMeshComponent> PressureDoor;
    TWeakObjectPtr<UStaticMeshComponent> BayCover;
    bool bSawStairLift = false;
    bool bDoorSwungShut = false;
    bool bSawStairFinish = false;
    bool bCoverSwung = false;
    bool bSawCloudParticles = false;
    bool bSawIntermediatePitch = false;
    bool bReachedUpright = false;
    float FlightSampleTime = -1.f;
    double PreviousHeight = 0.;
    double FirstUprightSpeed = 0.;
    bool bAcceleratedUpright = false;
    bool bFadingOut = false;
    bool bCloudCutBlack = false;
    bool bFadingIn = false;
    bool bEnteredFromBelow = false;
    bool bCrossedCenter = false;
    bool bLeavingAtTop = false;
    TWeakObjectPtr<const UStaticMeshComponent> TrackedDust;
    FVector DustSample = FVector::ZeroVector;
    float DustSampleTime = 0.f;
    bool bDustTraveled = false;
    float PreviousHatchSample = -1.f;
    FVector PreviousStairFoot = FVector::ZeroVector;
    const bool bRecordFilm = FParse::Param(FCommandLine::Get(), TEXT("RecordSSTOEnding"));
    double FilmStart = 0.0;
    double CardStart = 0.0;
    double CardOffset = 0.0;
    double LastFilmFrame = -1.0;
    FString FilmDirectory;
    double RenderedAudioSeconds = 0.;
    IConsoleVariable* RenderEveryTick = nullptr;
    int32 PreviousAudioTick = 0;
    void RestoreAudioClock()
    {
        if (RenderEveryTick) RenderEveryTick->SetWithCurrentPriority(PreviousAudioTick);
        RenderEveryTick = nullptr;
    }
    ~FRun() { RestoreAudioClock(); }
    double Changed = FPlatformTime::Seconds();
    double LastKey = 0;
    FGuid Carried;
    void Next(int32 Value)
    {
        Stage = Value; Changed = FPlatformTime::Seconds();
        Test->AddInfo(FString::Printf(TEXT("SSTO stage=%d true=%d"),Stage,bTrue));
    }
    bool Check(bool Value, const TCHAR* Message) { return Test->TestTrue(Message, Value); }
    bool SaveFilmSound(UWorld* World)
    {
        FAudioDevice* Device = World->GetAudioDeviceRaw();
        if (!Check(Device && Device->IsNonRealtime(), TEXT("Capture only the offline game mixer"))) return false;
        float Channels = 0, Rate = 0;
        const auto& Samples = Device->StopRecording(nullptr, Channels, Rate);
        RestoreAudioClock();
        Test->AddInfo(FString::Printf(TEXT("SSTO offline mix: %d samples at %.0f Hz, %.0f channels for %.3f seconds"),
            Samples.Num(), Rate, Channels, RenderedAudioSeconds));
        if (!Check(Channels == 2 && Rate == 48000 && Samples.Num() > 22 * Channels * Rate,
            TEXT("The film mix includes the complete departure in stereo"))) return false;
        TArray<int16> PCM;
        PCM.Reserve(Samples.Num());
        for (float Sample : Samples)
            PCM.Add(static_cast<int16>(FMath::RoundToInt(FMath::Clamp(Sample, -1.f, 1.f) * 32767)));
        TArray<uint8> Wave;
        SerializeWaveFile(Wave, reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16),
            static_cast<int32>(Channels), static_cast<int32>(Rate));
        if (!Check(FFileHelper::SaveArrayToFile(Wave, *(FilmDirectory / TEXT("Ending.wav"))),
            TEXT("Wrote the game mix next to its frames"))) return false;
        auto Peak = [&](int32 First, int32 Last)
        {
            int32 Max = 0;
            for (int32 I = First * 96000; I < Last * 96000; ++I)
                Max = FMath::Max(Max, FMath::Abs(static_cast<int32>(PCM[I])));
            return Max;
        };
        return Check(Peak(0, 3) > 500 && Peak(3, 5) > 500 && Peak(6, 9) > 500,
                TEXT("Stair, hatch and lift are present in the rendered mix")) &&
            Check(Peak(6, 9) > Peak(12, 14) && Peak(12, 14) > Peak(16, 18),
                TEXT("The engines recede with altitude")) &&
            Check(Peak(20, PCM.Num() / 96000) == 0, TEXT("Orbit and the monologue are silent"));
    }
    bool RecordFilmFrame(UWorld* World)
    {
        if (!bRecordFilm) return true;
        // The launch uses the engine's fixed clock. The monologue times its read
        // interval in wall seconds, so preserve that interval after the last shot.
        if (ObservedShot == 5 && !Find<ASSTOLaunchCinematic>(World) && CardStart == 0.0)
        {
            CardStart = FPlatformTime::Seconds();
            CardOffset = FApp::GetCurrentTime() - FilmStart;
        }
        const double Seconds = CardStart > 0.0 ? CardOffset + FPlatformTime::Seconds() - CardStart
                                              : FApp::GetCurrentTime() - FilmStart;
        // NonRealtime normally caches the time step at device creation, before
        // PIE starts. Drive the offline mixer from the actual frame timestamps.
        if (RenderEveryTick && Seconds > RenderedAudioSeconds)
        {
            auto* Device = World->GetAudioDeviceRaw();
            if (!Device || !Device->IsNonRealtime()) return false;
            auto* Mixer = static_cast<Audio::FMixerDevice*>(Device);
            auto* Platform = static_cast<Audio::FMixerPlatformNonRealtime*>(Mixer->GetAudioMixerPlatform());
            Platform->RenderAudio(Seconds - RenderedAudioSeconds);
            RenderedAudioSeconds = Seconds;
        }
        if (Seconds - LastFilmFrame < 1.0 / 30.0 - .0001) return true;
        LastFilmFrame = Seconds;
        if (FilmDirectory.IsEmpty())
        {
            FilmDirectory = FPaths::ProjectSavedDir() / TEXT("SSTOEnding/Film") / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
            if (!IFileManager::Get().MakeDirectory(*FilmDirectory, true)) return false;
        }
        auto* Viewport = World->GetGameViewport();
        if (!Viewport) return false;
        const auto Window = Viewport->GetWindow();
        TArray<FColor> Pixels;
        FIntVector Size(0, 0, 0);
        TArray64<uint8> Frame;
        if (!Window.IsValid() || !FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size)
            || Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y) return false;
        const FString File = FilmDirectory / FString::Printf(TEXT("%08d.jpg"), FMath::RoundToInt(Seconds * 1000.0));
        return FImageUtils::CompressImage(Frame, TEXT("jpg"), FImageView(Pixels.GetData(), Size.X, Size.Y), 92)
            && FFileHelper::SaveArrayToFile(Frame, *File);
    }
    bool InspectHatch(ASSTOLaunchCinematic* Launch, int32 Shot)
    {
        if (!BoardingStair.IsValid() || !Receiver.IsValid() || !PressureDoor.IsValid() || !BayCover.IsValid())
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(Launch);
            for (auto* Part : Parts)
            {
                const FName Mesh = GetFNameSafe(Part->GetStaticMesh());
                if (Mesh == TEXT("SM_SSTO_StairTray")) BoardingStair = Part;
                else if (Mesh == TEXT("SM_SSTO_LiftHardware")) Receiver = Part;
                else if (Mesh == TEXT("SM_SSTO_CinematicHatch")) PressureDoor = Part;
                else if (Mesh == TEXT("SM_SSTO_StairBayCover")) BayCover = Part;
            }
            if (!Check(BoardingStair.IsValid() && Receiver.IsValid() && PressureDoor.IsValid() && BayCover.IsValid(),
                TEXT("The boarding stair, receiver, pressure hatch and rotating lower closeout are modeled"))) return false;
        }
        if (!Check(BoardingStair->IsVisible() && !BoardingStair->bHiddenInGame,
            TEXT("The physical stair stays rendered across the mechanical cut"))) return false;
        const FVector Foot = BoardingStair->GetRelativeTransform().TransformPosition(FVector(354.5, -700, 0));
        const float Now = Launch->GetElapsedSeconds();
        if (Shot == 0)
        {
            if (PreviousHatchSample >= 0.f && !Check(FVector::Dist(PreviousStairFoot, Foot) <= 600. * (Now - PreviousHatchSample) + 2.,
                TEXT("The foot moves continuously while the camera shows it"))) return false;
            PreviousStairFoot = Foot;
            PreviousHatchSample = Now;
            bSawStairLift |= Foot.Z > 100. && Foot.Y < -500.;
        }
        else
        {
            if (!Check(bSawStairLift && Foot.Z < 259. && BayCover->IsVisible(), TEXT("The final stroke stays below the R01 sill"))) return false;
            const double CoverAngle = FMath::RadiansToDegrees(BayCover->GetRelativeRotation().Quaternion().GetAngle());
            const FVector Pin(354.5,-404,194);
            if (!Check(BayCover->GetRelativeTransform().TransformPosition(Pin).Equals(
                    Receiver->GetRelativeTransform().TransformPosition(Pin), .1),
                TEXT("The rotating cover stays on the moving receiver bearings"))) return false;
            if (Now > 2.65f && Foot.Y < -445. && PreviousHatchSample >= 2.45f && Foot.Y > PreviousStairFoot.Y + .1 &&
                Foot.Z > PreviousStairFoot.Z &&
                !PressureDoor->GetRelativeRotation().Equals(FRotator::ZeroRotator, 2.)) bSawStairFinish = true;
            if (Foot.Y < -190. && !Check(CoverAngle > 71., TEXT("The bay cover waits until the stair is completely inside"))) return false;
            if (CoverAngle > 9. && CoverAngle < 57.) bCoverSwung = true;
            if (Now > 4.85f && !Check(bSawStairFinish && bCoverSwung && Foot.Y > -190. && Foot.Z > 198. && CoverAngle < 1.,
                TEXT("The last rungs withdraw in view before the lower cover rotates and seats"))) return false;
            PreviousStairFoot = Foot;
            PreviousHatchSample = Now;
            if (PressureDoor->GetRelativeTransform().Equals(FTransform::Identity, .01f))
            {
                const FBox Leaf = PressureDoor->GetStaticMesh()->GetBoundingBox();
                if (!Check(FMath::Abs(Leaf.GetCenter().X - 354.5) < .2 &&
                    Leaf.Min.Z >= 289. && Leaf.Min.Z < 290. && FMath::Abs(Leaf.Max.Z - 572.6) < .2,
                    TEXT("Seated pressure plug spans the new coaming above the 289 cm sill"))) return false;
                bDoorSwungShut = true;
            }
        }
        return true;
    }
    bool InspectFlight(ASSTOLaunchCinematic* Launch, int32 Shot)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(Launch);
        const UStaticMeshComponent* Hull = nullptr;
        TArray<const UStaticMeshComponent*, TInlineAllocator<4>> LiftCores;
        TArray<FVector, TInlineAllocator<32>> Dust;
        for (const auto* Part : Parts)
        {
            if (GetFNameSafe(Part->GetStaticMesh()) == TEXT("SM_SSTO_LowHull") ||
                GetFNameSafe(Part->GetStaticMesh()) == TEXT("SM_SSTO_CinematicLowHull")) Hull = Part;
            if (!Part->IsVisible()) continue;
            if (Part->ComponentHasTag(TEXT("SSTO_MainLiftCore")) || Part->ComponentHasTag(TEXT("SSTO_NoseLiftCore"))) LiftCores.Add(Part);
            if (Part->ComponentHasTag(TEXT("SSTO_OutwashPuff")))
            {
                Dust.Add(Part->GetComponentLocation());
                if (!bDustTraveled && Shot == 2 && (!TrackedDust.IsValid() || !TrackedDust->IsVisible()))
                {
                    TrackedDust = Part;
                    DustSample = Part->GetComponentLocation();
                    DustSampleTime = Launch->GetElapsedSeconds();
                }
            }
        }
        if (!Check(Hull != nullptr, TEXT("Flight uses the modeled hull"))) return false;
        const double NoseUp = Hull->GetForwardVector().Z;
        const float Now = Launch->GetElapsedSeconds();
        const double Height = Hull->GetComponentTransform().TransformPosition(FVector(0,0,480)).Z;
        if (Shot != ObservedShot || FlightSampleTime < 0.f || Now - FlightSampleTime >= .08f)
        {
            if (Shot == ObservedShot && FlightSampleTime >= 0.f && Shot <= 4)
            {
                const double Speed = (Height - PreviousHeight) / (Now - FlightSampleTime);
                if (!Check(Speed > (Shot == 4 ? 1100. : 45.), TEXT("The craft gains altitude throughout each fixed flight shot"))) return false;
                if (Shot == 3 && NoseUp > .9999)
                {
                    if (FirstUprightSpeed == 0.) FirstUprightSpeed = Speed;
                    bAcceleratedUpright |= Speed > FirstUprightSpeed + 180.;
                }
            }
            FlightSampleTime = Now;
            PreviousHeight = Height;
        }
        if (Shot == 2 && Now > 6.15f)
        {
            if (!Check(LiftCores.Num() == 4 && Dust.Num() >= 12 && FMath::Abs(NoseUp) < .12,
                TEXT("Both main and forward pairs fire together and disturb the ground during level lift"))) return false;
            const FVector Outlets[] = {{-475.6,-170.7,193.71},{-475.6,170.7,193.71},{737.7,-165.7,207.83},{737.7,165.7,207.83}};
            for (const FVector& Outlet : Outlets)
            {
                const FVector Lip = Hull->GetComponentTransform().TransformPosition(Outlet);
                const FName Type = Outlet.X < 0 ? TEXT("SSTO_MainLiftCore") : TEXT("SSTO_NoseLiftCore");
                if (!Check(LiftCores.ContainsByPredicate([&](const UStaticMeshComponent* Core)
                {
                    const FVector Center = Core->GetComponentLocation();
                    const double FlameLength = Core->GetComponentScale().Y * 100.;
                    return Core->ComponentHasTag(Type) && FVector::Dist2D(Lip, Center) < 1. && Center.Z < Lip.Z &&
                        FlameLength < (Outlet.X < 0 ? 220. : 200.) && FMath::Abs(Lip.Z - Center.Z - FlameLength * .5) < 5.;
                }), TEXT("Each compact flame starts at its actual nozzle lip"))) return false;
            }
            const FVector Right = Hull->GetRightVector();
            const FVector Center = ParkedShip.GetLocation();
            bool bLeft = false, bRight = false;
            for (const FVector& Puff : Dust)
            {
                const double Side = FVector::DotProduct(Puff - Center, Right);
                bLeft |= Side < -310.;
                bRight |= Side > 310.;
            }
            if (!Check(bLeft && bRight, TEXT("Dust is carried outward on both sides of the hull"))) return false;
            if (TrackedDust.IsValid() && TrackedDust->IsVisible() && Now - DustSampleTime > .10f)
            {
                const FVector CurrentDust = TrackedDust->GetComponentLocation();
                bDustTraveled |= FVector::Dist2D(CurrentDust, DustSample) > 25. && FMath::Abs(CurrentDust.Z - DustSample.Z) < 22.;
                DustSample = CurrentDust;
                DustSampleTime = Now;
            }
        }
        if (Shot == 3)
        {
            if (ObservedShot != Shot && !Check(bDustTraveled, TEXT("Individual dust parcels actually travel along the terrain"))) return false;
            bSawIntermediatePitch |= NoseUp > .25 && NoseUp < .85;
            bReachedUpright |= NoseUp > .995;
            if (!Check(Hull->GetComponentTransform().TransformPosition(FVector(-1195.5,0,519)).Z > ParkedShip.GetLocation().Z + 80.,
                TEXT("The tail clears the ground throughout pitch-up"))) return false;
        }
        if (Shot == 4)
        {
            if (Now > 15.45f && !bSawCloudParticles)
            {
                TInlineComponentArray<UParticleSystemComponent*> Engines(Launch);
                int32 BurningBells = 0;
                for (const UParticleSystemComponent* Engine : Engines)
                {
                    if (!Engine->IsVisible() || Engine->EmitterInstances.Num() != 2) continue;
                    auto* Flame = Engine->EmitterInstances[0];
                    auto* Smoke = Engine->EmitterInstances[1];
                    if (!Flame || !Smoke || Flame->ActiveParticles < 3 || Smoke->ActiveParticles < 4 || Smoke->SubUVDataOffset <= 0) continue;
                    if (Flame->GetParticle(0)->Velocity.Z >= -500.) continue;
                    for (int32 Index = 0; Index < Smoke->ActiveParticles; ++Index)
                    {
                        const FBaseParticle* Particle = Smoke->GetParticle(Index);
                        const auto* Frame = reinterpret_cast<const FFullSubUVPayload*>(reinterpret_cast<const uint8*>(Particle) + Smoke->SubUVDataOffset);
                        if (Particle->Velocity.Z < -100. && Particle->RelativeTime > .12f && Frame->ImageIndex > 1.f)
                        {
                            ++BurningBells;
                            break;
                        }
                    }
                }
                bSawCloudParticles = BurningBells == 2;
            }
            FMinimalViewInfo View;
            Launch->CalcCamera(0.f, View);
            const FVector Up = View.Rotation.RotateVector(FVector::UpVector);
            const double VerticalTangent = FMath::Tan(FMath::DegreesToRadians(View.FOV * .5)) / View.AspectRatio;
            auto ScreenY = [&](const FVector& Local)
            {
                const FVector Ray = Hull->GetComponentTransform().TransformPosition(Local) - View.Location;
                return FVector::DotProduct(Ray, Up) / (FVector::DotProduct(Ray, View.Rotation.Vector()) * VerticalTangent);
            };
            const double Nose = ScreenY(FVector(1200,0,376)), Tail = ScreenY(FVector(-1195.5,0,519));
            const double Middle = (Nose + Tail) * .5;
            bEnteredFromBelow |= Nose < -.76;
            bCrossedCenter |= FMath::Abs(Middle) < .18;
            bLeavingAtTop |= Tail > .78;
            return Check(bSawIntermediatePitch && bReachedUpright && bAcceleratedUpright && NoseUp > .995,
                TEXT("The sky shot inherits the completed nose-up rotation")) &&
                Check((Nose-Tail)*.5 > .30 && (Nose-Tail)*.5 < .68,
                    TEXT("The passing upright craft reads at medium distance against the sky"));
        }
        if (Shot == 5 && ObservedShot != Shot)
            return Check(bSawCloudParticles && bEnteredFromBelow && bCrossedCenter && bLeavingAtTop && bFadingOut && bCloudCutBlack && bFadingIn,
                TEXT("A complete fade bridges the altitude jump and the cloud pass runs bottom to top before orbit"));
        return true;
    }
    bool InspectDeparture(UWorld* World, APlayerController* PC, UTunaSweeperGameInstance* Game)
    {
        if (!Check(RecordFilmFrame(World), TEXT("Save optional real-time review frame"))) return false;
        if (auto* Launch = Find<ASSTOLaunchCinematic>(World))
        {
            FMinimalViewInfo View;
            Launch->CalcCamera(0.f, View);
            const int32 Shot = Launch->GetShotIndex();
            if (Shot != ObservedShot)
            {
                auto* Audio = Launch->FindComponentByClass<UAudioComponent>();
                auto* Wave = Audio ? Cast<USoundWave>(Audio->Sound) : nullptr;
                if (!Check(Wave && !Wave->bLooping && FMath::IsNearlyEqual(Wave->Duration, 18.45f, .02f) &&
                    Audio->bIsUISound && !Audio->bAllowSpatialization,
                    TEXT("Paused departure uses its full non-looping stereo take"))) return false;
                if (Shot == 5 && !Check(!Audio->IsPlaying(), TEXT("No engine voice in orbit"))) return false;
            }
            if (Shot == 3 || Shot == 4)
            {
                TArray<UUserWidget*> Fades;
                UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Fades, UTunaSweeperScreenFadeWidget::StaticClass(), true);
                for (const UUserWidget* Fade : Fades)
                {
                    const float Opacity = Fade->GetRenderOpacity();
                    const bool bPartial = Opacity > .10f && Opacity < .90f;
                    bFadingOut |= Shot == 3 && bPartial;
                    bFadingIn |= Shot == 4 && bPartial;
                    if (!bCloudCutBlack && Shot == 4 && Opacity > .999f && bFadingOut)
                    {
                        Capture(Test, TEXT("True_02_TimeBlack"), true);
                        bCloudCutBlack = true;
                    }
                }
            }
            if (Shot <= 1 && !InspectHatch(Launch, Shot)) return false;
            if (Shot >= 2 && !InspectFlight(Launch, Shot)) return false;
            const FTransform Camera(View.Rotation, View.Location);
            if (Shot != ObservedShot)
            {
                if (bRecordFilm) Test->AddInfo(FString::Printf(TEXT("SSTO recorded cut %d at %.3f seconds"), Shot,
                    LastFilmFrame));
                if (!Check(Shot == ObservedShot + 1, TEXT("Locked shots play in storyboard order"))) return false;
                if (Shot == 2 && !Check(bDoorSwungShut && Receiver.IsValid() && Receiver->GetRelativeLocation().Equals(FVector(0,77,0), .1),
                    TEXT("The plug seats and the entire sill draws in before lift-off"))) return false;
                if (ObservedShot != INDEX_NONE && !Check(!FixedCamera.Equals(Camera, 1.f), TEXT("The ellipsis and subsequent cuts change camera position"))) return false;
                ObservedShot = Shot;
                FixedCamera = Camera;
            }
            if (!Check(Camera.Equals(FixedCamera, .01), TEXT("Camera stays fixed during each shot"))) return false;
            const float CaptureTimes[] = {1.97f, 3.68f, 7.32f, 10.54f, 16.38f, 20.5f};
            const TCHAR* Names[] = {TEXT("True_00_Stair"), TEXT("True_01_Hatch"), TEXT("True_02_Hover"), TEXT("True_02_Pitch"),
                TEXT("True_03_Clouds"), TEXT("True_04_Orbit")};
            if (Shot == CapturedShots && Launch->GetElapsedSeconds() >= CaptureTimes[Shot])
            {
                if (!Check(PC->GetViewTarget() == Launch, TEXT("Game camera sees the real-time launch")) ||
                    !Check(UGameplayStatics::IsGamePaused(World), TEXT("Raid stays paused during the launch"))) return false;
                const auto* Ship = Find<AActor>(World,TEXT("TS_Plains_SSTOLander"));
                if (!Check(Ship && Ship->GetActorTransform().Equals(ParkedShip), TEXT("Gameplay ship stays on its landing site"))) return false;
                Capture(Test, Names[Shot]);
                ++CapturedShots;
            }
            return true;
        }
        TArray<UUserWidget*> Cards;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Cards,UEndingMonologueGPT62Astra::StaticClass(),true);
        if (Cards.IsEmpty()) return true;
        auto* Text = Cast<UTextBlock>(Cards[0]->GetWidgetFromName(TEXT("MonologueText")));
        if (!Check(Text != nullptr,TEXT("Monologue has an editable text block"))) return false;
        if (!bSawBlack && Text->GetRenderOpacity() == 0.f)
        {
            Capture(Test, TEXT("True_05_Black"));
            bSawBlack = true;
        }
        if (!bCapturedStory && Text->GetRenderOpacity() >= .99f)
        {
            const FText Expected = Game->ResolveLocalizedText(TEXT("ui.freeplay_ending.true.monologue"), FText::GetEmpty());
            const auto& CardGeometry = Cards[0]->GetCachedGeometry();
            const auto& TextGeometry = Text->GetCachedGeometry();
            const FVector2D CardCenter = CardGeometry.LocalToAbsolute(CardGeometry.GetLocalSize() * .5f);
            const FVector2D TextCenter = TextGeometry.LocalToAbsolute(TextGeometry.GetLocalSize() * .5f);
            if (!Check(bSawBlack && CapturedShots == 6, TEXT("Clean black beat precedes the monologue after all six fixed shots")) ||
                !Check(!Expected.IsEmpty() && Expected.EqualTo(Text->GetText()), TEXT("Localized storyboard line is displayed")) ||
                !Check(FVector2D::Distance(CardCenter,TextCenter) < 4.0, TEXT("Monologue is centered in both axes"))) return false;
            Capture(Test, TEXT("True_06_Monologue"));
            if (bRecordFilm && !SaveFilmSound(World)) return false;
            bCapturedStory = true;
        }
        return true;
    }
    bool WalkToDevice(ACharacter* Pawn, AActor* Ship, AActor* Device)
    {
        UWorld* World = Pawn->GetWorld();
        const auto& Hull = Ship->GetActorTransform();
        const double Half = Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const auto Capsule = FCollisionShape::MakeCapsule(Pawn->GetCapsuleComponent()->GetScaledCapsuleRadius(), Half);
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(SSTODeviceApproach), false, Pawn);
        const FVector Front = Hull.InverseTransformPosition(Device->GetActorLocation() + 110.0 * Device->GetActorForwardVector());
        const FVector Feet = Pawn->GetActorLocation() - FVector(0, 0, Half);
        const double StartX = Hull.InverseTransformPosition(Feet).X;
        const FVector Route[] = { FVector(StartX, 0, Front.Z), FVector(Front.X, 0, Front.Z), Front };
        FVector Previous = Pawn->GetActorLocation() + FVector(0, 0, 8);
        FVector SegmentStart = Feet;
        for (const FVector& LocalPoint : Route)
        {
            const FVector End = Hull.TransformPosition(LocalPoint);
            const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(SegmentStart, End) / 40.0));
            for (int32 Step = 1; Step <= Steps; ++Step)
            {
                const FVector Floor = FMath::Lerp(SegmentStart, End, static_cast<double>(Step) / Steps);
                FHitResult Ground, Blocker;
                if (!World->LineTraceSingleByChannel(Ground, Floor + FVector(0,0,35), Floor - FVector(0,0,45), ECC_Pawn, Params)
                    || Ground.GetActor() != Ship || !Pawn->GetCharacterMovement()->IsWalkable(Ground))
                {
                    Test->AddError(FString::Printf(TEXT("Missing walkable deck approaching %s at %s"), *Device->GetActorLabel(), *Floor.ToString()));
                    return false;
                }
                const FVector NextPoint = Ground.ImpactPoint + FVector(0, 0, Half + 10);
                if (World->SweepSingleByChannel(Blocker, Previous, NextPoint, FQuat::Identity, ECC_Pawn, Capsule, Params))
                {
                    Test->AddError(FString::Printf(TEXT("Approach to %s blocked by %s at %s"),
                        *Device->GetActorLabel(), *GetNameSafe(Blocker.GetComponent()), *Blocker.Location.ToString()));
                    return false;
                }
                Previous = NextPoint;
            }
            SegmentStart = End;
        }
        return Check(Pawn->SetActorLocation(Previous), TEXT("Player reaches the tested approach"));
    }
    bool Tick()
    {
        UWorld* World = GEditor->PlayWorld;
        if (FPlatformTime::Seconds() - Changed > (bRecordFilm && Stage == 3 && bTrue ? 300. : 90.))
        {
            Test->AddError(FString::Printf(TEXT("SSTO ending timed out at stage %d, true=%d, map=%s"), Stage, bTrue, *GetNameSafe(World)));
            return true;
        }
        if (!World || !World->GetFirstPlayerController()) return false;
        auto* Game = World->GetGameInstance<UTunaSweeperGameInstance>();
        APlayerController* PC = World->GetFirstPlayerController();
        auto* Pawn = Cast<ACharacter>(PC->GetPawn());
        if (!Game) return false;
        if (Stage == 0 || Stage == 5)
        {
            auto* Ending = Find<ATunaSweeperEndingActor>(World);
            auto* Storage = Find<ATunaSweeperRaidStorageActor>(World);
            auto* Entry = Find<ATunaSweeperLadderTransferActor>(World, TEXT("TS_Plains_SSTO_Entry"));
            if (!Pawn || !Ending || !Storage || !Entry) return false;
            if (Stage == 0)
            {
                if (!Check(Game->ActivateSaveSlot(1, true), TEXT("Create isolated slot")) ||
                    !Check(Game->SetActiveSaveSlotDifficultyStage(1), TEXT("Set isolated slot difficulty"))) return true;
                // A real raid save has already completed the opening; this isolated fixture starts directly in RaidPlains.
                Game->MarkScenarioProgressFlag(TEXT("scenario.opening.awakening"), true);
                if (!Check(Game->AddItemToFirstAvailableInventorySlot(3004, 10), TEXT("Seed carried tuna"))) return true;
                for (const auto& Slot : Game->GetInventorySlots())
                {
                    FTunaSweeperItemInstance Item;
                    if (Game->TryGetItemInstance(Slot.ItemUid, Item) && Item.ItemId == 3004) { Carried = Slot.ItemUid; break; }
                }
            }
            if (!Check(Storage->CountLoadedStorageActors() == 1, TEXT("Exactly one shared storage placed"))) return true;
            int32 EndingCount = 0;
            for (TActorIterator<ATunaSweeperEndingActor> It(World); It; ++It) ++EndingCount;
            if (!Check(EndingCount == 1, TEXT("Exactly one ending placed"))) return true;
            const float Half = Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Pawn->SetActorLocation(Entry->GetArrivalPoint()->GetComponentLocation() + FVector(0,0,Half+2));
            if (!Check(Entry->RequestInteraction(Pawn), TEXT("Enter SSTO through actual ladder interaction"))) return true;
            Next(1); return false;
        }
        if (Stage == 1 && FPlatformTime::Seconds() - Changed > 2)
        {
            auto* Ending = Find<ATunaSweeperEndingActor>(World);
            auto* Storage = Find<ATunaSweeperRaidStorageActor>(World);
            auto* Ship = Find<AActor>(World, TEXT("TS_Plains_SSTOLander"));
            if (!Check(Pawn && Ending && Storage && Ship, TEXT("Interior actors alive"))) return true;
            if (!WalkToDevice(Pawn, Ship, Storage) ||
                !Check(Storage->GetInteractableComponent()->IsWithinInteractionDistance(Pawn), TEXT("Storage reachable from aisle")) ||
                !Check(Storage->GetInteractableComponent()->RequestInteraction(Pawn), TEXT("Actual storage interaction opens"))) return true;
            if (bRecordFilm && bTrue && World->GetGameViewport())
            {
                if (const auto Window = World->GetGameViewport()->GetWindow())
                    Window->Resize(FVector2D(1600, 900));
            }
            Next(2); return false;
        }
        if (Stage == 2 && FPlatformTime::Seconds() - Changed > 1)
        {
            auto* Storage = Find<ATunaSweeperRaidStorageActor>(World);
            auto* Ending = Find<ATunaSweeperEndingActor>(World);
            if (!Check(Game->GetActiveLootContainerOwner() == Storage, TEXT("Storage UI uses persistent owner"))) return true;
            if (bTrue)
            {
                for (int32 SlotIndex = 1; SlotIndex < 10; ++SlotIndex)
                {
                    if (!Check(Game->AddItemToFirstAvailableInventorySlot(3004,10), TEXT("Seed full test stack"))) return true;
                    int32 InventoryIndex = INDEX_NONE;
                    const auto& Slots = Game->GetInventorySlots();
                    for (int32 I=0; I<Slots.Num(); ++I)
                    {
                        FTunaSweeperItemInstance Item;
                        if (Slots[I].ItemUid != Carried && Game->TryGetItemInstance(Slots[I].ItemUid,Item) && Item.ItemId==3004 && Item.Quantity==10)
                        { InventoryIndex=I; break; }
                    }
                    FTunaSweeperItemSlotReference From, To;
                    From.Source=ETunaSweeperItemSlotSource::Inventory; From.SlotIndex=InventoryIndex;
                    To.Source=ETunaSweeperItemSlotSource::LootContainer; To.SlotIndex=SlotIndex;
                    const FString SavePath = TunaSweeperBuildFlavor::GetSaveGameDirectory() / TEXT("TunaSweeperSave_Slot01.sav");
                    TArray<uint8> Before, After;
                    FFileHelper::LoadFileToArray(Before,*SavePath);
                    if (!Check(Game->MoveItemBetweenSlots(From,To), TEXT("Inventory transfer persists storage slot"))) return true;
                    // Inspect disk before closing the chest or invoking either ending save.
                    // RaidStorage.Persistence separately validates the saved envelope contents.
                    if (!Check(FFileHelper::LoadFileToArray(After,*SavePath) && !After.IsEmpty() && Before!=After,
                        TEXT("Every transfer immediately updates disk"))) return true;
                }
            }
            Check(Game->IsRaidStorageReadyForTrueEnding()==bTrue, TEXT("Live ending branch matches contents"));
            Check(Ending->GetInteractionDisplayName().EqualTo(Game->ResolveLocalizedText(
                bTrue ? TEXT("ui.freeplay_ending.true_prompt") : TEXT("ui.freeplay_ending.normal_prompt"), FText::GetEmpty())), TEXT("Live localized ending prompt"));
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Storage);
            int32 LEDs=0;
            for (auto* Mesh : Meshes) for (int32 I=0;I<10;++I)
                if (Mesh->ComponentHasTag(FName(*FString::Printf(TEXT("RaidStorageLED_%d"),I))))
                {
                    auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                    Check(MID && MID->K2_GetVectorParameterValue(TEXT("IndicatorColor")).Equals((bTrue || I==0) ? Storage->FullTunaColor : FLinearColor::Black),TEXT("Live LED material matches contents"));
                    ++LEDs;
                }
            Check(LEDs==10,TEXT("All ten LED materials inspected"));
            Capture(Test,bTrue ? TEXT("True_Storage") : TEXT("Normal_Storage"));
            auto* Player = Cast<ATunaSweeperPlayerController>(PC);
            if (!Check(Player != nullptr, TEXT("Gameplay controller owns inventory UI"))) return true;
            Player->ToggleInventoryOnlyPanel();
            auto* Ship = Find<AActor>(World, TEXT("TS_Plains_SSTOLander"));
            if (bTrue && bRecordFilm)
            {
                FAudioDevice* Device = World->GetAudioDeviceRaw();
                if (!Check(Device && Device->IsNonRealtime(), TEXT("Use -DeterministicAudio with -RecordSSTOEnding"))) return true;
                RenderEveryTick = IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"));
                if (!Check(RenderEveryTick != nullptr, TEXT("Offline mixer clock control available"))) return true;
                PreviousAudioTick = RenderEveryTick->GetInt();
                RenderEveryTick->SetWithCurrentPriority(0);
                Device->StartRecording(nullptr, 32.f);
            }
            if (!Check(Pawn && Ship && Ending, TEXT("Terminal and player present after closing storage")) ||
                !Check(Ending->LaunchLander == Ship, TEXT("Placed terminal references its SSTO")) ||
                !WalkToDevice(Pawn, Ship, Ending) ||
                !Check(Ending->IsWithinInteractionDistance(Pawn), TEXT("Ending reachable from aisle")) ||
                !Check(Ending->RequestInteraction(Pawn), TEXT("Actual ending interaction starts"))) return true;
            ParkedShip = Ship->GetActorTransform();
            FilmStart = FApp::GetCurrentTime();
            Next(3); return false;
        }
        if (Stage == 3)
        {
            if (World->GetName().Contains(TEXT("IntroMap")))
            {
                if (bTrue) Check(bCapturedStory && bSawBlack && CapturedShots == 6, TEXT("True ending completed six fixed shots, blackout and monologue"));
                Check(Game->IsScenarioProgressFlagSet(bTrue ? TEXT("ending.freeplay.true_seen") : TEXT("ending.freeplay.normal_seen")), TEXT("Ending completion persisted"));
                Check(!Game->IsScenarioProgressFlagSet(TEXT("demo.ending.farewell_seen")), TEXT("Slot not retired"));
                Check(Game->GetSaveSlotSummary(1).bHasData,TEXT("Same save slot still exists"));
                Next(4); return false;
            }
            if (bTrue) return !InspectDeparture(World, PC, Game);
            if (!Check(!Find<ASSTOLaunchCinematic>(World), TEXT("Normal ending keeps its original presentation"))) return true;
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Widgets,UTunaSweeperDialogueWidget::StaticClass(),true);
            if (Widgets.IsEmpty() || FPlatformTime::Seconds()-Changed < 2) return false;
            if (!bCapturedStory)
            {
                Capture(Test,bTrue ? TEXT("True_Story") : TEXT("Normal_Story"));
                bCapturedStory=true;
            }
            if (FPlatformTime::Seconds()-LastKey > .35)
            {
                Widgets[0]->SetKeyboardFocus();
                const FKeyEvent Key(EKeys::SpaceBar,FModifierKeysState(),0,false,32,32);
                FSlateApplication::Get().ProcessKeyDownEvent(Key);
                FSlateApplication::Get().ProcessKeyUpEvent(Key);
                LastKey=FPlatformTime::Seconds();
            }
            return false;
        }
        if (Stage == 4 && FPlatformTime::Seconds()-Changed > 2)
        {
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,Widgets,UTunaSweeperIntroMenuWidget::StaticClass(),true);
            if (Widgets.IsEmpty()) return false;
            const auto* Property=FindFProperty<FObjectPropertyBase>(UTunaSweeperIntroMenuWidget::StaticClass(),TEXT("StartButton"));
            auto* Start=Property ? Cast<UButton>(Property->GetObjectPropertyValue_InContainer(Widgets[0])) : nullptr;
            if (!Check(Start != nullptr,TEXT("Real title continue button exists"))) return true;
            Capture(Test,bTrue ? TEXT("True_Title") : TEXT("Normal_Title"));
            Start->OnClicked.Broadcast(); Next(6); return false;
        }
        if (Stage == 6 && !World->GetName().Contains(TEXT("IntroMap")) && Pawn && FPlatformTime::Seconds()-Changed > 3)
        {
            FTunaSweeperItemInstance Item;
            Check(Game->GetActiveSaveSlotIndex()==1,TEXT("Continue keeps selected slot"));
            Check(Game->TryGetItemInstance(Carried,Item) && Item.Quantity==10,TEXT("Continue preserves carried tuna"));
            Check(Game->IsRaidStorageReadyForTrueEnding()==bTrue,TEXT("Continue reloads persistent storage"));
            Check(!UGameplayStatics::IsGamePaused(World),TEXT("Free play resumes unpaused"));
            Check(UGameplayStatics::GetCurrentLevelName(World,true)==TunaSweeperBuildFlavor::GetBunkerLevelName().ToString(),TEXT("Continue returns to the correct base map"));
            auto* Player=Cast<ATunaSweeperPlayerController>(PC);
            Check(Player && !Player->IsDialogueSequenceActive() && !Player->IsMoveInputIgnored(),TEXT("Ending input lock released after continue"));
            Capture(Test,bTrue ? TEXT("True_Continue") : TEXT("Normal_Continue"));
            if (bTrue) return true;
            bTrue=true; bCapturedStory=false;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/MainRaid/RaidPlains")); Next(5);
        }
        return false;
    }
};
}
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FSSTOEndingPlayRun,TSharedPtr<SSTOEndingPlay::FRun>,Run);
bool FSSTOEndingPlayRun::Update() { return Run->Tick(); }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaSweeperSSTOEndingPlayTest,"TunaSweeper.SSTO.EndingPlay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTunaSweeperSSTOEndingPlayTest::RunTest(const FString& Parameters)
{
    if (!FPaths::ProjectSavedDir().Contains(TEXT("SSTOEndingAutomation")))
    { AddError(TEXT("Requires isolated -UserDir=<project>/Saved/SSTOEndingAutomation/; never runs against player saves.")); return false; }
    if (!TestTrue(TEXT("Load saved RaidPlains"),FEditorFileUtils::LoadMap(FPaths::ProjectContentDir()/TEXT("MainRaid/RaidPlains.umap"),false,true))) return false;
    FRequestPlaySessionParams Play;
    Play.EditorPlaySettings=NewObject<ULevelEditorPlaySettings>(GetTransientPackage());
    if (FParse::Param(FCommandLine::Get(), TEXT("RecordSSTOEnding"))) Play.EditorPlaySettings->EnableGameSound = true;
    Play.EditorPlaySettings->NewWindowWidth=1280; Play.EditorPlaySettings->NewWindowHeight=800;
    GEditor->RequestPlaySession(Play);
    auto Run=MakeShared<SSTOEndingPlay::FRun>(); Run->Test=this;
    ADD_LATENT_AUTOMATION_COMMAND(FSSTOEndingPlayRun(Run));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
