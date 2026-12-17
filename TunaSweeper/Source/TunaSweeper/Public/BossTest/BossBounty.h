#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BossBounty.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USoundBase;
struct FBountyGlints;

// A physical reward for the two isolated encounters. It has no loot table,
// inventory side effects, save identifier or interaction UI.
UCLASS(Transient, NotBlueprintable)
class TUNASWEEPER_API ABossBounty : public AActor
{
	GENERATED_BODY()

public:
	ABossBounty();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Drop(FVector Body, bool bSwamp);
	void ResetDrop();
	void Frame(const FVector& Player, FVector& Focus, float& Distance, FRotator& View) const;
	bool IsReady() const { return bActive && Time >= .37f && OpeningTime < 0.f; }
	bool IsOpen() const { return OpeningTime >= .72f; }
	FVector LandingPoint() const { return Landing; }

private:
	void TryOpen();
	bool InReach(const APawn* Pawn) const;
	UPROPERTY() TObjectPtr<UBoxComponent> Blocker;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Case;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY() TObjectPtr<USoundBase> LandSound;
	UPROPERTY() TObjectPtr<USoundBase> OpenSound;
	TSharedPtr<FBountyGlints> Glints;
	FVector Landing = FVector::ZeroVector;
	float Time = 0.f;
	float OpeningTime = -1.f;
	bool bActive = false;
	bool bInSwamp = false;
};
