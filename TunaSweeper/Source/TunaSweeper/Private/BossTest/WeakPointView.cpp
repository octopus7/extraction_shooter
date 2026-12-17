#include "BossTest/WeakPointView.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

void FBossWeakPointView::Apply(ACameraActor& Camera, APlayerController& Controller,
	const TOptional<FVector>& Target, const FVector& Player, const FRotator& Rotation,
	FVector Focus, float Distance, float DeltaSeconds)
{
	// Keep the aim point still during breathing and the small pearl bounce.
	if (Target && Progress == 0.f) Anchor = *Target;
	const float Rate = Target ? 1.f/.56f : 1.f/.68f;
	Progress = FMath::FInterpConstantTo(Progress, Target ? 1.f : 0.f, DeltaSeconds, Rate);
	if (Progress > 0.f)
	{
		const FRotationMatrix Basis(Rotation);
		const FVector Forward = Basis.GetUnitAxis(EAxis::X);
		const FVector Right = Basis.GetUnitAxis(EAxis::Y);
		const FVector Up = Basis.GetUnitAxis(EAxis::Z);
		const auto* Lens = Camera.GetCameraComponent();
		int32 Width, Height;
		Controller.GetViewportSize(Width,Height);
		const double Aspect = Height>0 && Width>0 ? double(Width)/Height : Lens->AspectRatio;
		// Keep clear of the boss gauge above and the weapon slots below.
		// Use the smaller view cone on both narrow and ultra-wide screens.
		const double Tan = FMath::Tan(FMath::DegreesToRadians(.5*Lens->FieldOfView));
		const double Horizontal = .78 * Tan * FMath::Min(1.,Aspect/Lens->AspectRatio);
		const double Vertical = .66 * Tan / FMath::Max(Aspect,double(Lens->AspectRatio));

		const FVector Half = (Anchor-Player)*.5;
		const double Depth = Half | Forward;
		constexpr double PawnRadius = 92.;
		constexpr double TargetRadius = 134.;
		const double Padding = .5*(PawnRadius+TargetRadius);
		const double X = Half | Right, Y = Half | Up;
		// The nearer subject needs more screen space. Find the nearest dolly
		// distance that fits both, accounting for their different depths.
		double Close = FMath::Max(1440., Distance*.68);
		Close = FMath::Max(Close, (FMath::Abs(X)+Padding)/Horizontal);
		Close = FMath::Max(Close, (FMath::Abs(Y)+Padding)/Vertical);
		Close = FMath::Max(Close, FMath::Abs(Depth) + TargetRadius/FMath::Min(Horizontal,Vertical));
		auto Offset = [&](double Delta, double Slope)
		{
			const double PlayerRoom = (Close-Depth)*Slope - PawnRadius;
			const double TargetRoom = (Close+Depth)*Slope - TargetRadius;
			const double Low = FMath::Max(-Delta-PlayerRoom, Delta-TargetRoom);
			const double High = FMath::Min(-Delta+PlayerRoom, Delta+TargetRoom);
			// Place the weak spot near screen centre until the player needs room.
			return FMath::Clamp(.96*Delta, Low, High);
		};
		const FVector CloseFocus = Player + Half + Right*Offset(X,Horizontal) + Up*Offset(Y,Vertical);
		const float Blend = FMath::SmoothStep(0.f,1.f,Progress);
		Focus = FMath::Lerp(Focus, CloseFocus, Blend);
		Distance = FMath::Lerp(Distance, float(Close), Blend);
	}
	Camera.SetActorLocationAndRotation(Focus-Rotation.Vector()*Distance, Rotation);
}
