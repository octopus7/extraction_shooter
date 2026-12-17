#pragma once

#include "ProceduralMeshComponent.h"

namespace MantisModel
{
	using FSurface = FProcMeshSection;
	constexpr double Pi = UE_DOUBLE_PI;
	const FVector Ink(1, 2, 10);
	const FVector Indigo(4, 10, 36);
	const FVector Tide(1, 20, 36);
	const FVector Jade(3, 119, 87);
	const FVector Lagoon(1, 184, 166);
	const FVector Mint(113, 237, 150);
	const FVector Saffron(241, 105, 9);
	const FVector Gold(255, 170, 26);
	const FVector Honey(255, 213, 85);
	const FVector Ivory(254, 230, 161);
	const FVector Coral(240, 39, 6);

	inline double Sat(double V)
	{
		return FMath::Clamp(V, 0., 1.);
	}

	inline double Ease(double A, double B, double V)
	{
		const double T = Sat((V - A) / (B - A));
		return T * T * (3. - 2. * T);
	}

	inline double Bell(double V)
	{
		return FMath::Exp(-V * V);
	}

	// UV1 carries the emission and wetness controls of M_AbyssSkin.
	inline FProcMeshVertex Skin(const FVector& P, const FVector& Color, double Glow = 0., double Roughness = .30)
	{
		auto Byte = [](double X) { return uint8(FMath::Clamp(X + .5, 0., 255.)); };
		FProcMeshVertex V;
		V.Position = P;
		V.Color = FColor(Byte(Color.X), Byte(Color.Y), Byte(Color.Z), 255);
		V.UV1 = FVector2D(Glow, Roughness);
		return V;
	}

	// Wrapped rings with one shared seam. Rows may fold back under a lip to
	// carry an unbroken normal from a hard shell into its recessed lining.
	template<typename FSample>
	void Loft(FSurface& Mesh, int32 Steps, int32 Sides, FSample Sample, bool bCapEnd = true)
	{
		auto& V = Mesh.ProcVertexBuffer;
		const int32 Start = V.Num();
		V.AddUninitialized((Steps + 1) * Sides);
		for (int32 I = 0; I <= Steps; ++I)
		{
			for (int32 J = 0; J < Sides; ++J)
			{
				FProcMeshVertex& Point = V[Start + I * Sides + J];
				Point = Sample(double(I) / Steps, (2. * Pi * J) / Sides);
				Mesh.SectionLocalBox += Point.Position;
			}
		}
		for (int32 I = 0; I <= Steps; ++I)
		{
			const uint32 Base = Start + I * Sides;
			for (int32 J = 0; J < Sides; ++J)
			{
				const uint32 A = Base + J;
				const uint32 B = Base + (J + 1) % Sides;
				const uint32 Prev = Base + (J + Sides - 1) % Sides;
				const FVector Around = (V[B].Position - V[Prev].Position).GetSafeNormal();
				const FVector Along = V[I == Steps ? A : A + Sides].Position - V[I == 0 ? A : A - Sides].Position;
				V[A].Normal = (Around ^ Along).GetSafeNormal();
				V[A].Tangent = FProcMeshTangent(Around, false);
				if (I < Steps)
				{
					Mesh.ProcIndexBuffer.Append({A, A + Sides, B, B, A + Sides, B + Sides});
				}
				if (J > 0 && J + 1 < Sides)
				{
					if (I == 0) Mesh.ProcIndexBuffer.Append({Base, A, B});
					if (I == Steps && bCapEnd) Mesh.ProcIndexBuffer.Append({Base, B, A});
				}
			}
		}
	}

	template<int32 Count>
	FVector Profile(const FVector (&Keys)[Count], double T)
	{
		const double K = Sat(T) * (Count - 1);
		const int32 J = FMath::Min(FMath::FloorToInt32(K), Count - 2);
		const double U = K - J;
		const FVector A = Keys[J], B = Keys[J + 1];
		const FVector M = (B - Keys[FMath::Max(0, J - 1)]) * .5;
		const FVector N = (Keys[FMath::Min(J + 2, Count - 1)] - A) * .5;
		return A + U * (M + U * (3. * (B - A) - 2. * M - N + U * (M + N - 2. * (B - A))));
	}

	struct FCurve
	{
		FVector Start, Control, End;

		FVector At(double T) const
		{
			return FMath::Lerp(FMath::Lerp(Start, Control, T), FMath::Lerp(Control, End, T), T);
		}

		FVector Direction(double T) const
		{
			return FMath::Lerp(Control - Start, End - Control, T).GetSafeNormal();
		}
	};

	// The two claws and the walking legs use the same local bone convention.
	// The first ring starts at the joint and the next joint is 100 cm along +X.
	void Carapace(FSurface& Mesh);
	void Fan(FSurface& Mesh);
	void Eye(FSurface& Mesh);
	void Brow(FSurface& Mesh);
	void Clam(FSurface& Mesh, bool bLid);
	void Gem(FSurface& Mesh);
	void Talon(FSurface& Mesh);
	void Limb(FSurface& Mesh, bool bLower, bool bArm, double Size);
}
