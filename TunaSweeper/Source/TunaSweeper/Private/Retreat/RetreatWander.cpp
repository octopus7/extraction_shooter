#include "Retreat/RetreatBuilder.h"

#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

bool ARetreatBuilder::FindWanderStart(FVector& Spot) const
{
	// The level starts on the far side of the bridge. Bring the silhouette into the editing
	// camera without changing zoom or pan, using only clear terrain outside building footprints.
	const double Radius = FMath::Clamp(CameraDistance * .23, 180., 650.);
	// The actor has collision disabled. GetSimpleCollisionHalfHeight can return zero in this state.
	const FVector Center(Focus.X, Focus.Y, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.2);
	for (const double Scale : {1., .55, 1.35, .25})
		for (int32 I = 0; I < 16; ++I)
		{
			const FVector Point = Center + FRotator(0, CameraYaw + 110. + 137.5 * I, 0).Vector() * (Radius * Scale);
			if (Buildings().ContainsByPredicate([&](const auto& Plan)
			                                    { return Plan.Floors.Contains(Plan.CellAt(Point)); }))
				continue;
			Spot = Point;
			if (WanderStep(Point, Spot)) return true;
		}
	return false;
}

void ARetreatBuilder::BeginWander()
{
	auto* Character = Player.Get();
	Character->SetRetreatWalkGait(0.f);
	Wander = {};
	FVector Spot;
	if ((!InBounds(ReturnPosition, FQuat::Identity, Character->GetCapsuleComponent()->GetScaledCapsuleRadius()) ||
	     FVector::Dist2D(Focus, ReturnPosition) > CameraDistance * .54) &&
	    FindWanderStart(Spot))
		Character->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
	if (!WanderMaterial) return;
	WanderTint = UMaterialInstanceDynamic::Create(WanderMaterial, this);
	WanderTint->SetScalarParameterValue(TEXT("Strength"), 0.f);

	// Keep the existing skeleton, face, cloth simulation, outfit visibility and active LOD.
	TInlineComponentArray<UMeshComponent*> Meshes(Character);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->IsVisible() || Mesh->bHiddenInGame ||
		    (!Mesh->IsA<USkinnedMeshComponent>() && !Mesh->IsA<UStaticMeshComponent>()))
			continue;
		auto& Part = AvatarParts.AddDefaulted_GetRef();
		Part.Mesh = Mesh;
		Part.Overrides = Mesh->OverrideMaterials;
		Part.Overlay = Mesh->OverlayMaterial;
		Part.bCastShadow = Mesh->CastShadow;
		Mesh->SetOverlayMaterial(WanderTint);
	}
}

void ARetreatBuilder::EndWander()
{
	for (const auto& Part : AvatarParts)
	{
		if (auto* Mesh = Part.Mesh.Get())
		{
			Mesh->SetOverlayMaterial(Part.Overlay);
			if (!Wander.bTinted) continue;
			Mesh->EmptyOverrideMaterials();
			for (int32 I = 0; I < Part.Overrides.Num(); ++I)
				if (Part.Overrides[I]) Mesh->SetMaterial(I, Part.Overrides[I]);
			Mesh->SetCastShadow(Part.bCastShadow);
		}
	}
	if (auto* Character = Player.Get()) Character->SetRetreatWalkGait({});
	AvatarParts.Reset();
	WanderTint = nullptr;
	Wander = {};
}

void ARetreatBuilder::HoverPlayer(const FVector& Eye, const FVector& Ray)
{
	// Picking is geometric only. The pawn never participates in a placement trace.
	if (!Player.IsValid() || Wander.Cooldown > 0.f || Wander.Avoid.IsSet() || Wander.bEscaping) return;
	const auto* Capsule = Player->GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const double Radius = Capsule->GetScaledCapsuleRadius();
	const FVector End = FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() - Radius);
	FVector CursorPoint, BodyPoint;
	FMath::SegmentDistToSegmentSafe(Eye, Eye + Ray * 12000., Center - End, Center + End, CursorPoint, BodyPoint);
	if (FVector::DistSquared(CursorPoint, BodyPoint) > FMath::Square(Radius + 12.)) return;
	Wander.Avoid = CursorPoint;
	Wander.Rest = 0.f;
}

bool ARetreatBuilder::WanderStep(const FVector& From, FVector& To) const
{
	const auto* Character = Player.Get();
	const auto* Capsule = Character->GetCapsuleComponent();
	const double R = Capsule->GetScaledCapsuleRadius();
	if (!InBounds(To, FQuat::Identity, R) || GardenOverlaps(To, FQuat::Identity, FVector2D(R, R))) return false;

	const FCollisionQueryParams Query(SCENE_QUERY_STAT(RetreatWander), false, Character);
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const auto Channel = Capsule->GetCollisionObjectType();
	const FCollisionShape Shape = Capsule->GetCollisionShape();
	FHitResult Floor;
	if (!GetWorld()->SweepSingleByChannel(Floor, To + FVector(0, 0, 16), To - FVector(0, 0, 42), FQuat::Identity,
	                                      Channel, Shape, Query, Responses) ||
	    Floor.bStartPenetrating || !Character->GetCharacterMovement()->IsWalkable(Floor))
		return false;
	To.Z = Floor.Location.Z + 2.2;

	// A freshly placed wall may enclose the capsule. Allow only the initial exit from that obstruction.
	if (Wander.bEscaping || From.Equals(To, .1)) return true;
	const FVector Lift(0, 0, 3);
	return !GetWorld()->SweepTestByChannel(From + Lift, To + Lift, FQuat::Identity, Channel, Shape, Query, Responses);
}

bool ARetreatBuilder::ChooseWanderGoal(const FVector& From)
{
	const bool bDodge = Wander.Avoid.IsSet();
	const FVector Away = bDodge ? (From - Wander.Avoid.GetValue()).GetSafeNormal2D() : FVector::ZeroVector;
	const double Heading = !Away.IsNearlyZero() ? Away.Rotation().Yaw : FMath::FRandRange(-180.f, 180.f);
	const double Reach = bDodge ? 410. : FMath::FRandRange(215.f, 375.f);
	const double StartDistance = FVector::Dist2D(From, Focus);

	// Try the open side away from the pointer first. Check the whole walk, including non-blocking beds.
	for (const double Distance : {Reach, 165., 85.})
	{
		for (int32 I = 0; I < 12; ++I)
		{
			const double Turn = ((I + 1) / 2) * (I % 2 ? 30. : -30.);
			const FVector Delta = FRotator(0, Heading + Turn, 0).Vector() * Distance;
			const double EndDistance = FVector::Dist2D(From + Delta, Focus);
			if (EndDistance > FMath::Max(450., CameraDistance * .36) && EndDistance >= StartDistance &&
			    !Wander.bEscaping)
				continue;
			const int32 Steps = Wander.bEscaping ? 1 : FMath::CeilToInt32(Distance / 64.);
			FVector At = From;
			bool bClear = true;
			for (int32 J = 0; J < Steps; ++J)
			{
				FVector Next = At + Delta / Steps;
				if (!WanderStep(At, Next))
				{
					bClear = false;
					break;
				}
				At = Next;
			}
			if (!bClear) continue;
			Wander.Goal = At;
			return true;
		}
	}
	return false;
}

void ARetreatBuilder::UpdateWander(float DeltaSeconds)
{
	auto* Character = Player.Get();
	const FVector Here = Character->GetActorLocation();
	Wander.Age += DeltaSeconds;
	Wander.Cooldown = FMath::Max(0.f, Wander.Cooldown - DeltaSeconds);
	Wander.Rest -= DeltaSeconds;

	// First tint the original outfit, then exchange the fully blue overlay for translucent surfaces.
	constexpr float Transition = .26f;
	if (WanderTint)
	{
		if (!Wander.bTinted && Wander.Age >= Transition)
		{
			for (const auto& Part : AvatarParts)
				if (auto* Mesh = Part.Mesh.Get())
				{
					Mesh->SetOverlayMaterial(nullptr);
					Mesh->SetCastShadow(false);
					for (int32 I = 0; I < Mesh->GetNumMaterials(); ++I)
						Mesh->SetMaterial(I, WanderTint);
				}
			Wander.bTinted = true;
		}
		const float Target = Wander.Avoid.IsSet() || Wander.Cooldown > .5f || Wander.bEscaping ? .19f : .38f;
		Wander.Strength = !Wander.bTinted ? FMath::SmoothStep(0.f, Transition, Wander.Age)
		                                  : FMath::FInterpTo(Wander.Strength, Target, DeltaSeconds, 9.f);
		WanderTint->SetScalarParameterValue(TEXT("Strength"), Wander.Strength);
	}
	if (Wander.Age < Transition) return;

	if (Wander.bCheckSpace)
	{
		Wander.bCheckSpace = false;
		FVector Test = Here;
		Wander.bEscaping = !WanderStep(Here, Test);
		if (Wander.bEscaping)
		{
			Wander.Rest = 0.f;
			Wander.Goal.Reset();
		}
	}
	if (Wander.Avoid.IsSet() || (!Wander.Goal.IsSet() && Wander.Rest <= 0.f))
	{
		Wander.Goal.Reset();
		if (!ChooseWanderGoal(Here))
		{
			// An erased upper floor or a new room can leave no walkable route at the old height.
			FVector Spot;
			if (Wander.bEscaping && FindWanderStart(Spot))
			{
				Character->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
				Wander.bEscaping = false;
				Wander.Speed = 0.f;
				Character->SetRetreatWalkGait(0.f);
			}
			Wander.Rest = 1.f;
		}
		if (Wander.Avoid.IsSet()) Wander.Cooldown = 1.25f;
		Wander.Avoid.Reset();
	}

	const FVector Delta = Wander.Goal.Get(Here) - Here;
	if (Delta.SizeSquared2D() < 9.)
	{
		if (Wander.Goal.IsSet()) Wander.Rest = FMath::FRandRange(1.6f, 3.4f);
		Wander.Goal.Reset();
		Wander.Speed = 0.f;
	}
	else
	{
		const FRotator Facing = FMath::RInterpConstantTo(Character->GetActorRotation(),
		                                                 Delta.GetSafeNormal2D().Rotation(), DeltaSeconds, 365.f);
		const double Forward = FMath::Max(0., Facing.Vector() | Delta.GetSafeNormal2D());
		Wander.Speed = FMath::FInterpConstantTo(Wander.Speed, Wander.Cooldown > 0 ? 205.f : 143.f, DeltaSeconds, 650.f);
		const double Advance = FMath::Min(Delta.Size2D(), Wander.Speed * FMath::Min(DeltaSeconds, .1f) * Forward);
		FVector Next = Here + Delta.GetSafeNormal2D() * Advance;
		const bool bClear = WanderStep(Here, Next);
		if (bClear || Wander.bEscaping)
		{
			if (bClear)
				Wander.bEscaping = false;
			else
				Next.Z = Here.Z;
			Character->SetActorLocationAndRotation(Next, Facing, false);
		}
		else
		{
			Wander.Goal.Reset();
			Wander.Speed = 0.f;
			Wander.Rest = .2f;
		}
	}
	const float Speed = FVector::Dist2D(Here, Character->GetActorLocation()) / FMath::Max(DeltaSeconds, .001f);
	Character->SetRetreatWalkGait(FMath::Clamp(Speed / 145.f, 0.f, 1.12f));
}
