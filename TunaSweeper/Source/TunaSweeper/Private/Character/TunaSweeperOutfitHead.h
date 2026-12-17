#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace TunaSweeperOutfits
{
    inline constexpr TCHAR SharedHeadPath[] = TEXT("/Game/Characters/Player/LunaMk2/SKM_LunaFace.SKM_LunaFace");

    inline bool UpdateHeadVisibility(USkeletalMeshComponent& Head, FName OutfitId)
    {
        // The bows and tails share the head material. Only their slot is covered by the hood.
        const int32 Tails = Head.GetMaterialIndex(TEXT("M_Luna_Tails"));
        if (Tails == INDEX_NONE) return false;
        const bool bShowTails = OutfitId != TEXT("BunnyPajamas");
        bool bChanged = false;
        const int32 NumLODs = Head.GetSkeletalMeshAsset()->GetLODNum();
        for (int32 LOD = 0; LOD < NumLODs; ++LOD)
        {
            if (Head.IsMaterialSectionShown(Tails, LOD) == bShowTails) continue;
            // The slot is already resolved. A section index would remap it through LODMaterialMap.
            Head.ShowMaterialSection(Tails, INDEX_NONE, bShowTails, LOD);
            bChanged = true;
        }
        return bChanged;
    }
}
