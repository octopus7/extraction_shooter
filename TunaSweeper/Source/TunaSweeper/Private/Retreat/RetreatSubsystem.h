#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RetreatSubsystem.generated.h"

class ARetreatClearable;
class ARetreatBuilder;
class URetreatSave;

UCLASS()
class URetreatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void OnWorldEndPlay(UWorld& InWorld) override;

	bool Clear(ARetreatClearable& Object);
	bool Flush();
	void LoadSlot(int32 Slot);
	void MarkDirty();
	ARetreatBuilder* GetBuilder() const { return Builder; }

private:
	void CheckIdle();

	UPROPERTY(Transient)
	TObjectPtr<URetreatSave> State;

	UPROPERTY(Transient)
	TObjectPtr<ARetreatBuilder> Builder;

	FTimerHandle IdleTimer;
	double NextSaveTime = 0;
	bool bDirty = false;
};
