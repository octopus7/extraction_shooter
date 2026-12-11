#include "UI/TunaSweeperTitleWindParticleWidget.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "UI/TitleMouseRecorder.h"

class FTitleLeafInput final : public IInputProcessor
{
public:
	explicit FTitleLeafInput(UTunaSweeperTitleWindParticleWidget* Widget) : Owner(Widget) {}
	virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override
	{
#if WITH_EDITOR
		if (Recorder.IsRecording() && !FTitleMouseRecorder::Enabled()) Recorder.Stop();
#endif
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& App, const FPointerEvent& Event) override
	{
		Observe(App, Event, true, false);
		return false;
	}
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& App, const FPointerEvent& Event) override
	{
		return HandleMouseButtonDownEvent(App, Event);
	}
#if WITH_EDITOR
	virtual bool HandleMouseButtonUpEvent(FSlateApplication& App, const FPointerEvent& Event) override
	{
		if (FTitleMouseRecorder::Enabled()) Observe(App, Event, false, true);
		return false;
	}
	virtual bool HandleMouseMoveEvent(FSlateApplication& App, const FPointerEvent& Event) override
	{
		if (FTitleMouseRecorder::Enabled() && !Event.GetCursorDelta().IsNearlyZero()) Observe(App, Event, false, false);
		return false;
	}
	FTitleMouseRecorder Recorder;
#endif
private:
	void Observe(FSlateApplication& App, const FPointerEvent& Event, bool bDown, bool bUp)
	{
		auto* Widget = Owner.Get();
		if (!Widget || !Widget->CursorSurface.IsValid() || !Widget->CursorSurface->IsVisible()
			|| !Widget->IsVisible() || !App.IsActive() || Event.IsTouchEvent()) return;
		const FGeometry& Geometry = Widget->GetCachedGeometry();
		const FVector2f Size(Geometry.GetLocalSize());
		if (Size.X <= 0 || Size.Y <= 0 || !Geometry.IsUnderLocation(Event.GetScreenSpacePosition())) return;
		const auto Slate = Widget->GetCachedWidget();
		if (!Slate || App.FindWidgetWindow(Slate.ToSharedRef()) != App.GetActiveTopLevelWindow()) return;
		const FVector2f Position = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) / Size;
#if WITH_EDITOR
		if (Widget->GetWorld() && Widget->GetWorld()->WorldType == EWorldType::PIE && FTitleMouseRecorder::Enabled()
			&& Recorder.Sample(Position, Event.GetEffectingButton(), bDown, bUp)) return;
#endif
		if (bDown) Widget->Burst(Position);
	}
	TWeakObjectPtr<UTunaSweeperTitleWindParticleWidget> Owner;
};

namespace TunaSweeperTitleWindParticles
{
	constexpr int32 ParticleCount = 48;
	constexpr int32 ParticleTextureSize = 64;

	float Hash01(int32 Seed, float Salt)
	{
		return FMath::Frac(FMath::Sin((static_cast<float>(Seed) + 1.0f) * (12.9898f + Salt) + Salt * 78.233f) * 43758.5453f);
	}

	FLinearColor GetParticleColor(float Blend, float Alpha)
	{
		const FLinearColor Cyan(0.02f, 0.94f, 0.86f, Alpha);
		const FLinearColor Green(0.22f, 0.92f, 0.36f, Alpha);
		return FMath::Lerp(Cyan, Green, Blend);
	}
}

void UTunaSweeperTitleWindParticleWidget::NativeConstruct()
{
	Super::NativeConstruct();

	EnsureParticleTexture();
	LeafTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Title/T_CursorLeaf.T_CursorLeaf"));
	LeafBrush.SetResourceObject(LeafTexture);
	LeafBrush.DrawAs = ESlateBrushDrawType::Image;
	LeafBrush.ImageSize = FVector2D(135, 45);
	Leaves.Reset(48);
	PreviousPointer.Reset();
	PointerSpeed = 0.f;
	NextLeaf = 0.f;
	if (!LeafInput && FSlateApplication::IsInitialized())
	{
		LeafInput = MakeShared<FTitleLeafInput>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(LeafInput, 0);
	}
}

void UTunaSweeperTitleWindParticleWidget::NativeDestruct()
{
	if (LeafInput && FSlateApplication::IsInitialized())
		FSlateApplication::Get().UnregisterInputPreProcessor(LeafInput);
	LeafInput.Reset();
	Super::NativeDestruct();
}

void UTunaSweeperTitleWindParticleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	AnimationSeconds += FMath::Max(0.0f, InDeltaTime);
	const FVector2f Size(MyGeometry.GetLocalSize());
	if (LeafTexture && CursorSurface.IsValid() && CursorSurface->GetVisibility() == ESlateVisibility::Visible
		&& Size.X > 0 && Size.Y > 0 && FSlateApplication::IsInitialized())
	{
		const FVector2f PointerPosition(MyGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()));
		const bool bInside = PointerPosition.X >= 0 && PointerPosition.Y >= 0 && PointerPosition.X < Size.X && PointerPosition.Y < Size.Y;
		UpdateLeaves(PointerPosition / Size, InDeltaTime, bInside && FSlateApplication::Get().IsActive(), Size.X / Size.Y);
	}
	else
	{
		Leaves.Reset();
		PreviousPointer.Reset();
		PointerSpeed = 0.f;
		NextLeaf = 0.f;
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UTunaSweeperTitleWindParticleWidget::EnsureParticleTexture()
{
	if (ParticleTexture)
	{
		return;
	}

	constexpr int32 TextureSize = TunaSweeperTitleWindParticles::ParticleTextureSize;
	TArray<uint8> Pixels;
	Pixels.SetNumZeroed(TextureSize * TextureSize * 4);

	const FVector2f Center((TextureSize - 1) * 0.5f, (TextureSize - 1) * 0.5f);
	const float Radius = TextureSize * 0.5f;
	for (int32 Y = 0; Y < TextureSize; ++Y)
	{
		for (int32 X = 0; X < TextureSize; ++X)
		{
			const FVector2f PixelCenter(static_cast<float>(X), static_cast<float>(Y));
			const float NormalizedDistance = FVector2f::Distance(PixelCenter, Center) / Radius;
			const float Core = 1.0f - FMath::SmoothStep(0.12f, 0.96f, NormalizedDistance);
			const uint8 Alpha = static_cast<uint8>(FMath::Clamp(Core, 0.0f, 1.0f) * 255.0f);
			const int32 ByteIndex = (Y * TextureSize + X) * 4;
			Pixels[ByteIndex + 0] = 255;
			Pixels[ByteIndex + 1] = 255;
			Pixels[ByteIndex + 2] = 255;
			Pixels[ByteIndex + 3] = Alpha;
		}
	}

	ParticleTexture = UTexture2D::CreateTransient(TextureSize, TextureSize, PF_B8G8R8A8, TEXT("TunaSweeperTitleParticle"), Pixels);
	if (!ParticleTexture)
	{
		return;
	}

	ParticleTexture->CompressionSettings = TC_EditorIcon;
#if WITH_EDITORONLY_DATA
	ParticleTexture->MipGenSettings = TMGS_NoMipmaps;
#endif
	ParticleTexture->LODGroup = TEXTUREGROUP_UI;
	ParticleTexture->SRGB = true;
	ParticleTexture->NeverStream = true;
	ParticleTexture->Filter = TF_Bilinear;
	ParticleTexture->AddressX = TA_Clamp;
	ParticleTexture->AddressY = TA_Clamp;
	ParticleTexture->UpdateResource();

	ParticleBrush.DrawAs = ESlateBrushDrawType::Image;
	ParticleBrush.ImageSize = FVector2D(TextureSize, TextureSize);
	ParticleBrush.TintColor = FSlateColor(FLinearColor::White);
	ParticleBrush.SetResourceObject(ParticleTexture);
}

int32 UTunaSweeperTitleWindParticleWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayerId = Super::NativePaint(
		Args,
		AllottedGeometry,
		MyCullingRect,
		OutDrawElements,
		LayerId,
		InWidgetStyle,
		bParentEnabled);

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	if (LocalSize.X <= 1.0f || LocalSize.Y <= 1.0f)
	{
		return BaseLayerId;
	}
	if (!ParticleTexture)
	{
		return BaseLayerId;
	}

	for (int32 Index = 0; Index < TunaSweeperTitleWindParticles::ParticleCount; ++Index)
	{
		const float BaseX = TunaSweeperTitleWindParticles::Hash01(Index, 0.13f);
		const float BaseY = TunaSweeperTitleWindParticles::Hash01(Index, 1.71f);
		const float Speed = FMath::Lerp(0.018f, 0.048f, TunaSweeperTitleWindParticles::Hash01(Index, 2.31f));
		const float Depth = TunaSweeperTitleWindParticles::Hash01(Index, 3.37f);
		const float ParticleScale = FMath::Lerp(1.0f, 5.0f, TunaSweeperTitleWindParticles::Hash01(Index, 5.17f));
		const float Travel = FMath::Frac(BaseX + AnimationSeconds * Speed);
		const float SwayPhase = AnimationSeconds * FMath::Lerp(0.7f, 1.65f, Depth) + BaseX * 2.0f * PI;
		const float Sway = FMath::Sin(SwayPhase) * FMath::Lerp(16.0f, 52.0f, Depth);

		const FVector2f Head(
			static_cast<float>(FMath::Lerp(-140.0, LocalSize.X + 140.0, Travel)),
			static_cast<float>(BaseY * LocalSize.Y + Sway - Travel * 110.0f));
		const float Diameter = FMath::Lerp(3.0f, 8.0f, Depth) * ParticleScale;
		const FVector2D ParticleSize(Diameter, Diameter);
		const FVector2D ParticlePosition(
			static_cast<double>(Head.X - Diameter * 0.5f),
			static_cast<double>(Head.Y - Diameter * 0.5f));

		const float Pulse = 0.60f + 0.40f * FMath::Sin(SwayPhase * 1.7f);
		const float Alpha = FMath::Lerp(0.16f, 0.42f, Depth) * Pulse;
		const FLinearColor ParticleColor = TunaSweeperTitleWindParticles::GetParticleColor(
			TunaSweeperTitleWindParticles::Hash01(Index, 4.03f),
			Alpha);

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			BaseLayerId + 1,
			AllottedGeometry.ToPaintGeometry(ParticleSize, FSlateLayoutTransform(ParticlePosition)),
			&ParticleBrush,
			ESlateDrawEffect::None,
			ParticleColor);
	}

	return PaintLeaves(AllottedGeometry, OutDrawElements, BaseLayerId + 1);
}

float UTunaSweeperTitleWindParticleWidget::EmissionRate(float Speed)
{
	// Speed in viewport heights per second.
	return .2f + .8f * FMath::SmoothStep(0.f, .6f, Speed) + .5f * FMath::SmoothStep(.6f, 2.f, Speed);
}

void UTunaSweeperTitleWindParticleWidget::UpdateLeaves(FVector2f PointerPosition, float DeltaSeconds, bool bEmit, float Aspect)
{
	for (FLeaf& Leaf : Leaves)
		Leaf.Age += DeltaSeconds;
	Leaves.RemoveAll([](const FLeaf& Leaf) { return Leaf.Age >= Leaf.Lifetime; });
	if (!bEmit)
	{
		PreviousPointer.Reset();
		PointerSpeed = 0.f;
		NextLeaf = 0.f;
		return;
	}

	if (PreviousPointer && DeltaSeconds > 0.f)
	{
		const FVector2f Delta = (PointerPosition - PreviousPointer.GetValue()) * FVector2f(Aspect, 1.f);
		const float Speed = FMath::Min(Delta.Size() / DeltaSeconds, 3.f);
		PointerSpeed = FMath::Lerp(PointerSpeed, Speed, 1.f - FMath::Exp(-DeltaSeconds / .075f));
	}
	PreviousPointer = PointerPosition;
	NextLeaf -= FMath::Min(DeltaSeconds, .1f) * EmissionRate(PointerSpeed);
	if (NextLeaf > 0.f) return;
	NextLeaf = FMath::Max(0.f, NextLeaf + float(LeafRandom.FRandRange(.125f, .185f)));
	SpawnLeaf(PointerPosition);
}

float UTunaSweeperTitleWindParticleWidget::BurstTravelTime(float Age)
{
	// Integral of extra velocity scaled by (1 - t / duration)^2.
	constexpr float Duration = .5f;
	const float Remaining = 1.f - FMath::Clamp(Age / Duration, 0.f, 1.f);
	return Duration / 3.f * (1.f - Remaining * Remaining * Remaining);
}

void UTunaSweeperTitleWindParticleWidget::Burst(FVector2f Position)
{
	// One second at the normal mean interval (155 ms), rounded to whole leaves.
	for (int32 Index = 0; Index < 6; ++Index)
	{
		SpawnLeaf(Position);
		FLeaf& Leaf = Leaves.Last();
		const float Angle = FMath::FRandRange(-PI, PI);
		const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		Leaf.BurstVelocity = Direction * FMath::FRandRange(.22f, .36f);
		Leaf.BurstRoll = FMath::FRandRange(-PI, PI);
		Leaf.BurstYaw = FMath::FRandRange(-PI, PI);
	}
}

void UTunaSweeperTitleWindParticleWidget::SpawnLeaf(FVector2f PointerPosition)
{
	if (Leaves.Num() >= 96) Leaves.RemoveAt(0, 1, EAllowShrinking::No);
	const auto SampleRange = [this](float MinValue, float MaxValue) { return float(LeafRandom.FRandRange(MinValue, MaxValue)); };
	// Step around the fan by a golden-angle fraction to separate successive launches.
	FanPosition = FMath::Frac(FanPosition + .381966f);
	const float Angle = FMath::DegreesToRadians(13.f + 63.f * FanPosition + SampleRange(-4.f, 4.f));
	const float Speed = SampleRange(.155f, .215f);
	Leaves.Add(FLeaf{
		PointerPosition, FVector2f(FMath::Cos(Angle), -FMath::Sin(Angle)) * Speed, 0.f,
		SampleRange(2.35f, 2.95f), SampleRange(.045f, .064f),
		SampleRange(0.f, 2.f * PI),
		SampleRange(2.6f, 4.9f) * (LeafRandom.FRand() < .5f ? 1.f : -1.f),
		SampleRange(1.5f, 3.4f)});
}

int32 UTunaSweeperTitleWindParticleWidget::PaintLeaves(
	const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer) const
{
	if (Leaves.IsEmpty() || !LeafTexture || !FSlateApplication::IsInitialized()) return Layer;
	const auto Renderer = FSlateApplication::Get().GetRenderer();
	if (!Renderer) return Layer;
	const FVector2f Size(Geometry.GetLocalSize());
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	constexpr int32 Steps = 10;
	constexpr int32 Rows = 4;
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	Vertices.Reserve(Leaves.Num() * (Steps + 1) * (Rows + 1));
	Indices.Reserve(Leaves.Num() * Steps * Rows * 6);
	const FLinearColor Colors[] = {
		FLinearColor(1.f, .51f, .025f), FLinearColor(.62f, 1.f, .035f),
		FLinearColor(.015f, .93f, .54f), FLinearColor(.015f, .74f, 1.f)
	};
	for (const FLeaf& Leaf : Leaves)
	{
		const float Age = Leaf.Age;
		const float Life = Age / Leaf.Lifetime;
		const float Phase = Leaf.Phase;
		const float Flutter = FMath::Sin(Phase + Age * 3.6f);
		const FVector2f Side(-Leaf.Drift.Y, Leaf.Drift.X);
		const FVector2f Center = Leaf.Origin * Size + Size.Y * (
			Leaf.Drift * (Age * (1.25f - .28f * Life) + .065f)
			+ Side * (.105f * (Flutter - FMath::Sin(Phase)))
			+ Leaf.BurstVelocity * BurstTravelTime(Age));
		const float Length = Leaf.Length * Size.Y;
		const float Stage = FMath::Clamp((Life - .16f) * 4.f, 0.f, 2.999f);
		const int32 Band = int32(Stage);
		FLinearColor Color = FMath::Lerp(Colors[Band], Colors[Band + 1], Stage - Band);
		Color.A = FMath::SmoothStep(0.f, .085f, Age) * (1.f - .33f * Life)
			* (1.f - FMath::SmoothStep(.63f, 1.f, Life));

		// Rotate a folded, bowed grid in leaf space before projecting into Slate.
		const float Roll = Leaf.BurstRoll + Age * Leaf.RollRate + .5f * FMath::Sin(Phase);
		const float Pitch = .85f * FMath::Sin(Phase + Age * Leaf.PitchRate);
		const float Yaw = Leaf.BurstYaw + FMath::Atan2(Leaf.Drift.Y, Leaf.Drift.X) + .74f * Flutter + .3f * FMath::Cos(Age * 2.f + Phase);
		const FQuat4f Rotation = FQuat4f(FVector3f::UpVector, Yaw)
			* FQuat4f(FVector3f::RightVector, Pitch) * FQuat4f(FVector3f::ForwardVector, Roll);
		const float Facing = FMath::Abs(Rotation.RotateVector(FVector3f::UpVector).Z);
		FLinearColor Halo = Color;
		Halo.A *= (.1f + .36f * Facing) * (1.f - Life);
		const FVector2D GlowSize(Length * 1.35f, Length * 1.35f);
		FSlateDrawElement::MakeBox(Elements, Layer + 1,
			Geometry.ToPaintGeometry(GlowSize, FSlateLayoutTransform(FVector2D(Center) - GlowSize * .5)),
			&ParticleBrush, ESlateDrawEffect::None, Halo);

		const SlateIndex Base = static_cast<SlateIndex>(Vertices.Num());
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float U = float(I) / Steps;
			const float X = U - .5f;
			const float Arc = 1.f - 4.f * X * X;
			for (int32 J = 0; J <= Rows; ++J)
			{
				const float V = float(J) / Rows;
				const float Y = V - .5f;
				const FVector3f Point(X, .69f * Y + .065f * Arc,
					(.105f + .032f * Flutter) * Arc - .17f * FMath::Abs(Y) + .22f * X * Y);
				const FVector3f Rotated = Rotation.RotateVector(Point);
				const FVector2f Pos = Center + Length * FVector2f(Rotated.X, Rotated.Y);
				const float Ridge = J == Rows / 2 ? 1.f : .03f;
				FLinearColor Tint = FMath::Lerp(Color, FLinearColor::White, Ridge * (.62f - .32f * Life));
				Tint.A = Color.A;
				Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Transform, Pos, FVector2f(U, V), Tint.ToFColor(true)));
				if (I < Steps && J < Rows)
				{
					const SlateIndex A = Base + I * (Rows + 1) + J;
					const SlateIndex B = A + Rows + 1;
					Indices.Append({ A, B, SlateIndex(A + 1), SlateIndex(A + 1), B, SlateIndex(B + 1) });
				}
			}
		}
	}
	FSlateDrawElement::MakeCustomVerts(Elements, Layer + 2, Renderer->GetResourceHandle(LeafBrush),
		Vertices, Indices, nullptr, 0, 0);
	return Layer + 2;
}
