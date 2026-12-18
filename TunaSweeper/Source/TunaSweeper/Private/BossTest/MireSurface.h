#pragma once

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Shared vertex colours, gloss and emission for the nest's procedural effects.
namespace MireSurface
{
	struct FAxis
	{
		FVector Along, Right, Up;

		explicit FAxis(const FVector& Direction)
		{
			Along = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			Right = (FVector::UpVector ^ Along).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			Up = Along ^ Right;
		}

		FVector Radial(double Angle) const
		{
			return Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
		}
	};

	struct FSurface
	{
		TArray<FVector> Points, Normals;
		TArray<FProcMeshTangent> Tangents;
		TArray<FVector2D> Skin;
		TArray<FColor> Colors;
		TArray<int32> Indices;
		bool bBuild = false;

		void Begin(const FProcMeshSection* Existing)
		{
			bBuild = !Existing || Existing->ProcVertexBuffer.IsEmpty();
			Points.Reset(512);
			Normals.Reset(512);
			Tangents.Reset(512);
			Skin.Reset(512);
			Colors.Reset(512);
			Indices.Reset(bBuild ? 3072 : 0);
		}

		void Point(const FVector& P, const FVector& RGB, double Glow, double Roughness = .18)
		{
			const auto Byte = [](double C) { return uint8(FMath::Clamp(C + .5, 0., 255.)); };
			Points.Add(P);
			Colors.Emplace(Byte(RGB.X), Byte(RGB.Y), Byte(RGB.Z), 255);
			Skin.Emplace(Glow, Roughness);
		}

		// Closed, smooth rings with one vertex per pole. The same sweep handles
		// the taper of the seed and the small, stretched beads of liquid.
		template<typename FSample>
		void Sweep(const FAxis& Axis, int32 Rings, int32 Sides, FSample Sample)
		{
			const int32 Start = Points.Num();
			Sample(0, 0.);
			for (int32 I = 1; I <= Rings; ++I)
				for (int32 J = 0; J < Sides; ++J)
					Sample(I, J * UE_DOUBLE_TWO_PI / Sides);
			const int32 End = Points.Num();
			Sample(Rings + 1, 0.);
			Normals.Add(-Axis.Along);
			Tangents.Emplace(Axis.Right, false);
			for (int32 I = 0; I < Rings; ++I)
			{
				const int32 First = Start + 1 + I * Sides;
				for (int32 J = 0; J < Sides; ++J)
				{
					const int32 A = First + J, B = First + (J + 1) % Sides;
					const int32 Prev = First + (J + Sides - 1) % Sides;
					const FVector Around = (Points[B] - Points[Prev]).GetSafeNormal();
					const FVector Along = Points[I == Rings - 1 ? End : A + Sides] -
						Points[I == 0 ? Start : A - Sides];
					Normals.Add((Around ^ Along).GetSafeNormal());
					Tangents.Emplace(Around, false);
					if (!bBuild) continue;
					if (I == 0) Indices.Append({Start, A, B});
					if (I == Rings - 1) Indices.Append({End, B, A});
					else Indices.Append({A, A + Sides, B, B, A + Sides, B + Sides});
				}
			}
			Normals.Add(Axis.Along);
			Tangents.Emplace(Axis.Right, false);
		}

		void Submit(UProceduralMeshComponent* Mesh, int32 Slot) const
		{
			if (bBuild)
			{
				Mesh->CreateMeshSection(Slot, Points, Indices, Normals, {}, Skin, {}, {}, Colors, Tangents, false);
				Mesh->SetMaterial(Slot, LoadObject<UMaterialInterface>(nullptr,
					TEXT("/Game/Environment/Tentacle/M_AbyssSkin.M_AbyssSkin")));
			}
			else
			{
				Mesh->UpdateMeshSection(Slot, Points, Normals, {}, Skin, {}, {}, Colors, Tangents);
			}
		}
	};
}
