#include "MireFluid.h"

#include "ProceduralMeshComponent.h"

namespace
{
	FColor FluidMask(FMireFluid::ESurface Surface, float Phase, float Alpha)
	{
		return FColor(uint8(Surface), FMath::RoundToInt(255 * FMath::Clamp(Phase, 0.f, 1.f)), 0,
			FMath::RoundToInt(255 * FMath::Clamp(Alpha, 0.f, 1.f)));
	}
}

void FMireFluid::Begin()
{
	Points.Reset();
	Normals.Reset();
	UV.Reset();
	Colors.Reset();
	Layout.Reset();
}

void FMireFluid::Connect(int32 Start, int32 Rows, int32 Sides)
{
	const int32 Stride = Sides + 1;
	Layout.Emplace(Rows, Sides);
	Normals.AddUninitialized(Stride * Rows);
	for (int32 I = 0; I < Rows; ++I)
	{
		const int32 First = Start + I * Stride;
		for (int32 J = 0; J < Sides; ++J)
		{
			const int32 K = First + J;
			const FVector Along = Points[I < Rows - 1 ? K + Stride : K] - Points[I > 0 ? K - Stride : K];
			const FVector Around = Points[K + 1] - Points[J ? K - 1 : K + Sides - 1];
			Normals[K] = (Along ^ Around).GetSafeNormal(1.e-10, FVector::UpVector);
		}
		Normals[First + Sides] = Normals[First];
	}
}

void FMireFluid::Tube(TConstArrayView<FNode> Knots, int32 Sides, float Flow, float Swirl)
{
	if (Knots.Num() < 2 || Sides < 3) return;
	const int32 Start = Points.Num();
	const int32 Last = Knots.Num() - 1;
	FVector Axis = (Knots[1].Point - Knots[0].Point).GetSafeNormal(1.e-8, FVector::ForwardVector);
	FVector Across = FMath::Abs(Axis.Z) > .94 ? FVector::RightVector : FVector::UpVector;
	Across = (Across ^ Axis).GetSafeNormal();
	for (int32 I = 0; I <= Last; ++I)
	{
		const auto& P = Knots[I];
		const FVector Tangent = (Knots[FMath::Min(I+1,Last)].Point-Knots[FMath::Max(I-1,0)].Point).GetSafeNormal(1.e-8, Axis);
		Across = FQuat::FindBetweenNormals(Axis, Tangent).RotateVector(Across);
		Axis = Tangent;
		const FVector Up = Axis ^ Across;
		const float Along = float(I)/Last - Flow;
		const FColor Mask = FluidMask(ESurface::Stream, 0, P.Alpha);
		for (int32 J = 0; J <= Sides; ++J)
		{
			const float U = float(J)/Sides;
			const float Angle = U * UE_TWO_PI;
			float S, C;
			FMath::SinCos(&S, &C, Angle);
			const float R = FMath::Max(.01f, P.Radius) * (Swirl == 0 ? 1.f :
				1 + Swirl * (.54f*FMath::Sin(2*Angle + 14*Along) + .36f*FMath::Sin(3*Angle - 9*Along)
					+ .19f*FMath::Cos(5*Angle + 18*Along)));
			Points.Add(P.Point + (Across*S + Up*C)*R);
			UV.Emplace(U, Along);
			Colors.Add(Mask);
		}
	}
	Connect(Start, Knots.Num(), Sides);
}

void FMireFluid::Sheet(int32 Rows, int32 Sides, ESurface Surface, float Phase, float Opacity,
	TFunctionRef<FVector(float,float)> Sample)
{
	const int32 Start = Points.Num();
	const FColor Mask = FluidMask(Surface, Phase, Opacity);
	for (int32 I = 0; I < Rows; ++I)
	{
		const float V = float(I)/(Rows-1);
		for (int32 J = 0; J <= Sides; ++J)
		{
			const float U = float(J)/Sides;
			Points.Add(Sample(U*UE_TWO_PI, V));
			UV.Emplace(U,V);
			Colors.Add(Mask);
		}
	}
	Connect(Start, Rows, Sides);
}

void FMireFluid::Drop(FVector Center, FVector HalfAxis, float Radius, float Alpha, ESurface Surface)
{
	const FVector Axis = HalfAxis.GetSafeNormal(1.e-8, FVector::UpVector);
	const FVector Across = ((FMath::Abs(Axis.Z) > .93 ? FVector::RightVector : FVector::UpVector) ^ Axis).GetSafeNormal();
	const FVector Up = Axis ^ Across;
	const int32 Start = Points.Num();
	const FColor Mask = FluidMask(Surface, 0, Alpha);
	constexpr int32 Rows = 7;
	constexpr int32 Sides = 9;
	const float Span = FMath::Max(.01f, float(HalfAxis.Length()));
	const float Width = FMath::Max(.01f, Radius);
	for (int32 I = 0; I < Rows; ++I)
	{
		const float V = float(I)/(Rows - 1);
		float Radial, Height;
		FMath::SinCos(&Radial, &Height, V*UE_PI);
		for (int32 J = 0; J <= Sides; ++J)
		{
			const float U = float(J)/Sides;
			float S, C;
			FMath::SinCos(&S, &C, U*UE_TWO_PI);
			const FVector Ring = (Across*S + Up*C)*FMath::Max(.001f, Radial);
			Points.Add(Center - Axis*(Span*Height) + Ring*Width);
			Normals.Add((Ring*Span - Axis*(Width*Height)).GetSafeNormal());
			UV.Emplace(U,V);
			Colors.Add(Mask);
		}
	}
	check(Points.Num()-Start == Rows*(Sides+1));
	Layout.Emplace(Rows, Sides);
}

void FMireFluid::Finish(UProceduralMeshComponent* Mesh)
{
	Mesh->SetVisibility(!Points.IsEmpty());
	if (Points.IsEmpty()) return;
	if (Previous == Layout && Mesh->GetNumSections())
	{
		Mesh->UpdateMeshSection(0, Points, Normals, UV, Colors, {});
		return;
	}
	// Preserve the index buffer between poses. Only the birth or retirement
	// of a group of drops needs a new set of rings.
	TArray<int32> Indices;
	Indices.Reserve(Points.Num()*6);
	int32 Base = 0;
	for (const FIntPoint& Part : Layout)
	{
		const int32 Stride = Part.Y+1;
		for (int32 I = 1; I < Part.X; ++I)
			for (int32 J = 0; J < Part.Y; ++J)
			{
				const int32 K = Base + (I-1)*Stride + J;
				Indices.Append({K,K+1,K+Stride, K+1,K+Stride+1,K+Stride});
			}
		Base += Part.X*Stride;
	}
	Mesh->CreateMeshSection(0, Points, Indices, Normals, UV, Colors, {}, false);
	Previous = Layout;
}
