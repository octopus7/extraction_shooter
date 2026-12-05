#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "WheatEnemyContactSubsystem.generated.h"

class ATunaSweeperEnemyCharacter;
class AVillageCropField;

UCLASS()
class UWheatEnemyContactSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual bool IsTickable() const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FClump
	{
		TWeakObjectPtr<AVillageCropField> Field;
		FVector Position;
		double Radius;
	};
	struct FContact
	{
		TWeakObjectPtr<ATunaSweeperEnemyCharacter> Enemy;
		TArray<TWeakObjectPtr<AVillageCropField>> Fields;
	};
	TMap<FIntPoint, TArray<FClump>> Clumps;
	TArray<TWeakObjectPtr<AVillageCropField>> Fields;
	TArray<FContact> Contacts;
	float RefreshIn = 0;
	void SelectContacts(const FVector& PlayerPosition);
};
