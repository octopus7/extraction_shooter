#include "Interaction/LiftLaunchShot.h"
#include "Component/TunaSweeperOutfitComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SkeletalMeshRenderData.h"

void ALiftLaunchShot::PrepareSkirt(APawn* Passenger)
{
    const auto* Outfit = Passenger ? Passenger->FindComponentByClass<UTunaSweeperOutfitComponent>() : nullptr;
    if (!Outfit) return;
    const FName Id = Outfit->GetAppliedOutfitId();
    if (Id != TEXT("Maid") && Id != TEXT("SchoolUniform")) return;
    auto* Drape = (Id == TEXT("Maid") ? MaidDrape : UniformDrape).LoadSynchronous();
    if (!Drape || (Lap->GetStaticMesh() == Drape && Hem)) return;
    Lap->SetMaterial(0, nullptr);
    Lap->SetStaticMesh(Drape);
    Hem = Lap->CreateDynamicMaterialInstance(0);
    // Register the render proxy while selecting a destination. Only this camera can
    // see it, so the standing outfit stays intact and the first cut has its material.
    Lap->SetVisibility(Hem != nullptr);
}

void ALiftLaunchShot::FitSeatedSkirt(APawn* Passenger)
{
    auto* Outfit = Passenger ? Passenger->FindComponentByClass<UTunaSweeperOutfitComponent>() : nullptr;
    auto* Clothing = Outfit ? Outfit->GetClothingMesh() : nullptr;
    auto* Mesh = Clothing ? Clothing->GetSkeletalMeshAsset() : nullptr;
    if (!Mesh || !Clothing->IsVisible() || Clothing->bHiddenInGame) return;

    // The waist sits at the origin of the seated passenger. Only these two garments have
    // a dedicated, independently hideable cloth section and a corresponding seated cut.
    const FName OutfitId = Outfit->GetAppliedOutfitId();
    const bool bMaid = OutfitId == TEXT("Maid");
    if (!bMaid && OutfitId != TEXT("SchoolUniform")) return;
    SkirtSlot = Clothing->GetMaterialIndex(bMaid ? TEXT("M_Maid_Skirt") : TEXT("M_Uniform_Skirt"));
    const auto* Data = Mesh->GetResourceForRendering();
    if (SkirtSlot == INDEX_NONE || !Data) return;
    for (int32 LOD = 0; LOD < Data->LODRenderData.Num(); ++LOD)
    {
        if (!Clothing->IsMaterialSectionShown(SkirtSlot, LOD)) continue;
        const auto& Sections = Data->LODRenderData[LOD].RenderSections;
        const auto& Remap = Mesh->GetLODInfo(LOD)->LODMaterialMap;
        for (int32 Index = 0; Index < Sections.Num(); ++Index)
        {
            const int32 Slot = Remap.IsValidIndex(Index) && Remap[Index] != INDEX_NONE
                ? Remap[Index] : Sections[Index].MaterialIndex;
            if (Slot == SkirtSlot)
            {
                CoveredSections.Emplace(LOD, Index);
                break;
            }
        }
    }
    if (CoveredSections.IsEmpty()) return;
    PrepareSkirt(Passenger);
    if (!Hem || Lap->GetStaticMesh() != (bMaid ? MaidDrape.Get() : UniformDrape.Get()) ||
        !Lap->AttachToComponent(Passenger->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale)) return;

    Garment = Clothing;
    GarmentAsset = Mesh;
    bResumeCloth = !Clothing->IsClothingSimulationSuspended();
    if (bResumeCloth) Clothing->SuspendClothingSimulation();
    for (const auto& Section : CoveredSections)
        Clothing->ShowMaterialSection(SkirtSlot, Section.Y, false, Section.X);
}

void ALiftLaunchShot::RestoreSkirt()
{
    auto* Clothing = Garment.Get();
    if (!Clothing) return;
    if (Clothing->GetSkeletalMeshAsset() == GarmentAsset.Get())
    {
        for (const auto& Section : CoveredSections)
            Clothing->ShowMaterialSection(SkirtSlot, Section.Y, true, Section.X);
    }
    if (bResumeCloth && Clothing->IsClothingSimulationSuspended())
    {
        Clothing->ResumeClothingSimulation();
        Clothing->ForceClothNextUpdateTeleportAndReset();
    }
    Garment.Reset();
}

void ALiftLaunchShot::AnimateHem(float Time)
{
    if (!Hem) return;
    using namespace LiftLaunch;
    // UV1 carries a travelling ripple and UV2 the free hem's weight. The waistband is fixed.
    const float Spin = FMath::SmoothStep(EnterShaft, Surge, Time);
    const float Release = FMath::SmoothStep(Fire, Fire + .16f, Time);
    const float Ripple = .065f + .16f * Spin + .13f * Release;
    const float Phase = 7.f * Time + 6.f * Spin + 6.f * Release;
    auto Pulse = [Time](float At, float Strength)
    {
        const float Age = FMath::Max(0.f, Time - At);
        return Strength * FMath::Sin(Age * 19.f) * FMath::Exp(-Age * 4.f);
    };
    const float Rise = Pulse(Surge, .52f) - Pulse(Fire, .45f) + Pulse(Fire + .17f, .86f) + .26f * Release;
    Hem->SetVectorParameterValue(TEXT("HemMotion"), FLinearColor(Ripple * FMath::Cos(Phase), Ripple * FMath::Sin(Phase), Rise));
}
