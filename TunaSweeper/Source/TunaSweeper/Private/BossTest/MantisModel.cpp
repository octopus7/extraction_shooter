#include "MantisModel.h"

#include "MantisModelGeometry.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace MantisModel
{
namespace
{
	constexpr int32 Feelers = 6;
	constexpr int32 Rings = 28;
	constexpr int32 Sides = 10;

	// The mouth flares between the two pairs of hooks. The outer rings tuck
	// inside the jaw, then roll over the lip into the recessed throat.
	void MakeThroat(FSurface& Mesh)
	{
		static const FVector Shape[] = {
			{-27, 45, 31}, {-14, 65, 42}, {-3, 67, 47}, {7, 60, 44},
			{10, 54, 39}, {6, 47, 35}, {2, 33, 24}, {-2, 15, 11}, {-3, .2, .2}
		};
		Loft(Mesh, 32, 48, [](double T, double A)
		{
			const FVector Ring = Profile(Shape, T);
			const double C = FMath::Cos(A), S = FMath::Sin(A);
			const double Fold = FMath::Cos(10. * A + 2. * T);
			const double Tongue = Bell((T - .656) / .13) * Ease(-.47, -.87, S);
			const FVector P(Ring.X + (1. - T) * 2. * Fold + 7. * Tongue, Ring.Y * C, Ring.Z * S);
			FVector RGB = FMath::Lerp(Tide, FVector(126, 13, 9), Ease(.14, .41, T));
			RGB = FMath::Lerp(RGB, Ink, Ease(.46, .76, T));
			RGB = FMath::Lerp(RGB, Coral, Tongue * .73);
			return Skin(P, RGB, .12 * Tongue, .27);
		});
	}

	FCurve Antenna(int32 Index, double Time, double Brace, double Stun, double Punch)
	{
		const double Side = Index < 2 || Index == 4 ? -1. : 1.;
		const bool bShort = (Index % 2) != 0;
		const double Sweep = FMath::Sin(3.63 * Time + 1.73 * Index);
		const double Flick = FMath::Sin(6.7 * Time - .62 * Index);
		if (Index >= 4)
		{
			return {{285, 57 * Side, 234}, {359, (117. + 19. * Sweep) * Side, 223. + 21. * Flick},
				{417. + 15. * Flick - 31. * Brace, (52. + 17. * Sweep) * Side, 166. - 41. * Stun}};
		}
		const double Drag = 130. * Brace + 56. * Stun;
		const FVector Base(222, Side * 109, 290);
		FVector Bend(361. - .51 * Drag, Side * (215. + 32. * Sweep + 63. * Brace), 586. + 61. * Flick - 94. * Stun);
		FVector End(635. + 40. * Sweep - Drag, Side * (248. + 83. * Flick + 97. * Brace), 273. + 46. * Sweep - 82. * Stun);
		if (bShort)
		{
			Bend = Bend + FVector(-68, 69 * Side, -108);
			End = End + FVector(-183, 98 * Side, -75);
		}
		// The feelers on the club side are swept back by the punch. They stay
		// folded alongside the shoulder while the top valve is swung open.
		if (Side < 0.)
		{
			const double Fold = Ease(.14, .82, Punch);
			Bend = FMath::Lerp(Bend, FVector(148, -207, (bShort ? 398. : 510.) + 21. * Flick), Fold);
			End = FMath::Lerp(End, FVector((bShort ? 22. : 97.) + 27. * Sweep,
				(bShort ? -357. : -463.) + 31. * Flick, 214. + 65. * Sweep), Fold);
		}
		return {Base, Bend, End};
	}

	double Radius(int32 Index, double T)
	{
		const double Root = Index >= 4 ? 9. : (Index % 2 ? 7. : 11.);
		return Root * FMath::Pow(1.016 - T, .79) * (1. + .48 * Bell((T - .064) / .072));
	}

	FVector Radial(const FVector& N, double A)
	{
		const FVector U = (N ^ FVector::RightVector).GetSafeNormal();
		return U * FMath::Cos(A) + (N ^ U) * FMath::Sin(A);
	}

	void MakeWhiskers(FSurface& Mesh)
	{
		for (int32 I = 0; I < Feelers; ++I)
		{
			const FCurve Path = Antenna(I, 0., 0., 0., 0.);
			Loft(Mesh, Rings, Sides, [&](double T, double A)
			{
				const FVector P = Path.At(T) + Radial(Path.Direction(T), A) * Radius(I, T);
				const double Gleam = Ease(.52, .95, FMath::Cos(A));
				const double Band = Bell((T - .116) / .033) + .88 * Bell((T - .209) / .025);
				FVector RGB = FMath::Lerp(FVector(141, 6, 1), Coral, .58 + .42 * FMath::Sin(A));
				RGB = FMath::Lerp(RGB, Gold, Sat(Gleam * .78 + Band));
				RGB = FMath::Lerp(RGB, I >= 4 ? Honey : Indigo, Ease(.111, .035, T));
				return Skin(P, RGB, .14);
			});
		}
	}

	void PoseLink(UProceduralMeshComponent* Part, FVector A, FVector B)
	{
		const FVector Delta = B - A;
		Part->SetRelativeTransform(FTransform(Delta.Rotation(), A, FVector(Delta.Size() * .01, 1., 1.)));
	}
}
}

void FMantisRig::Build(AActor* Owner)
{
	using namespace MantisModel;
	UMaterialInterface* SkinMaterial = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Environment/Tentacle/M_AbyssSkin.M_AbyssSkin"));
	auto Make = [&](auto Sculpt)
	{
		FSurface Surface;
		Sculpt(Surface);
		auto* Part = NewObject<UProceduralMeshComponent>(Owner);
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetProcMeshSection(0, Surface);
		Part->SetMaterial(0, SkinMaterial);
		Part->RegisterComponent();
		return Part;
	};
	Body = Make(Carapace);
	Throat = Make(MakeThroat);
	Tail = Make(Fan);
	Pearl = Make(Gem);
	Pincer = Make(Talon);
	for (int32 I = 0; I < 2; ++I)
	{
		Eyes[I] = Make(Eye);
		Brows[I] = Make(Brow);
		Shell[I] = Make([&](FSurface& S) { Clam(S, I == 0); });
		Arms[I].Upper = Make([&](FSurface& S) { Limb(S, false, true, I ? 32. : 50.); });
		Arms[I].Lower = Make([&](FSurface& S) { Limb(S, true, true, I ? 27. : 44.); });
	}
	for (FLink& Leg : Legs)
	{
		Leg.Upper = Make([](FSurface& S) { Limb(S, false, false, 28.); });
		Leg.Lower = Make([](FSurface& S) { Limb(S, true, false, 26.); });
	}
	Whiskers = Make(MakeWhiskers);
	WhiskerPositions.SetNumUninitialized(Feelers * (Rings + 1) * Sides);
	WhiskerNormals.SetNumUninitialized(WhiskerPositions.Num());
	Pose(FMantisPose{});
}

void FMantisRig::Pose(const FMantisPose& P)
{
	using namespace MantisModel;
	const double Time = P.Age;
	const double Punch = Sat(P.Punch);
	const double Load = Sat(P.Windup) * (1. - Punch);
	const double Open = Sat(P.Open);
	const double Drum = Sat(P.Drum);
	const double Dash = Sat(P.Dash);
	const double Slump = Sat(P.Defeat);
	// On the 1.52 s entrance, draw breath until 0.22 s and hit the crest at
	// 0.38 s. The arms release last. Every offset vanishes at both boundaries.
	const double Roar = Sat(P.Roar);
	const double Crouch = Ease(0., .145, Roar) * Ease(.25, .145, Roar);
	const double Call = Ease(.145, .25, Roar) * Ease(.865, .52, Roar);
	const double Rear = Call * (.73 + .27 * Bell((Roar - .25) / .125));
	const double Spread = Ease(.104, .25, Roar) * Ease(.91, .58, Roar);
	const double Sustain = Call * Ease(.27, .33, Roar);
	const double Tremor = Sustain * FMath::Sin(56.5 * (Roar - .25));
	const double Sway = Sustain * FMath::Sin(24. * (Roar - .25));
	const double Settle = Ease(.63, .84, Roar) * Ease(1., .84, Roar);
	const double Shock = Sat(P.Impact) * (1. - Call);
	const double Breath = FMath::Sin(2.84 * Time) * (1. - Slump) * (1. - Call - Crouch);
	const double Rattle = FMath::Sin(32. * Time) * Shock;
	const FVector Sink(0, 0, -606. * (1. - Sat(P.Life)));
	const FVector Pivot(0, 0, 168);
	const double Brace = Bell((Punch - MantisPunch::Aligned) / .15);
	// Fold the legs and lower the crown over a grounded belly. The forefeet,
	// wrist and shell have independent anchors on the rock.
	const double Rise = FMath::Max(-19., 8. * Breath + 11. * Load - 21. * Open - 16. * Drum - 14. * Dash
		+ 82. * Rear - 16. * Crouch + 5. * Tremor - 9. * Settle);
	const FVector Shift(-36. * Load + 11. * Punch - 63. * Open - 24. * Shock - 43. * Brace + 18. * Rear - 26. * Crouch,
		7. * Breath + 11. * Rattle + 43. * Open + 13. * Sway, FMath::Lerp(Rise, -5.7, Slump));
	const double Pitch = 1.45 * Breath + 7. * Load - 6. * Open - 4. * Dash + 3. * Rattle
		+ 24. * Rear - 8. * Crouch + 1.25 * Tremor - 3. * Settle;
	const double Roll = 2.3 * Breath - 7. * Load + 4. * Drum + 3. * Rattle + 7. * Open + 3. * Sway;
	const FQuat Lean = FRotator(FMath::Lerp(Pitch, -12., Slump), -6. * Load + 5. * Punch + 5. * Open,
		FMath::Lerp(Roll, 16., Slump)).Quaternion();
	const FTransform Spine(Lean, Sink + Shift + Pivot - Lean.RotateVector(Pivot), FVector(1, 1, 1. - .20 * Slump));
	Body->SetRelativeTransform(Spine);
	const double Gape = Call * (1. - .06 * Sustain + .045 * Tremor);
	const FVector Lip(313. + 33. * Gape, 0, 176. - 2. * Gape);
	Mouth = Spine.TransformPosition(Lip + FVector(11, 0, 3));
	Throat->SetVisibility(Gape > .001);
	if (Gape > .001)
	{
		const FQuat Tilt = Lean * FRotator(14., 0., 0.).Quaternion();
		Throat->SetRelativeTransform(FTransform(Tilt, Spine.TransformPosition(Lip), FVector(1., .47 + .53 * Gape, Gape)));
	}
	const double FanPitch = 7. * Breath - 15. * Load + 12. * Punch + 7. * Rattle - 15. * Rear + 5. * Crouch;
	const FRotator Swish(FMath::Lerp(FanPitch, 69., Slump),
		(9. + 11. * Dash) * FMath::Sin(2.64 * Time - .74) * (1. - Slump) - 12. * Sway, 5. * Breath + 7. * Tremor);
	Tail->SetRelativeLocationAndRotation(Spine.TransformPosition(FVector(-285, 0, 156)), Lean * Swish.Quaternion());

	// An asymmetric blink and the quick sideways saccades stop both eyes
	// from behaving like a single rigid part of the carapace.
	for (int32 I = 0; I < 2; ++I)
	{
		const double Side = I ? 1. : -1.;
		const double Phase = FMath::Fmod(Time + I * .041, 4.37) - 2.65;
		const double Blink = Sat(Bell(Phase / .111) * (1. - Call) + .83 * Shock + .126 * Open
			+ Ease(.05, .72, Slump) + .66 * Crouch);
		const double Gaze = 8. * FMath::Sin(1.8 * Time + .17 * I) * (1. - Load) * (1. - Slump);
		const FVector Center = Spine.TransformPosition(FVector(223, Side * 98, 401));
		const FQuat Base = Lean * FRotator(48. + 3. * Breath + 7. * Open - 16. * Rear, 9. * Side + Gaze, -18. * Side).Quaternion();
		Eyes[I]->SetRelativeLocationAndRotation(Center, Base);
		const FQuat Lid = FRotator(6. * Open - 7. * Load - 69. * Blink + 8. * Call, 0., 0.).Quaternion();
		Brows[I]->SetRelativeLocationAndRotation(Center, Base * Lid);
	}

	// Whip the tips out in sequence. Only the feelers need per-vertex updates.
	int32 K = 0;
	for (int32 I = 0; I < Feelers; ++I)
	{
		FCurve Path = Antenna(I, Time, Dash + .42 * Load, Open, Punch);
		if (Roar > 0.)
		{
			const double Side = I < 2 || I == 4 ? -1. : 1.;
			const double Flick = Sustain * FMath::Sin(31. * Roar - .71 * I);
			const double Flare = Spread - .36 * Crouch;
			const double Reach = I < 4 ? 1. : .48;
			Path.Control += FVector(-37. * Flare, Side * (81. * Flare + 12. * Flick), 19. * Flare) * Reach;
			Path.End += FVector(-93. * Flare, Side * (118. * Flare + 31. * Flick), 66. * Flare + 26. * Flick) * Reach;
		}
		// Limit the tips in floor space because the head rolls as it comes to rest.
		static const FVector Rest[Feelers] = {{80,-403,7}, {-34,-344,7}, {472,391,7}, {354,389,7}, {362,54,7}, {333,216,7}};
		FVector Tip = Spine.TransformPosition(Path.End);
		Tip.Z = FMath::Max(Sink.Z + 7., Tip.Z);
		Path.End = Spine.InverseTransformPosition(FMath::Lerp(Tip, Sink + Rest[I], Slump));
		Path.Control = FMath::Lerp(Path.Control, (Path.Start + Path.End) * .5 + FVector(53, 0, -27), Slump);
		for (int32 J = 0; J <= Rings; ++J)
		{
			const double T = double(J) / Rings;
			const FVector N = Path.Direction(T);
			const FVector Center = Path.At(T);
			const double Width = Radius(I, T);
			for (int32 A = 0; A < Sides; ++A, ++K)
			{
				WhiskerNormals[K] = Radial(N, 2. * Pi * A / Sides);
				WhiskerPositions[K] = Center + WhiskerNormals[K] * Width;
			}
		}
	}
	Whiskers->SetRelativeTransform(Spine);
	Whiskers->UpdateMeshSection(0, WhiskerPositions, WhiskerNormals, {}, {}, {});

	for (int32 I = 0; I < 8; ++I)
	{
		const double Side = I < 4 ? -1. : 1.;
		const int32 Row = I % 4;
		const double X = 136. - 109. * Row;
		const double Splay = 1.5 - Row;
		const double Phase = 9.3 * Time + Pi * (Row + (Side > 0. ? 1 : 0));
		const double Gait = Sat(.13 + .87 * Dash - .13 * Load - .13 * Open) * (1. - Slump) * (1. - Spread);
		const double Stride = Gait * 58. * FMath::Cos(Phase);
		const double Lift = Gait * 46. * FMath::Max(0., FMath::Sin(Phase));
		const FVector Hip = Spine.TransformPosition(FVector(X, Side * (151. - 9. * Row), 139.));
		const double Front = Row == 0 ? Rear : 0.;
		const FVector Knee = Sink + FVector(X + 34. * Splay + .55 * Stride + 36. * Front,
			Side * (254. - 14. * Splay * Splay + 15. * Load + 37. * Slump + 61. * Front),
			FMath::Lerp(140. - Row * 9. + Lift * .8 + Breath * 5. + 94. * Front - 19. * Crouch, 34., Slump));
		const double Reach = Row == 0 ? 25. : 62.;
		const FVector Foot = Sink + FVector(X + Reach * Splay + Stride + 105. * Front,
			Side * (319. - 22. * Splay * Splay + 59. * Slump + 72. * Front), 1. + Lift + 119. * Front);
		PoseLink(Legs[I].Upper, Hip, Knee);
		PoseLink(Legs[I].Lower, Knee, Foot);
	}

	// During the draw the glove swings wide of the cheek. Once aligned, its
	// centre follows the exact straight segment used by the arena sweep.
	const FVector Guard(235. - 39. * Spread - 21. * Crouch, -321. - 157. * Spread + 13. * Sway,
		173. + Breath * 13. + 169. * Spread + 16. * Tremor - 9. * Crouch);
	const FVector Cocked(112, -392, 220. + 4. * FMath::Sin(24. * Time));
	const FVector Strike(MantisPunch::CenterX(P.Punch), MantisPunch::ExtendedY, 157);
	const double Draw = Sat(Punch / MantisPunch::Aligned);
	ClamCenter = Sink + FMath::Lerp(FMath::Lerp(Guard, Cocked, double(P.Windup)), Strike, Draw)
		+ FVector(55, -102, 11) * FMath::Sin(Pi * Draw);
	const FQuat Grip = FRotator(9. * (1. - Punch) + 11. * Load + 12. * Spread,
		-8. * (1. - Punch) - 16. * Load + 36. * Open - 21. * Spread, 8. * (1. - Punch) + 6. * Rattle + 6. * Sway).Quaternion();
	const FVector Hinge = ClamCenter - Grip.GetAxisX() * 158.;
	for (int32 I = 0; I < 2; ++I)
	{
		const FRotator Swing(I ? -4. * Open : (96. - 35. * Slump) * Open, 0., I ? 180. : 0.);
		const FQuat Angle = Grip * Swing.Quaternion();
		Shell[I]->SetRelativeLocationAndRotation(Hinge + Angle.GetAxisX() * 158., Angle);
	}
	PearlCenter = ClamCenter + Grip.RotateVector(FVector(10., 0., -7. + 4. * Open * Breath));
	const double Pulse = .76 + .24 * Open + .037 * FMath::Sin(8. * Time) * (1. - Slump);
	Pearl->SetRelativeTransform(FTransform(Grip, PearlCenter, FVector(Pulse)));
	const FVector Elbow = Sink + FMath::Lerp(FVector(3. - 97. * P.Windup, -273. - 56. * Spread, 149. + 97. * Spread),
		FVector(248, -222. - 39. * Slump, 132. - 48. * Open - 30. * Slump), Punch);
	PoseLink(Arms[0].Upper, Spine.TransformPosition(FVector(133, -148, 191)), Elbow);
	PoseLink(Arms[0].Lower, Elbow, Hinge + Grip.RotateVector(FVector(-96., -91., -60.)));

	const double PalmHeight = 165. + (1. - Drum) * 18. * Breath - 53. * Drum + 36. * Load
		+ 187. * Spread - 13. * Tremor - 22. * Crouch;
	const FVector Palm = Sink + FVector(244. - 39. * Load - 25. * Spread, 285. + 44. * Slump + 153. * Spread,
		FMath::Lerp(PalmHeight, 65., Slump));
	const FVector Knuckle = Sink + FVector(105. - 16. * Load, 301. + 22. * Slump + 39. * Spread,
		164. + 14. * Breath - 24. * Drum - 121. * Slump + 103. * Spread);
	PoseLink(Arms[1].Upper, Spine.TransformPosition(FVector(128, 148, 188)), Knuckle);
	PoseLink(Arms[1].Lower, Knuckle, Palm);
	const double PalmPitch = (1. - Drum) * (13. + 9. * Breath) + 66. * Spread + 5. * Tremor;
	Pincer->SetRelativeLocationAndRotation(Palm, FRotator(FMath::Lerp(PalmPitch, 25., Slump),
		18. * Slump + 27. * Spread, 12. * Slump - 16. * Spread));
}
