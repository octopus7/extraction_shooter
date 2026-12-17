#if WITH_DEV_AUTOMATION_TESTS

#include "Character/TunaSweeperOutfitCatalog.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Component/TunaSweeperOutfitComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Interaction/TunaSweeperWardrobeActor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodySetup.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunaSweeperWardrobeAssetTest,
	"TunaSweeper.Wardrobe.Assets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunaSweeperWardrobeAssetTest::RunTest(const FString&)
{
	auto* Catalog = LoadObject<UTunaSweeperOutfitCatalog>(nullptr,
		TEXT("/Game/Characters/Player/LunaMk2/Outfits/DA_LunaMk2_Outfits.DA_LunaMk2_Outfits"));
	if (!TestNotNull(TEXT("Outfit catalog loads"), Catalog)) return false;
	const FName ExpectedIds[] = {TEXT("Maid"), TEXT("SchoolUniform"), TEXT("MechanicOutfit"),
		TEXT("Sportswear"), TEXT("BunnyPajamas"), TEXT("AdventurerOutfit"), TEXT("Raincoat"), TEXT("SciFiSuit"),
		TEXT("SeaplanePilot"), TEXT("StarWitch"), TEXT("DeepSeaDiver")};
	if (!TestEqual(TEXT("All outfits are listed"), Catalog->Outfits.Num(), static_cast<int32>(UE_ARRAY_COUNT(ExpectedIds)))) return false;
	for (int32 Index = 0; Index < Catalog->Outfits.Num(); ++Index)
	{
		TestEqual(TEXT("The catalog preserves wardrobe order"), Catalog->Outfits[Index].OutfitId, ExpectedIds[Index]);
		TestNotNull(*ExpectedIds[Index].ToString(), Catalog->FindOutfit(ExpectedIds[Index]));
	}
	const auto* Raincoat = Catalog->FindOutfit(TEXT("Raincoat"));
	if (TestNotNull(TEXT("Raincoat catalog entry exists"), Raincoat))
	{
		TestEqual(TEXT("Raincoat uses its localized display key"), Raincoat->DisplayNameStringKey, FName(TEXT("ui.wardrobe.outfit.raincoat")));
		TestEqual(TEXT("Raincoat uses its authored masked body"), Raincoat->BodyMesh.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/Characters/Player/LunaMk2/Outfits/Raincoat/SKM_LunaMk2_Raincoat_Base")));
		TestEqual(TEXT("Raincoat uses its authored clothing"), Raincoat->ClothingMesh.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/Characters/Player/LunaMk2/Outfits/Raincoat/SKM_LunaMk2_Raincoat_Clothing")));
		TestEqual(TEXT("Raincoat uses its native transparent thumbnail"), Raincoat->Thumbnail.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/UI/Wardrobe/T_UIOutfit_Raincoat")));
	}
	const auto* SciFiSuit = Catalog->FindOutfit(TEXT("SciFiSuit"));
	if (TestNotNull(TEXT("Sci-fi suit catalog entry exists"), SciFiSuit))
	{
		TestEqual(TEXT("Sci-fi suit uses its localized display key"), SciFiSuit->DisplayNameStringKey, FName(TEXT("ui.wardrobe.outfit.scifi_suit")));
		TestEqual(TEXT("Sci-fi suit uses its authored masked body"), SciFiSuit->BodyMesh.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/Characters/Player/LunaMk2/Outfits/SciFiSuit/SKM_LunaMk2_SciFiSuit_Base")));
		TestEqual(TEXT("Sci-fi suit uses its authored clothing"), SciFiSuit->ClothingMesh.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/Characters/Player/LunaMk2/Outfits/SciFiSuit/SKM_LunaMk2_SciFiSuit_Clothing")));
		TestEqual(TEXT("Sci-fi suit uses its native transparent thumbnail"), SciFiSuit->Thumbnail.ToSoftObjectPath().GetLongPackageName(),
			FString(TEXT("/Game/UI/Wardrobe/T_UIOutfit_SciFiSuit")));
	}
	auto* Original = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Player/LunaMk2/SKM_LunaMk2.SKM_LunaMk2"));
	if (!TestNotNull(TEXT("Original character remains available"), Original)) return false;
	const auto CheckBody = [this](const USkeletalMesh& Body)
	{
		const auto& Slots = Body.GetMaterials();
		TestTrue(Body.GetName() + TEXT(" contains only the body material"),
			Slots.Num() == 1 && Slots[0].MaterialSlotName == TEXT("M_Luna") && Slots[0].MaterialInterface);
	};
	CheckBody(*Original);
	TestEqual(TEXT("The original body retains all bones"), Original->GetRefSkeleton().GetRawBoneNum(), 130);
	auto* Face = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Player/LunaMk2/SKM_LunaFace.SKM_LunaFace"));
	if (!TestNotNull(TEXT("Luna's shared head loads"), Face)) return false;
	TestEqual(TEXT("The head has a single morph target"), Face->GetMorphTargets().Num(), 1);
	TestNotNull(TEXT("ClosedEye drives both eyelids"), Face->FindMorphTarget(TEXT("ClosedEye")));
	const auto& HeadSlots = Face->GetMaterials();
	TestEqual(TEXT("The shared head has exactly three material slots"), HeadSlots.Num(), 3);
	const auto* HeadData = Face->GetResourceForRendering();
	if (!TestTrue(TEXT("Shared head has renderable LOD 0"), HeadData && HeadData->LODRenderData.IsValidIndex(0) && Face->GetLODInfo(0))) return false;
	const auto& Sections = HeadData->LODRenderData[0].RenderSections;
	const auto& Remap = Face->GetLODInfo(0)->LODMaterialMap;
	TSet<int32> VisibleSlots;
	for (int32 Index = 0; Index < Sections.Num(); ++Index)
	{
		const auto& Section = Sections[Index];
		if (Section.bDisabled || !Section.NumTriangles) continue;
		VisibleSlots.Add(Remap.IsValidIndex(Index) && HeadSlots.IsValidIndex(Remap[Index]) ? Remap[Index] : Section.MaterialIndex);
	}
	for (const FName Slot : TArray<FName>{TEXT("M_Luna_Head"), TEXT("M_Luna_Iris"), TEXT("M_Luna_Tails")})
	{
		const int32 Index = HeadSlots.IndexOfByPredicate(
			[Slot](const FSkeletalMaterial& Material) { return Material.MaterialSlotName == Slot; });
		if (!TestTrue(Slot.ToString() + TEXT(" has visible triangles"), HeadSlots.IsValidIndex(Index) && VisibleSlots.Contains(Index))) continue;
		const auto* Material = HeadSlots[Index].MaterialInterface.Get();
		if (TestNotNull(*Slot.ToString(), Material))
			TestEqual(Slot.ToString() + TEXT(" uses the intended material"), Material->GetFName(),
				Slot == TEXT("M_Luna_Tails") ? FName(TEXT("M_Luna_Head")) : Slot);
	}
	// The wardrobe captures just one frame in a separate scene with no streaming view.
	for (const TCHAR* Map : {TEXT("Head_BaseColor"), TEXT("Head_Normal"), TEXT("Head_ORM"), TEXT("Iris")})
	{
		const FString Path = FString(TEXT("/Game/Characters/Player/LunaMk2/Portrait/T_Luna_")) + Map;
		auto* Texture = LoadObject<UTexture2D>(nullptr, *Path);
		if (TestNotNull(*Path, Texture))
			TestTrue(Path + TEXT(" is resident for the first wardrobe capture"), Texture->NeverStream != 0);
	}
	TSet<FName> Seen;
	for (const FTunaSweeperOutfitDefinition& Outfit : Catalog->Outfits)
	{
		TestFalse(TEXT("Outfit IDs are unique"), Seen.Contains(Outfit.OutfitId));
		Seen.Add(Outfit.OutfitId);
		TestTrue(TEXT("Outfit ID is supported"), TunaSweeperOutfits::IsSupportedOutfitId(Outfit.OutfitId));
		TestFalse(TEXT("Display name uses a string key"), Outfit.DisplayNameStringKey.IsNone());
		auto* Texture = Outfit.Thumbnail.LoadSynchronous();
		if (TestNotNull(TEXT("Outfit has an imported UI image"), Texture))
		{
			TestEqual(TEXT("Imported garment icons are square"), Texture->Source.GetSizeX(), Texture->Source.GetSizeY());
			TestTrue(TEXT("Garment icons retain high-resolution source art"), Texture->Source.GetSizeX() >= 1024);
			TestEqual(TEXT("UI texture group"), Texture->LODGroup, TEXTUREGROUP_UI);
			TestFalse(TEXT("Transparent alpha is retained"), Texture->CompressionNoAlpha);
			TArray64<uint8> SourcePixels;
			if (TestTrue(TEXT("Imported RGBA source pixels are readable"),
				Texture->Source.GetFormat() == TSF_BGRA8 && Texture->Source.GetMipData(SourcePixels, 0)))
			{
				bool bTransparent = false, bOpaque = false;
				for (int64 Pixel = 3; Pixel < SourcePixels.Num(); Pixel += 4)
				{
					bTransparent |= SourcePixels[Pixel] == 0;
					bOpaque |= SourcePixels[Pixel] > 200;
				}
				TestTrue(TEXT("Thumbnail retains both transparent background and visible subject"), bTransparent && bOpaque);
			}
		}
		USkeletalMesh* Base = Outfit.BodyMesh.LoadSynchronous();
		if (Base) CheckBody(*Base);
		for (USkeletalMesh* Mesh : {Base, Outfit.ClothingMesh.LoadSynchronous()})
		{
			if (!TestNotNull(TEXT("Both the masked body and clothing are present"), Mesh)) continue;
			TestEqual(TEXT("Original skeleton is reused"), Mesh->GetSkeleton(), Original->GetSkeleton());
			const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
			const FReferenceSkeleton& Expected = Original->GetRefSkeleton();
			if (!TestEqual(TEXT("All 130 skeleton bones are kept"), Ref.GetRawBoneNum(), Expected.GetRawBoneNum())) continue;
			for (int32 Bone = 0; Bone < Ref.GetRawBoneNum(); ++Bone)
			{
				TestEqual(TEXT("Bone order is compatible"), Ref.GetBoneName(Bone), Expected.GetBoneName(Bone));
				TestEqual(TEXT("Bone hierarchy is compatible"), Ref.GetParentIndex(Bone), Expected.GetParentIndex(Bone));
				TestTrue(TEXT("Rest translation matches within 0.02 cm"),
					Ref.GetRefBonePose()[Bone].GetTranslation().Equals(Expected.GetRefBonePose()[Bone].GetTranslation(), 0.02f));
				TestTrue(TEXT("Rest rotation is compatible"),
					Ref.GetRefBonePose()[Bone].GetRotation().Equals(Expected.GetRefBonePose()[Bone].GetRotation(), 0.001f));
			}
			TestTrue(TEXT("Mesh uses character centimetres"), Mesh->GetBounds().BoxExtent.Z > 15 && Mesh->GetBounds().BoxExtent.Z < 120);
			for (const FSkeletalMaterial& Material : Mesh->GetMaterials())
				TestNotNull(TEXT("Every material slot is populated"), Material.MaterialInterface.Get());
		}
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); World->RemoveFromRoot(); };
	UClass* WardrobeClass = LoadClass<ATunaSweeperWardrobeActor>(nullptr, TEXT("/Game/Interaction/BP_Wardrobe.BP_Wardrobe_C"));
	if (!TestNotNull(TEXT("Placeable wardrobe blueprint loads"), WardrobeClass)) return false;
	auto* Wardrobe = World->SpawnActor<ATunaSweeperWardrobeActor>(WardrobeClass);
	auto* Visual = Wardrobe ? Wardrobe->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	if (!TestNotNull(TEXT("Wardrobe has a visible mesh"), Visual)) return false;
	UStaticMesh* Cabinet = Visual->GetStaticMesh();
	if (!TestNotNull(TEXT("Cabinet mesh is authored"), Cabinet)) return false;
	TestTrue(TEXT("Cabinet is full wardrobe height"), Cabinet->GetBounds().BoxExtent.Z > 85 && Cabinet->GetBounds().BoxExtent.Z < 110);
	TestTrue(TEXT("Wardrobe has simple blocking collision"), Cabinet->GetBodySetup() && Cabinet->GetBodySetup()->AggGeom.GetElementCount() > 0);
	TestTrue(TEXT("Wardrobe component uses natural scale"), Visual->GetRelativeScale3D().Equals(FVector::OneVector));

	if (FParse::Param(FCommandLine::Get(), TEXT("WardrobeMeshPreview")))
	{
		Wardrobe->SetActorHiddenInGame(true);
		UClass* PlayerClass = LoadClass<ATunaSweeperTopDownCharacter>(nullptr,
			TEXT("/Game/Characters/Player/BP_TunaSweeperPlayerCharacter.BP_TunaSweeperPlayerCharacter_C"));
		if (!TestNotNull(TEXT("Actual player blueprint loads for render"), PlayerClass)) return false;
		auto* Player = World->SpawnActor<ATunaSweeperTopDownCharacter>(PlayerClass);
		if (!TestNotNull(TEXT("Player spawns for wardrobe capture"), Player)) return false;
		USkeletalMeshComponent* FaceComponent = nullptr;
		for (auto* Component : TInlineComponentArray<USkeletalMeshComponent*>(Player))
		{
			if (Component->GetSkeletalMeshAsset() == Face) FaceComponent = Component;
		}
		if (!TestNotNull(TEXT("The player carries the same facial mesh as the wardrobe"), FaceComponent)) return false;
		// The test world has no environment lighting. Light the front and both sides of the player.
		auto AddLight = [World](FRotator Rotation, float Intensity)
		{
			auto* Actor = World->SpawnActor<AActor>();
			auto* Light = NewObject<UDirectionalLightComponent>(Actor);
			Actor->SetRootComponent(Light);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetWorldRotation(Rotation);
			Light->SetIntensity(Intensity);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		};
		AddLight(FRotator(-32, 150, 0), 3.3f);
		AddLight(FRotator(-12, -130, 0), 1.9f);
		AddLight(FRotator(-30, 10, 0), 2.1f);
		auto* CaptureActor = World->SpawnActor<AActor>();
		auto* Capture = NewObject<USceneCaptureComponent2D>(CaptureActor);
		CaptureActor->SetRootComponent(Capture); Capture->RegisterComponent();
		Capture->bCaptureEveryFrame = false; Capture->bCaptureOnMovement = false;
		Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Capture->ProjectionType = ECameraProjectionMode::Orthographic; Capture->OrthoWidth = 152;
		auto& Settings = Capture->PostProcessSettings;
		Settings.bOverride_AutoExposureMethod = Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Settings.AutoExposureMethod = AEM_Manual;
		Settings.AutoExposureApplyPhysicalCameraExposure = false;
		Settings.bOverride_AutoExposureBias = true;
		Settings.AutoExposureBias = 0.0f;
		Settings.bOverride_FilmGrainIntensity = true;
		Settings.FilmGrainIntensity = 0.0f;
		auto* Target = NewObject<UTextureRenderTarget2D>();
		Target->ClearColor = FLinearColor(0.12f,0.16f,0.2f); Target->InitAutoFormat(768,1024);
		Capture->TextureTarget = Target;
		// Keep the same scale and framing for every outfit, including the tallest hat.
		Capture->SetWorldLocation(FVector(460, 32, 37));
		Capture->SetWorldRotation((FVector(0,0,6) - Capture->GetComponentLocation()).Rotation());
		const FString Directory = FPaths::ProjectSavedDir() / TEXT("WardrobePreview");
		IFileManager::Get().MakeDirectory(*Directory,true);
		for (const FTunaSweeperOutfitDefinition& Outfit : Catalog->Outfits)
		{
			if (!TestTrue(*Outfit.OutfitId.ToString(), Player->GetOutfitComponent()->ApplyOutfit(Outfit))) continue;
			Player->GetMesh()->TickAnimation(0.0f,false); Player->GetMesh()->RefreshBoneTransforms();
			// Request the newly assigned materials before rendering the first frame of each outfit.
			World->SendAllEndOfFrameUpdates();
			UMaterialInterface::SubmitRemainingJobsForWorld(World);
			if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
			TestEqual(TEXT("Changing clothes keeps the facial mesh"), FaceComponent->GetSkeletalMeshAsset(), Face);
			for (USkeletalMeshComponent* Component : {Player->GetMesh(), Player->GetOutfitComponent()->GetClothingMesh(), FaceComponent})
			{
				for (UMaterialInterface* Material : Component->GetMaterials())
				{
					if (!TestNotNull(TEXT("Runtime material"), Material)) continue;
					Material->EnsureIsComplete();
					TestTrue(*Material->GetName(), Material->IsComplete());
				}
			}
			World->SendAllEndOfFrameUpdates(); FlushRenderingCommands(); Capture->CaptureScene(); FlushRenderingCommands();
			TArray<FColor> Pixels;
			if (!TestTrue(TEXT("Capture reads the complete render target"),
				Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels) && Pixels.Num() == 768 * 1024)) return false;
			// The empty test world renders black with slight dithering. Detect cropped hats and boots.
			const auto AtBorder = [](FColor Pixel) { return Pixel.R + Pixel.G + Pixel.B > 40; };
			TestFalse(FString::Printf(TEXT("%s fits the vertical frame"), *Outfit.OutfitId.ToString()),
				MakeArrayView(Pixels).Left(768 * 8).ContainsByPredicate(AtBorder) ||
				MakeArrayView(Pixels).Right(768 * 8).ContainsByPredicate(AtBorder));
			TArray64<uint8> Png; FImageUtils::PNGCompressImageArray(768,1024,Pixels,Png);
			TestTrue(TEXT("Runtime outfit preview writes"), FFileHelper::SaveArrayToFile(Png, *(Directory / (Outfit.OutfitId.ToString()+TEXT(".png")))));

			if (Outfit.OutfitId == TEXT("Maid"))
			{
				const FTransform FullLength = Capture->GetComponentTransform();
				const float Width = Capture->OrthoWidth;
				// The follower can use the full body's bounds. Frame from the animated eyes instead.
				const FVector Focus = (Player->GetMesh()->GetSocketLocation(TEXT("eye_l"))
					+ Player->GetMesh()->GetSocketLocation(TEXT("eye_r"))) * .5 - FVector(0, 0, 3);
				constexpr int32 PortraitWidth = 1344, PortraitHeight = 1120;
				auto* CloseUp = NewObject<UTextureRenderTarget2D>();
				CloseUp->InitAutoFormat(PortraitWidth, PortraitHeight);
				Capture->TextureTarget = CloseUp;
				Capture->OrthoWidth = 72;
				Capture->SetWorldLocation(Focus + FVector(460, 16, 12));
				Capture->SetWorldRotation((Focus - Capture->GetComponentLocation()).Rotation());
				TArray<TArray<FColor>> Expressions;
				auto Portrait = [&](const TCHAR* Name, float BlinkWeight)
				{
					FaceComponent->ClearMorphTargets();
					FaceComponent->SetMorphTarget(TEXT("ClosedEye"), BlinkWeight);
					if (FaceComponent->LeaderPoseComponent.IsValid()) FaceComponent->UpdateFollowerComponent();
					else FaceComponent->RefreshBoneTransforms();
					// Several readbacks run in one game frame. Each needs fresh GPU skinning data.
					FaceComponent->MarkRenderStateDirty();
					World->SendAllEndOfFrameUpdates();
					FlushRenderingCommands();
					Capture->CaptureScene();
					FlushRenderingCommands();
					TArray<FColor> Frame;
					if (!TestTrue(TEXT("Portrait readback"), CloseUp->GameThread_GetRenderTargetResource()->ReadPixels(Frame)
						&& Frame.Num() == PortraitWidth * PortraitHeight)) return;
					for (const TArray<FColor>& Previous : Expressions)
					{
						int32 Changed = 0;
						for (int32 I = 0; I < Frame.Num(); ++I)
							if (FMath::Abs(int32(Frame[I].R) - Previous[I].R) > 32) ++Changed;
						TestTrue(FString::Printf(TEXT("Distinct expression %s"), Name), Changed > 100);
					}
					Expressions.Add(Frame);
					TArray64<uint8> Image;
					FImageUtils::PNGCompressImageArray(PortraitWidth, PortraitHeight, Frame, Image);
					TestTrue(TEXT("Portrait saved"), FFileHelper::SaveArrayToFile(Image, *(Directory / (FString(Name) + TEXT(".png")))));
				};
				Portrait(TEXT("Portrait"), 0.0f);
				Portrait(TEXT("HalfBlink"), 0.5f);
				Portrait(TEXT("Blink"), 1.0f);
				FaceComponent->ClearMorphTargets();
				if (FaceComponent->LeaderPoseComponent.IsValid()) FaceComponent->UpdateFollowerComponent();
				else FaceComponent->RefreshBoneTransforms();
				Capture->TextureTarget = Target;
				Capture->OrthoWidth = Width;
				Capture->SetWorldTransform(FullLength);
			}
		}
	}
	return true;
}
#endif
