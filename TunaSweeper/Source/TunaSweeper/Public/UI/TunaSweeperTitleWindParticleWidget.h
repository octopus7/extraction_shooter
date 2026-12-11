#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "TunaSweeperTitleWindParticleWidget.generated.h"

class UTexture2D;

UCLASS()
class TUNASWEEPER_API UTunaSweeperTitleWindParticleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetCursorSurface(UWidget* Surface) { CursorSurface = Surface; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	friend class FTitleScreenAssetTest;
	friend class FTitleLeafInput;
	TSharedPtr<class IInputProcessor> LeafInput;
	struct FLeaf
	{
		FVector2f Origin;
		FVector2f Drift;
		float Age;
		float Lifetime;
		float Length;
		float Phase;
		float RollRate;
		float PitchRate;
		FVector2f BurstVelocity = FVector2f::ZeroVector;
		float BurstRoll = 0.f;
		float BurstYaw = 0.f;
	};
	static float BurstTravelTime(float Age);
	static float EmissionRate(float Speed);
	void Burst(FVector2f Position);
	void SpawnLeaf(FVector2f Position);
	void UpdateLeaves(FVector2f PointerPosition, float DeltaSeconds, bool bEmit = true, float Aspect = 1.f);
	TOptional<FVector2f> PreviousPointer;
	float PointerSpeed = 0.f;
	int32 PaintLeaves(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer) const;
	TWeakObjectPtr<UWidget> CursorSurface;
	TArray<FLeaf> Leaves;
	FRandomStream LeafRandom{13829};
	float NextLeaf = 0.f;
	float FanPosition = .5f;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> LeafTexture;
	FSlateBrush LeafBrush;

	void EnsureParticleTexture();

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ParticleTexture;

	FSlateBrush ParticleBrush;
	float AnimationSeconds = 0.0f;
};
