#include "Retreat/RetreatClearable.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Retreat/RetreatSubsystem.h"

ARetreatClearable::ARetreatClearable()
{
	SceneRoot->SetMobility(EComponentMobility::Static);
	VisualMesh->SetMobility(EComponentMobility::Static);
	VisualMesh->SetStaticMesh(nullptr);
	VisualMesh->SetRelativeScale3D(FVector::OneVector);
	Undergrowth = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Undergrowth"));
	Undergrowth->SetupAttachment(SceneRoot);
	Undergrowth->SetMobility(EComponentMobility::Static);
	Undergrowth->SetCollisionProfileName(TEXT("NoCollision"));
	Undergrowth->SetCanEverAffectNavigation(false);
}

ARetreatFellableTree::ARetreatFellableTree()
{
	VisualMesh->SetCollisionProfileName(TEXT("BlockAll"));
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(
		ETunaSweeperInteractionType::RetreatClear, FText::GetEmpty(), TEXT("ui.interaction.retreat_fell_tree"));
}

ARetreatWeedPatch::ARetreatWeedPatch()
{
	VisualMesh->SetCollisionProfileName(TEXT("NoCollision"));
	VisualMesh->SetCanEverAffectNavigation(false);
	InteractableComponent->SetRelativeLocation(FVector(0, 0, 45));
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(
		ETunaSweeperInteractionType::RetreatClear, FText::GetEmpty(), TEXT("ui.interaction.retreat_clear_weeds"));
}

ARetreatPathSegment::ARetreatPathSegment()
{
	Trail = CreateDefaultSubobject<UDecalComponent>(TEXT("Trail"));
	Trail->SetupAttachment(SceneRoot);
	Trail->SetRelativeRotation(FRotator(-90, 0, 0));
	Trail->DecalSize = FVector(22, 135, 185);
	Trail->SetFadeScreenSize(0.f);
	VisualMesh->SetCollisionProfileName(TEXT("NoCollision"));
	InteractableComponent->SetRelativeLocation(FVector(0, 0, 12));
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(
		ETunaSweeperInteractionType::RetreatClear, FText::GetEmpty(), TEXT("ui.interaction.retreat_lift_path"));
}

ARetreatGardenBed::ARetreatGardenBed()
{
	VisualMesh->SetCollisionProfileName(TEXT("NoCollision"));
	InteractableComponent->SetRelativeLocation(FVector(0, 0, 55));
	InteractableComponent->SetInteractionTypeDisplayNameAndStringKey(
		ETunaSweeperInteractionType::RetreatClear, FText::GetEmpty(), TEXT("ui.interaction.retreat_remove_bed"));
}

void ARetreatClearable::ApplyState(bool bCleared, bool bWritable)
{
	bCanClear = bWritable && !bCleared;
	SetActorHiddenInGame(bCleared);
	SetActorEnableCollision(!bCleared);
	InteractableComponent->SetVisibility(bCanClear, true);
	InteractableComponent->SetComponentTickEnabled(bCanClear);
}

bool ARetreatClearable::Clear()
{
	auto* Retreat = GetWorld() ? GetWorld()->GetSubsystem<URetreatSubsystem>() : nullptr;
	return bCanClear && Retreat && Retreat->Clear(*this);
}
