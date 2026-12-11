#include "TunaSweeperIntroMenuWidgetShared.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Title/TitleTransfer.h"
#include "UnrealClient.h"

namespace
{
	// Keep only a small, opaque, low-pass filtered copy. No live UMG background blur.
	UTexture2D* MakeTitleBackdrop(FViewport& Viewport)
	{
		const FIntPoint Size = Viewport.GetSizeXY();
		TArray<FColor> Pixels;
		if (Size.X <= 0 || Size.Y <= 0 || !Viewport.ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y)
			return nullptr;

		const int32 W = 128, H = FMath::Clamp(FMath::RoundToInt(float(W) * Size.Y / Size.X), 32, 256);
		TArray<FLinearColor> Small, Temp;
		Small.SetNumUninitialized(W * H);
		Temp.SetNumUninitialized(W * H);
		for (int32 Y = 0; Y < H; ++Y)
		for (int32 X = 0; X < W; ++X)
		{
			FLinearColor Sum = FLinearColor::Black;
			for (int32 J = 0; J < 4; ++J)
			for (int32 I = 0; I < 4; ++I)
			{
				const int32 U = (8 * X + 2 * I + 1) * Size.X / (8 * W);
				const int32 V = (8 * Y + 2 * J + 1) * Size.Y / (8 * H);
				Sum += FLinearColor::FromSRGBColor(Pixels[V * Size.X + U]);
			}
			Small[Y * W + X] = Sum / 16.f;
		}
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			for (int32 Y = 0; Y < H; ++Y)
			for (int32 X = 0; X < W; ++X)
			{
				FLinearColor Sum = FLinearColor::Black;
				for (int32 K = -2; K <= 2; ++K)
				{
					const int32 U = Pass % 2 ? X : FMath::Clamp(X + K, 0, W - 1);
					const int32 V = Pass % 2 ? FMath::Clamp(Y + K, 0, H - 1) : Y;
					Sum += Small[V * W + U];
				}
				Temp[Y * W + X] = Sum / 5.f;
			}
			Swap(Small, Temp);
		}
		Pixels.SetNum(W * H, EAllowShrinking::No);
		for (int32 I = 0; I < Pixels.Num(); ++I)
		{
			const FLinearColor Color = Small[I] * .46f + FLinearColor(.003f, .011f, .010f);
			Pixels[I] = Color.ToFColorSRGB();
			Pixels[I].A = 255;
		}
		UTexture2D* Texture = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8, NAME_None,
			TArrayView64<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), W * H * sizeof(FColor)));
		if (Texture)
		{
			Texture->LODGroup = TEXTUREGROUP_UI;
			Texture->Filter = TF_Bilinear;
			Texture->AddressX = Texture->AddressY = TA_Clamp;
			Texture->UpdateResource();
		}
		return Texture;
	}
}

void UTunaSweeperIntroMenuWidget::BeginTitleSnapshot()
{
	if (bPauseSettingsMode || bDifficultyAdjustmentMode || !TitleSnapshot || SnapshotViewport.IsValid()) return;
	TitleSnapshot->SetVisibility(ESlateVisibility::HitTestInvisible);
	TitleSnapshot->SetColorAndOpacity(FLinearColor(.009f, .028f, .027f));
	UGameViewportClient* Client = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	APlayerController* Player = GetOwningPlayer();
	if (!Client || !Client->Viewport || !Player || Client->bDisableWorldRendering) return;

	SnapshotViewport = Client;
	SnapshotPlayer = Player;
	// The forest itself receives transfer light, even when the body is hidden.
	if (auto* Transfer = Player->FindComponentByClass<UTitleTransfer>())
		Transfer->SetCapturingBackdrop(true);
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
		if (!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Game/TitleScene/Character/"))) continue;

		// The blinking face is a separate skeletal actor attached to the title body.
		TArray<AActor*> Parts;
		It->GetAttachedActors(Parts);
		Parts.Add(*It);
		for (AActor* Part : Parts)
		{
			if (!Part || Player->HiddenActors.Contains(Part)) continue;
			SnapshotHiddenActors.Add(Part);
			Player->HiddenActors.Add(Part);
		}
	}
	// The next scene draw includes the visibility change and precedes Slate composition.
	SnapshotDrawHandle = Client->OnDrawn().AddUObject(this, &ThisClass::CaptureTitleSnapshot);
}

void UTunaSweeperIntroMenuWidget::RestoreSnapshotActors()
{
	if (APlayerController* Player = SnapshotPlayer.Get())
	{
		if (auto* Transfer = Player->FindComponentByClass<UTitleTransfer>())
			Transfer->SetCapturingBackdrop(false);
		for (const auto& Actor : SnapshotHiddenActors)
			if (Actor.IsValid()) Player->HiddenActors.RemoveSingle(Actor.Get());
	}
	SnapshotHiddenActors.Reset();
	SnapshotPlayer.Reset();
}

void UTunaSweeperIntroMenuWidget::CaptureTitleSnapshot()
{
	UGameViewportClient* Client = SnapshotViewport.Get();
	if (!Client) return;
	Client->OnDrawn().Remove(SnapshotDrawHandle);
	SnapshotDrawHandle.Reset();
	RestoreSnapshotActors();
	if (!Client->Viewport || Client->bDisableWorldRendering) return;
	if (UTexture2D* Texture = MakeTitleBackdrop(*Client->Viewport))
	{
		TitleSnapshot->SetBrushFromTexture(Texture);
		TitleSnapshot->SetColorAndOpacity(FLinearColor::White);
	}
	Client->bDisableWorldRendering = true;
	bOwnsRenderSuppression = true;
}

void UTunaSweeperIntroMenuWidget::ReleaseTitleSnapshot()
{
	if (UGameViewportClient* Client = SnapshotViewport.Get())
	{
		if (SnapshotDrawHandle.IsValid()) Client->OnDrawn().Remove(SnapshotDrawHandle);
		if (bOwnsRenderSuppression) Client->bDisableWorldRendering = false;
	}
	RestoreSnapshotActors();
	SnapshotDrawHandle.Reset();
	SnapshotViewport.Reset();
	bOwnsRenderSuppression = false;
	if (TitleSnapshot)
	{
		TitleSnapshot->SetVisibility(ESlateVisibility::Collapsed);
		TitleSnapshot->SetBrush(FSlateBrush());
	}
}
