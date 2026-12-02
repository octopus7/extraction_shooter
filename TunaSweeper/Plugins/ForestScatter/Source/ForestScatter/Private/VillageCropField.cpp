#include "VillageCropField.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AVillageCropField::AVillageCropField()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;
	PrimaryActorTick.TickInterval = 0.25f;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Wheat = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Wheat"));
	SetRootComponent(Wheat);
	Wheat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wheat->SetCanEverAffectNavigation(false);
	Fences = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fences"));
	Fences->SetupAttachment(Wheat);
	Fences->SetCollisionProfileName(TEXT("BlockAll"));
	CompanionCrop = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CompanionCrop"));
	CompanionCrop->SetupAttachment(Wheat);
	CompanionCrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CompanionCrop->SetCanEverAffectNavigation(false);
}

void AVillageCropField::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bNear = Pawn && Wheat->Bounds.GetBox().ComputeSquaredDistanceToPoint(Pawn->GetActorLocation()) < FMath::Square(550.0);
	if (!bNear)
	{
		if (bContactActive)
		{
			Wheat->SetCustomPrimitiveDataVector4(0, FVector4(0, 0, 0, 0));
			Wheat->SetCustomPrimitiveDataVector4(4, FVector4(0, 0, 0, 0));
			bContactActive = false;
			SetActorTickInterval(0.25f);
		}
		return;
	}

	const FVector Position = Pawn->GetNavAgentLocation();
	if (!bContactActive || FVector::DistSquared(WakePosition, Position) > FMath::Square(220.0))
	{
		WakePosition = Position;
		SetActorTickInterval(0.f);
	}
	else
	{
		WakePosition = FMath::VInterpTo(WakePosition, Position, DeltaSeconds, 7.f);
	}
	bContactActive = true;
	// M_Wheat reads two world-space positions and their active flags from the entire stand.
	Wheat->SetCustomPrimitiveDataVector4(0, FVector4(Position, 1.0));
	Wheat->SetCustomPrimitiveDataVector4(4, FVector4(WakePosition, 1.0));
}
