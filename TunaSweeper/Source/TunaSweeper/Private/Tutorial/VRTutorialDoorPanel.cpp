#include "Tutorial/VRTutorialDoorPanel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Tutorial/VRTutorialDirector.h"
#include "UObject/ConstructorHelpers.h"

AVRTutorialDoorPanel::AVRTutorialDoorPanel()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Panel(TEXT("/Game/Environment/TutorialResearchFacility/Meshes/SM_TRF_CardReader.SM_TRF_CardReader"));
	VisualMesh->SetStaticMesh(Panel.Object);
	VisualMesh->SetRelativeScale3D(FVector::OneVector);
	VisualMesh->SetRelativeLocation(FVector::ZeroVector);
	InteractableComponent->SetRelativeLocation(FVector(0, 0, 20));
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(ETunaSweeperInteractionType::TrainingDoorPanel, FText::GetEmpty(), TEXT("ui.training.open_powered_door"));
}

bool AVRTutorialDoorPanel::Use(APawn* Pawn)
{
	auto* Director = AVRTutorialDirector::Find(this);
	return Director && IsWithinInteractionDistance(Pawn) && Director->OpenRemoteDoor();
}
