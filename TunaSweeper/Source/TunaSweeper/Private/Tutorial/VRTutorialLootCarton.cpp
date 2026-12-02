#include "Tutorial/VRTutorialLootCarton.h"

#include "Components/StaticMeshComponent.h"
#include "Interaction/TunaSweeperInteractableComponent.h"

AVRTutorialLootCarton::AVRTutorialLootCarton()
{
	ContainerDefinitionId = DefinitionId;
	VisualMesh->SetRelativeTransform(FTransform::Identity);
	VisualMesh->SetCanEverAffectNavigation(false);
	LidMesh->SetStaticMesh(nullptr);
	LidMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LidMesh->SetCanEverAffectNavigation(false);
	OpenLidRelativeRotation = FRotator::ZeroRotator;
	OpenAnimationDuration = 0.f;
	InteractableComponent->SetRelativeLocation(FVector(0.f, 0.f, 18.f));
}
