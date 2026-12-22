#include "Environment/NearbyWaterReflection.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
    FMatrix WaterReflectionProjection(const FMatrix& Projection, const FQuat& Rotation, double CameraDepth)
    {
        // SceneCapture uses right, up, forward as the view-space axes.
        const FVector Up = Rotation.UnrotateVector(FVector::UpVector);
        const FVector4 Plane(Up.Y, Up.Z, Up.X, -CameraDepth);
        const FVector4 FarCorner = Projection.Inverse().TransformFVector4(
            FVector4(Plane.X < 0 ? -1. : 1., Plane.Y < 0 ? -1. : 1., 0., 1.));
        const double Span = Plane.X * FarCorner.X + Plane.Y * FarCorner.Y +
            Plane.Z * FarCorner.Z + Plane.W * FarCorner.W;
        if (Span <= UE_SMALL_NUMBER) return Projection;

        // Reversed Z clips at W - Z = 0. Place that plane on the water while
        // preserving screen XY and keeping the opposite far corner at Z = 0.
        FMatrix Clipped = Projection;
        for (int32 Row = 0; Row < 4; ++Row)
            Clipped.M[Row][2] = Projection.M[Row][3] - Plane[Row] / Span;
        return Clipped;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaterReflectionClipTest, "TunaSweeper.Water.ReflectionClip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWaterReflectionClipTest::RunTest(const FString& Parameters)
{
    const FReversedZPerspectiveMatrix Projection(UE_DOUBLE_PI / 4., 1920., 1080., 10.);
    const FQuat Rotation = FRotator(60., 35., 0.).Quaternion();
    const FMatrix Mirror = WaterReflectionProjection(Projection, Rotation, 900.);
    for (double Height : {-90., -1., 1., 90.})
    {
        const FVector Local = Rotation.UnrotateVector(Rotation.GetForwardVector() * (900. / Rotation.GetForwardVector().Z)
            + FVector(30., 10., Height));
        const FVector View(Local.Y, Local.Z, Local.X);
        const FVector4 Clip = Mirror.TransformPosition(View);
        const FVector4 Original = Projection.TransformPosition(View);
        TestEqual(TEXT("Only points above the surface survive"), Clip.Z >= 0 && Clip.Z <= Clip.W, Height > 0);
        TestTrue(TEXT("Reflection alignment unchanged"), Clip.X == Original.X && Clip.Y == Original.Y && Clip.W == Original.W);
    }
    return true;
}
#endif

ANearbyWaterReflection::ANearbyWaterReflection()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ReflectionCapture"));
    SetRootComponent(Capture);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->bConsiderUnrenderedOpaquePixelAsFullyTranslucent = true;
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetVolumetricFog(false);
    Capture->ShowFlags.SetCloud(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetTemporalAA(false);
    Capture->ShowFlags.SetDynamicShadows(false);
    Capture->bUseCustomProjectionMatrix = true;
}

void ANearbyWaterReflection::BeginPlay()
{
    Super::BeginPlay();
    if (WaterActor && GetNetMode() != NM_DedicatedServer)
    {
        TInlineComponentArray<UMeshComponent*> Meshes(WaterActor);
        for (UMeshComponent* Mesh : Meshes)
        {
            if (Mesh->GetFName() == SurfaceName)
            {
                Surface = Mesh;
                OriginalMaterial = Mesh->GetMaterial(0);
                Material = Mesh->CreateDynamicMaterialInstance(0);
                break;
            }
        }
    }
    SetActorTickEnabled(Material != nullptr);
}

void ANearbyWaterReflection::RefreshObjects(const FBox& Bounds)
{
    Capture->ClearShowOnlyComponents();
    const double Z = Bounds.GetCenter().Z;
    const FBox Area(FVector(Bounds.Min.X-ShoreRange, Bounds.Min.Y-ShoreRange, Z),
        FVector(Bounds.Max.X+ShoreRange, Bounds.Max.Y+ShoreRange, Z+MaxHeightAboveWater));
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor* Actor = *It;
        if (Actor == WaterActor || Actor->IsHidden() || Actor == this) continue;
        TInlineComponentArray<UMeshComponent*> Meshes(Actor);
        for (UMeshComponent* Mesh : Meshes)
        {
            const bool bStandardMesh = Mesh->IsA<USkeletalMeshComponent>() ||
                (Mesh->IsA<UStaticMeshComponent>() && !Mesh->IsA<UInstancedStaticMeshComponent>());
            if (!bStandardMesh && (AdditionalMeshTag.IsNone() || !Mesh->ComponentHasTag(AdditionalMeshTag))) continue;
            if (!Mesh->IsRegistered() || !Mesh->IsVisible() || !Mesh->bRenderInMainPass ||
                Mesh->bHiddenInSceneCapture || !Area.Intersect(Mesh->Bounds.GetBox())) continue;
            const FVector Extent = Mesh->Bounds.BoxExtent;
            if (FMath::Max(Extent.X, Extent.Y) > MaxObjectHalfWidth) continue;
            Capture->ShowOnlyComponent(Mesh);
        }
    }
}

void ANearbyWaterReflection::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
    if (!IsValid(Surface) || !Player || !Player->ViewportClient || !Player->ViewportClient->Viewport) return;
    FSceneViewProjectionData View;
    if (!Player->GetProjectionData(Player->ViewportClient->Viewport, View)) return;
    FBox Bounds = Surface->Bounds.GetBox();
    if (bUseTopFace) Bounds.Min.Z = Bounds.Max.Z;
    FConvexVolume Frustum;
    GetViewFrustumBounds(Frustum, View.ComputeViewProjectionMatrix(), true);
    if (!Frustum.IntersectBox(Bounds.GetCenter(), Bounds.GetExtent()) ||
        Bounds.ComputeSquaredDistanceToPoint(View.ViewOrigin) > FMath::Square(ViewRange) ||
        View.ViewOrigin.Z <= Bounds.GetCenter().Z)
    {
        Material->SetScalarParameterValue(TEXT("NearbyReflectionEnabled"), 0.f);
        UntilRefresh = 0.f;
        return;
    }
    const FIntRect Rect = View.GetConstrainedViewRect();
    if (Rect.Width() <= 0 || Rect.Height() <= 0) return;
    const int32 W = FMath::Clamp(Resolution, 64, 1024);
    const int32 H = FMath::Clamp(FMath::RoundToInt(double(W)*Rect.Height()/Rect.Width()), 32, 2048);
    if (!Target || Target->SizeX != W || Target->SizeY != H)
    {
        Target = NewObject<UTextureRenderTarget2D>(this);
        Target->ClearColor = FLinearColor(0, 0, 0, 1);
        Target->InitCustomFormat(W, H, PF_FloatRGBA, true);
        Capture->TextureTarget = Target;
        Material->SetTextureParameterValue(TEXT("NearbyReflection"), Target);
    }
    UntilRefresh -= DeltaSeconds;
    if (UntilRefresh <= 0.f)
    {
        RefreshObjects(Bounds);
        UntilRefresh = .35f;
    }
    if (Capture->ShowOnlyComponents.IsEmpty())
    {
        Material->SetScalarParameterValue(TEXT("NearbyReflectionEnabled"), 0.f);
        return;
    }
    FVector Location = View.ViewOrigin;
    Location.Z = 2*Bounds.GetCenter().Z - Location.Z;
    const FRotator Camera = PC->PlayerCameraManager->GetCameraRotation();
    Capture->SetWorldLocationAndRotation(Location, FRotator(-Camera.Pitch, Camera.Yaw, -Camera.Roll));
    Capture->CustomProjectionMatrix = WaterReflectionProjection(
        View.ProjectionMatrix, Capture->GetComponentQuat(), Bounds.GetCenter().Z - Location.Z);
    Capture->CaptureSceneDeferred();
    Material->SetScalarParameterValue(TEXT("NearbyReflectionEnabled"), 1.f);
}

void ANearbyWaterReflection::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(Surface) && Surface->GetMaterial(0) == Material) Surface->SetMaterial(0, OriginalMaterial);
    Super::EndPlay(Reason);
}
