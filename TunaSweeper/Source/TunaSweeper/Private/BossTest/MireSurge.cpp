#include "MireSurge.h"
#include "BossTest/TentacleArena.h"
#include "MireCover.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace MireSurge
{
	constexpr float Limit = 1540.f;
	constexpr float StripWidth = 135.f;
	FVector Direction(int32 i)
	{
		const float A = i*(2*UE_PI/FMireSurge::Rays);
		return FVector(FMath::Cos(A),FMath::Sin(A),0);
	}

	// Hit only static level geometry. Both the player and the boss have
	// visibility hit volumes of their own.
	float Trace(AActor* Owner, APawn* Player, const FVector& Direction)
	{
		const FVector Start = Owner->GetActorLocation()+FVector(0,0,112);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(MireSurge),false,Owner);
		Query.AddIgnoredActor(Player);
		FHitResult Hit;
		return Owner->GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Direction*Limit,ECC_Visibility,Query)
			? Hit.Distance : Limit;
	}
}

void FMireSurge::Begin(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, bool bGuided)
{
	bPassed = false;
	Current.Begin(bGuided);
	LastRadius = 0.f;
	if (auto* Mode = Owner->GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
		CoverRevision = Mode->Cover->Revision;
	Stops.Reset(Rays+1);
	for (int32 i=0; i<=Rays; ++i)
		Stops.Add(MireSurge::Trace(Owner,Player,MireSurge::Direction(i)));

	if (Points.IsEmpty())
	{
		TArray<int32> Indices;
		TArray<FVector2D> UV;
		for (int32 i=0; i<=Rays; ++i)
		{
			for (int32 j=0; j<Rows; ++j)
			{
				UV.Add(FVector2D(double(i)/Rays,double(j)/(Rows-1)));
				if (i==Rays || j==Rows-1) continue;
				const int32 A = i*Rows+j;
				Indices.Append({A,A+1,A+Rows,A+1,A+Rows+1,A+Rows});
			}
		}
		Points.SetNumZeroed(UV.Num());
		Colors.Init(FColor::White, UV.Num());
		Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,bGuided
			? TEXT("/Game/Environment/Tentacle/M_Surge.M_Surge")
			: TEXT("/Game/Environment/Tentacle/M_MireBreaker.M_MireBreaker")));
		Mesh->CreateMeshSection(0,Points,Indices,{},UV,Colors,{},false);
	}
	Mesh->SetVisibility(true);
	Advance(Mesh,Owner,Player,0.f);
}

void FMireSurge::Advance(UProceduralMeshComponent* Mesh, AActor* Owner, APawn* Player, float Elapsed)
{
	const float Travel = FMath::Clamp((Elapsed-ChargeSeconds)/TravelSeconds,0.f,1.f);
	const float Pressure = FMath::SmoothStep(0.f,ChargeSeconds,Elapsed);
	const float Radius = FMath::Lerp(410.f,232.f,Pressure) + Travel*(MireSurge::Limit-232.f);
	if (auto* Mode = Owner->GetWorld()->GetAuthGameMode<ATentacleArenaMode>())
	{
		auto& Cover = *Mode->Cover;
		// A crest already absorbed by a rock cannot hit the pawn behind it,
		// even if this pulse used up the last of the rock's durability.
		if (CoverRevision != Cover.Revision)
		{
			for (int32 I=0; I<=Rays; ++I)
			{
				const float Hit = MireSurge::Trace(Owner,Player,MireSurge::Direction(I));
				if (FMath::Min(Stops[I],Hit)>LastRadius) Stops[I] = Hit;
			}
		}
		for (const auto& Rock : Cover.Rocks)
		{
			const float Edge = FVector::Dist2D(Owner->GetActorLocation(),Rock.Rest.GetLocation())-FMireCover::Radius;
			if (LastRadius < Edge && Radius >= Edge)
				Cover.Damage(Rock.Blocker.Get(),28.f,*Mode->Wake,Owner->GetActorLocation());
		}
		CoverRevision = Cover.Revision;
	}
	LastRadius = Radius;
	const float Opacity = FMath::SmoothStep(0.f,.28f,Elapsed)*(1-FMath::SmoothStep(.92f,1.f,Travel));
	for (int32 i=0; i<=Rays; ++i)
	{
		const FVector Dir = MireSurge::Direction(i);
		const float Arc = 2*UE_PI*i/Rays;
		const float Ripple = FMath::Sin(Arc*17+Elapsed*9) + .53f*FMath::Cos(Arc*35-Elapsed*6);
		for (int32 j=0; j<Rows; ++j)
		{
			const float U = float(j)/(Rows-1);
			const float D = Radius+(U-.56f)*MireSurge::StripWidth + 7*Ripple;
			const float Crest = FMath::Sin(UE_PI*U);
			const float A = Opacity*(1-FMath::SmoothStep(Stops[i]-8,Stops[i]+7,D));
			Points[i*Rows+j] = D*Dir + FVector(0,0,6+FMath::Square(Crest)*(8+Pressure*(37+8*Ripple)));
			Colors[i*Rows+j] = FColor(255,255,255,FMath::RoundToInt(A*255));
		}
	}
	Mesh->UpdateMeshSection(0,Points,{},{},Colors,{});
	const FVector Offset = Player->GetActorLocation()-Owner->GetActorLocation();
	const float Distance = Offset.Size2D();
	const double Angle = FMath::Atan2(Offset.Y,Offset.X);
	const int32 Ray = (FMath::RoundToInt(Angle*Rays/UE_DOUBLE_TWO_PI)+Rays)%Rays;
	const bool bCrossing = !bPassed && Travel > 0.f && Distance <= Radius;
	bPassed |= bCrossing;
	const bool bExposed = Distance <= Stops[Ray];
	if (bCrossing && bExposed)
		UGameplayStatics::ApplyDamage(Player,26.f,nullptr,Owner,nullptr);
	Current.Advance(Mesh, Player, Offset, Stops, Elapsed, Radius, bCrossing, bExposed);
}
