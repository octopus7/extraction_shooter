// Authored by gpt-6.3-astra with max reasoning effort.
#include "UI/Astra/WardrobeGPT63Astra.h"

#include "Animation/AnimSequence.h"
#include "Character/TunaSweeperOutfitCatalog.h"
#include "Character/TunaSweeperOutfitHead.h"
#include "Components/Button.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/ScrollBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/TunaSweeperGameInstance.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Player/TunaSweeperPlayerController.h"
#include "PreviewScene.h"
#include "RHIGlobals.h"
#include "Subsystem/TunaSweeperTextSubsystem.h"
#if WITH_EDITOR
#include "MaterialShared.h"
#include "SceneInterface.h"
#include "ShaderCore.h"
#endif

// Only this scene owns the components. There is no pawn, game instance or connection to the active level.
struct FWardrobePreview
{
	FPreviewScene Scene{FPreviewScene::ConstructionValues().SetEditor(false).SetTransactional(false)
		.SetCreateDefaultLighting(false).SetCreatePhysicsScene(false).SetForceMipsResident(false)};
	USkeletalMeshComponent* IdlePose = nullptr;
	UPoseableMeshComponent* Body = nullptr;
	USkeletalMeshComponent* Face = nullptr;
	USkeletalMeshComponent* Garment = nullptr;
	USceneCaptureComponent2D* Capture = nullptr;
	bool bPendingCapture = false;

	FWardrobePreview()
	{
		const auto AddLight = [this](const FRotator& Direction, FLinearColor Color, float Intensity)
		{
			auto* Light = NewObject<UDirectionalLightComponent>();
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetLightColor(Color);
			Light->SetIntensity(Intensity);
			Light->SetSpecularScale(.55f);
			Light->SetCastShadows(false);
			Scene.AddComponent(Light, FTransform(Direction));
		};
		AddLight(FRotator(-36, 145, 0), FLinearColor(1.f, .87f, .76f), 3.6f);
		AddLight(FRotator(-10, -130, 0), FLinearColor(.78f, .86f, 1.f), 1.9f);
		AddLight(FRotator(-30, 10, 0), FLinearColor(1.f, .76f, .5f), 2.5f);
		AddLight(FRotator(45, 165, 0), FLinearColor(1.f, .80f, .66f), .6f);

		IdlePose = NewObject<USkeletalMeshComponent>();
		IdlePose->SetVisibility(false);
		Body = NewObject<UPoseableMeshComponent>();
		Face = NewObject<USkeletalMeshComponent>();
		Garment = NewObject<USkeletalMeshComponent>();
		USkinnedMeshComponent* Meshes[] = {IdlePose, Body, Face, Garment};
		for (auto* Mesh : Meshes)
		{
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			Mesh->SetGenerateOverlapEvents(false);
			Mesh->SetForcedLOD(1);
			Mesh->bUseBoundsFromLeaderPoseComponent = false;
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Scene.AddComponent(Mesh, FTransform(FRotator(0, -90, 0)));
		}

		auto* Target = NewObject<UTextureRenderTarget2D>();
		Target->ClearColor = FLinearColor::Black; // SceneColorHDR stores the inverse of coverage.
		Target->bAutoGenerateMips = true;
		Target->Filter = TF_Trilinear;
		Target->InitCustomFormat(864, 1536, PF_FloatRGBA, true);
		Capture = NewObject<USceneCaptureComponent2D>();
		Capture->bCaptureEveryFrame = false;
		Capture->bCaptureOnMovement = false;
		Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
		Capture->TextureTarget = Target;
		Capture->ProjectionType = ECameraProjectionMode::Orthographic;
		Capture->OrthoWidth = 200.f * Target->SizeX / Target->SizeY;
		Capture->ShowFlags.SetFog(false);
		Capture->ShowFlags.SetAtmosphere(false);
		Capture->ShowFlags.SetMotionBlur(false);
		Capture->ShowFlags.SetEyeAdaptation(false);
		auto& Settings = Capture->PostProcessSettings;
		Settings.bOverride_AutoExposureMethod = Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Settings.AutoExposureMethod = AEM_Manual;
		Settings.AutoExposureApplyPhysicalCameraExposure = false;
		Settings.bOverride_AutoExposureBias = true;
		Settings.AutoExposureBias = 0.f;
		const FVector Focus(0, 0, 83);
		const FVector Camera(460, 85, 116);
		Scene.AddComponent(Capture, FTransform((Focus - Camera).Rotation(), Camera));
	}

	bool SetOutfit(const FTunaSweeperOutfitDefinition& Outfit)
	{
		auto* Base = Outfit.BodyMesh.LoadSynchronous();
		auto* Clothing = Outfit.ClothingMesh.LoadSynchronous();
		if (!Base || !Clothing || !Base->GetSkeleton() || Base->GetSkeleton() != Clothing->GetSkeleton()) return false;
		if (Base == Body->GetSkinnedAsset() && Clothing == Garment->GetSkeletalMeshAsset())
		{
			if (TunaSweeperOutfits::UpdateHeadVisibility(*Face, Outfit.OutfitId)) bPendingCapture = true;
			return true;
		}

		auto* Head = LoadObject<USkeletalMesh>(nullptr, TunaSweeperOutfits::SharedHeadPath);
		auto* Idle = LoadObject<UAnimSequence>(nullptr,
			TEXT("/Game/Characters/Player/LunaMk2/Animations/Unarmed/AS_Luna_Unarmed_Idle.AS_Luna_Unarmed_Idle"));
		if (!Head || !Idle || Idle->GetSkeleton() != Base->GetSkeleton()) return false;

		IdlePose->SetSkeletalMesh(Base);
		IdlePose->PlayAnimation(Idle, false);
		IdlePose->SetPosition(Idle->GetPlayLength() * .25f, false);
		IdlePose->TickAnimation(0.f, false);
		IdlePose->RefreshBoneTransforms();
		Body->SetSkinnedAssetAndUpdate(Base);
		Body->CopyPoseFromSkeletalComponent(IdlePose);
		// Give the coat and flared skirts room around the hands, only in this frozen pose.
		for (FName Arm : {FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r"))})
		{
			FTransform Joint = Body->GetBoneTransformByName(Arm, EBoneSpaces::WorldSpace);
			const double Angle = FMath::DegreesToRadians(16.0) * FMath::Sign(Joint.GetLocation().Y);
			Joint.SetRotation(FQuat(FVector::ForwardVector, Angle) * Joint.GetRotation());
			Body->SetBoneTransformByName(Arm, Joint, EBoneSpaces::WorldSpace);
		}
		Body->RefreshBoneTransforms();
		Face->SetSkeletalMesh(Head);
		Garment->SetSkeletalMesh(Clothing);
		for (auto* Follower : {Face, Garment})
		{
			Follower->SetLeaderPoseComponent(Body, true, false);
			Follower->UpdateFollowerComponent();
		}
		TunaSweeperOutfits::UpdateHeadVisibility(*Face, Outfit.OutfitId);
		bPendingCapture = true;
		return true;
	}

	bool CaptureWhenReady(UMaterialInterface* ImageMaterial)
	{
		if (!bPendingCapture) return true;
		// In cooked builds a primitive can be held back until its pipeline is ready. Never cache a partial figure.
		Scene.GetWorld()->SendAllEndOfFrameUpdates();
		if (Body->IsPSOPrecaching() || Face->IsPSOPrecaching() || Garment->IsPSOPrecaching()) return false;
#if WITH_EDITOR
		// The editor may defer compiling materials until their first draw. Queue missing shaders together
		// and leave the menu responsive while waiting for them. The next selection supersedes this one.
		bool bShadersReady = true;
		auto RequestShaders = [this, &bShadersReady](UMaterialInterface* Material)
		{
			auto* Resource = Material ? Material->GetMaterialResource(Scene.GetScene()->GetShaderPlatform()) : nullptr;
			if (Resource && !Resource->IsGameThreadShaderMapComplete())
			{
				Resource->SubmitCompileJobs_GameThread(EShaderCompileJobPriority::High);
				bShadersReady = false;
			}
		};
		RequestShaders(ImageMaterial);
		USkinnedMeshComponent* VisibleMeshes[] = {Body, Face, Garment};
		for (auto* Mesh : VisibleMeshes)
		{
			for (auto* Material : Mesh->GetMaterials()) RequestShaders(Material);
		}
		if (!bShadersReady) return false;
#endif
		Capture->CaptureScene();
		bPendingCapture = false;
		return true;
	}
};

#if WITH_EDITOR
namespace
{
	FText WardrobeDesignText(FName Key)
	{
		FText Value;
		GetDefault<UTunaSweeperTextSubsystem>()->TryGetTextByKey(Key, ETunaSweeperItemTextLanguage::Korean, Value);
		return Value;
	}
}
#endif

void UOutfitCardGPT63Astra::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	OutfitCardButton->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
	OutfitCardButton->OnHovered.AddDynamic(this, &ThisClass::HandleHovered);
	OutfitCardButton->OnUnhovered.AddDynamic(this, &ThisClass::HandleUnhovered);
}

void UOutfitCardGPT63Astra::NativePreConstruct()
{
	Super::NativePreConstruct();
#if WITH_EDITOR
	// Preview the card in isolation, before the wardrobe has provided a selection.
	if (IsDesignTime() && OutfitId.IsNone())
	{
		const auto* Catalog = GetDefault<UTunaSweeperGameInstance>()->GetOutfitCatalog();
		if (Catalog && !Catalog->Outfits.IsEmpty())
		{
			const auto& Outfit = Catalog->Outfits[0];
			ShowOutfit(Outfit.OutfitId, Outfit.Thumbnail.LoadSynchronous(), WardrobeDesignText(Outfit.DisplayNameStringKey),
				WardrobeDesignText(TEXT("ui.wardrobe.equipped")), true, true);
		}
	}
#endif
}

void UOutfitCardGPT63Astra::ShowOutfit(FName Id, UTexture2D* Icon, const FText& Label, const FText& Status,
	bool bSelected, bool bUnlocked)
{
	OutfitId = Id;
	OutfitCardName->SetText(Label);
	OutfitCardName->SetColorAndOpacity(bSelected ? FLinearColor(1.f, .68f, .22f) : FLinearColor(1.f, .91f, .77f));
	OutfitCardSelection->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	OutfitCardPortrait->SetBrushFromTexture(Icon);
	OutfitCardPortrait->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	OutfitCardPortrait->SetColorAndOpacity(bUnlocked || bSelected ? FLinearColor::White : FLinearColor(.55f, .59f, .62f, .85f));
	OutfitCardStatus->SetText(Status);
	OutfitCardBadgeFill->SetColorAndOpacity(bUnlocked ? FLinearColor(.36f, .90f, .71f) : FLinearColor(.81f, .73f, .62f));
	OutfitCardBadge->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UOutfitCardGPT63Astra::HandleClicked()
{
	OnSelected.ExecuteIfBound(OutfitId);
}

void UOutfitCardGPT63Astra::HandleHovered()
{
	OutfitCardPortrait->SetRenderScale(FVector2D(1.055, 1.055));
}

void UOutfitCardGPT63Astra::HandleUnhovered()
{
	OutfitCardPortrait->SetRenderScale(FVector2D::UnitVector);
}

TSubclassOf<UWardrobeGPT63Astra> UWardrobeGPT63Astra::LoadWidgetClass()
{
	return LoadClass<ThisClass>(nullptr, TEXT("/Game/UI/Wardrobe/WBP_Wardrobe_GPT63Astra.WBP_Wardrobe_GPT63Astra_C"));
}

void UWardrobeGPT63Astra::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Apply after the Widget Blueprint defaults, before the HUD requests Slate focus.
	SetIsFocusable(true);
	OnNativeVisibilityChanged.AddWeakLambda(this, [this](ESlateVisibility)
	{
		if (!IsVisible()) ReleasePreview();
	});
	WardrobeEquipButton->OnClicked.AddDynamic(this, &ThisClass::HandleEquip);
	WardrobeCloseButton->OnClicked.AddDynamic(this, &ThisClass::HandleClose);
	for (UWidget* Child : WardrobeOutfitGrid->GetAllChildren())
	{
		if (auto* Card = Cast<UOutfitCardGPT63Astra>(Child))
		{
			Card->OnSelected.BindUObject(this, &ThisClass::SelectOutfit);
		}
	}
}

void UWardrobeGPT63Astra::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (IsDesignTime())
	{
		RefreshWardrobe();
	}
}

void UWardrobeGPT63Astra::NativeConstruct()
{
	Super::NativeConstruct();
	if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
	{
		Game->OnOutfitChanged.AddUObject(this, &ThisClass::RefreshWardrobe);
		Game->OnOutfitUnlocksChanged.AddUObject(this, &ThisClass::RefreshWardrobe);
		Game->OnLanguageChanged.AddUObject(this, &ThisClass::RefreshWardrobe);
	}
	RefreshWardrobe();
}

void UWardrobeGPT63Astra::NativeDestruct()
{
	ReleasePreview();
	if (auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
	{
		Game->OnOutfitChanged.RemoveAll(this);
		Game->OnOutfitUnlocksChanged.RemoveAll(this);
		Game->OnLanguageChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UWardrobeGPT63Astra::OpenWardrobe()
{
	bApplyFailed = false;
	SelectedOutfitId = NAME_None;
	RefreshWardrobe();
	if (APlayerController* Player = GetOwningPlayer(); Player && Player->GetWorld() && Player->GetWorld()->GetGameViewport())
	{
		SetUserFocus(Player);
	}
}

void UWardrobeGPT63Astra::RefreshWardrobe()
{
	auto* Game = IsDesignTime() ? nullptr : GetGameInstance<UTunaSweeperGameInstance>();
	const auto* Catalog = Game ? Game->GetOutfitCatalog() : nullptr;
	FName EquippedId = Game ? Game->GetSelectedOutfitId() : NAME_None;
#if WITH_EDITOR
	// Give the designer real catalog entries without consulting a player's save.
	if (IsDesignTime())
	{
		Catalog = GetDefault<UTunaSweeperGameInstance>()->GetOutfitCatalog();
		if (Catalog && !Catalog->Outfits.IsEmpty())
		{
			EquippedId = Catalog->Outfits[0].OutfitId;
		}
	}
#endif
	const auto Text = [this, Game](FName Key)
	{
		if (Key.IsNone()) return FText::GetEmpty();
#if WITH_EDITOR
		if (IsDesignTime()) return WardrobeDesignText(Key);
#endif
		return Game ? Game->ResolveLocalizedText(Key, FText::GetEmpty()) : FText::GetEmpty();
	};
	WardrobeTitle->SetText(Text(TEXT("ui.wardrobe.title")));
	WardrobeSubtitle->SetText(Text(TEXT("ui.wardrobe.subtitle")));
	WardrobeCloseText->SetText(Text(TEXT("ui.wardrobe.close")));
	if (!Catalog || !Catalog->FindOutfit(SelectedOutfitId))
	{
		SelectedOutfitId = EquippedId;
	}

	// The card instances and their grid slots belong to the editable Widget Blueprint.
	for (int32 Index = 0; Index < WardrobeOutfitGrid->GetChildrenCount(); ++Index)
	{
		auto* Card = Cast<UOutfitCardGPT63Astra>(WardrobeOutfitGrid->GetChildAt(Index));
		if (!Card) continue;
		if (!Catalog || !Catalog->Outfits.IsValidIndex(Index))
		{
			Card->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const auto& Outfit = Catalog->Outfits[Index];
		const bool bUnlocked = !Game || Game->IsOutfitUnlocked(Outfit.OutfitId);
		const FText Badge = !bUnlocked ? Text(TEXT("ui.wardrobe.locked"))
			: Outfit.OutfitId == EquippedId ? Text(TEXT("ui.wardrobe.equipped")) : FText::GetEmpty();
		Card->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Card->ShowOutfit(Outfit.OutfitId, Outfit.Thumbnail.LoadSynchronous(), Text(Outfit.DisplayNameStringKey),
			Badge, Outfit.OutfitId == SelectedOutfitId, bUnlocked);
	}

	const auto* Selected = Catalog ? Catalog->FindOutfit(SelectedOutfitId) : nullptr;
	RefreshPreview(Selected);
	const bool bUnlocked = Selected && (!Game || Game->IsOutfitUnlocked(SelectedOutfitId));
	const bool bEquipped = Selected && SelectedOutfitId == EquippedId;
	WardrobeSelectedName->SetText(Selected ? Text(Selected->DisplayNameStringKey) : FText::GetEmpty());
	const FName Status = bApplyFailed ? FName(TEXT("ui.wardrobe.apply_failed"))
		: !Selected ? FName(TEXT("ui.wardrobe.unavailable"))
		: !bUnlocked ? FName(TEXT("ui.wardrobe.locked_hint"))
		: bEquipped ? FName(TEXT("ui.wardrobe.equipped")) : NAME_None;
	WardrobeStatus->SetText(Text(Status));
	WardrobeStatus->SetColorAndOpacity(bApplyFailed ? FLinearColor(1.f, .35f, .2f) : FLinearColor(.46f, .93f, .78f));
	WardrobeEquipText->SetText(Text(Selected && !bUnlocked ? TEXT("ui.wardrobe.locked") : TEXT("ui.wardrobe.equip")));
	WardrobeEquipButton->SetIsEnabled(bUnlocked && !bEquipped);
}

void UWardrobeGPT63Astra::RefreshPreview(const FTunaSweeperOutfitDefinition* Outfit)
{
	if (!Outfit || IsDesignTime() || !IsVisible() || !FApp::CanEverRender() || GUsingNullRHI)
	{
		ReleasePreview();
		return;
	}
	auto* Material = WardrobePreviewImage->GetDynamicMaterial();
	if (!Preview) Preview = MakeShared<FWardrobePreview>();
	if (!Material || !Preview->SetOutfit(*Outfit))
	{
		ReleasePreview();
		return;
	}
	Material->SetTextureParameterValue(TEXT("Portrait"), Preview->Capture->TextureTarget);
	WardrobePreviewImage->SetVisibility(Preview->CaptureWhenReady(Material) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void UWardrobeGPT63Astra::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (Preview && Preview->bPendingCapture && Preview->CaptureWhenReady(WardrobePreviewImage->GetDynamicMaterial()))
	{
		WardrobePreviewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UWardrobeGPT63Astra::ReleasePreview()
{
	if (!Preview) return;
	WardrobePreviewImage->SetVisibility(ESlateVisibility::Hidden);
	if (auto* Material = Cast<UMaterialInstanceDynamic>(WardrobePreviewImage->GetBrush().GetResourceObject()))
	{
		Material->ClearParameterValues();
	}
	Preview.Reset();
}

void UWardrobeGPT63Astra::SelectOutfit(FName Id)
{
	SelectedOutfitId = Id;
	bApplyFailed = false;
	RefreshWardrobe();
}

void UWardrobeGPT63Astra::HandleEquip()
{
	if (!WardrobeEquipButton->GetIsEnabled()) return;
	auto* Controller = Cast<ATunaSweeperPlayerController>(GetOwningPlayer());
	bApplyFailed = !Controller || !Controller->TryEquipWardrobeOutfit(SelectedOutfitId);
	RefreshWardrobe();
}

void UWardrobeGPT63Astra::HandleClose()
{
	if (auto* Controller = Cast<ATunaSweeperPlayerController>(GetOwningPlayer()))
	{
		Controller->CloseWardrobePanel();
	}
}

bool UWardrobeGPT63Astra::NavigateOutfits(EUINavigation Direction)
{
	const bool bVertical = Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	const bool bPrevious = Direction == EUINavigation::Left || Direction == EUINavigation::Previous;
	if (!bVertical && !bPrevious && Direction != EUINavigation::Right && Direction != EUINavigation::Next) return false;

	const int32 Count = WardrobeOutfitGrid->GetChildrenCount();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const auto* Current = Cast<UOutfitCardGPT63Astra>(WardrobeOutfitGrid->GetChildAt(Index));
		if (!Current || Current->GetOutfitId() != SelectedOutfitId) continue;
		const int32 Column = CastChecked<UUniformGridSlot>(Current->Slot)->GetColumn();
		const int32 Step = bPrevious || Direction == EUINavigation::Up ? -1 : 1;
		for (int32 Offset = 1; Offset < Count; ++Offset)
		{
			auto* Card = Cast<UOutfitCardGPT63Astra>(WardrobeOutfitGrid->GetChildAt((Index + Step * Offset + Count) % Count));
			if (!Card || !Card->IsVisible()) continue;
			if (bVertical && CastChecked<UUniformGridSlot>(Card->Slot)->GetColumn() != Column) continue;
			SelectOutfit(Card->GetOutfitId());
			if (auto* Scroll = Cast<UScrollBox>(WardrobeOutfitGrid->GetParent()))
			{
				Scroll->ScrollWidgetIntoView(Card, false);
			}
			break;
		}
		break;
	}
	return true;
}

FReply UWardrobeGPT63Astra::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const auto& Slate = FSlateApplication::Get();
	const FKey Key = Event.GetKey();
	const EUINavigation Direction = Key == EKeys::W ? EUINavigation::Up : Key == EKeys::S ? EUINavigation::Down
		: Key == EKeys::A ? EUINavigation::Left : Key == EKeys::D ? EUINavigation::Right : Slate.GetNavigationDirectionFromKey(Event);
	if (NavigateOutfits(Direction)) return FReply::Handled().SetUserFocus(TakeWidget());
	const EUINavigationAction Action = Slate.GetNavigationActionFromKey(Event);
	if (Action == EUINavigationAction::Back || Key == EKeys::Escape)
	{
		if (!Event.IsRepeat()) HandleClose();
		return FReply::Handled();
	}
	if (Action == EUINavigationAction::Accept)
	{
		if (!Event.IsRepeat()) HandleEquip();
		return FReply::Handled().SetUserFocus(TakeWidget());
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FNavigationReply UWardrobeGPT63Astra::NativeOnNavigation(const FGeometry& Geometry, const FNavigationEvent& Event,
	const FNavigationReply& DefaultReply)
{
	return NavigateOutfits(Event.GetNavigationType()) ? FNavigationReply::Stop()
		: Super::NativeOnNavigation(Geometry, Event, DefaultReply);
}

FReply UWardrobeGPT63Astra::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}
