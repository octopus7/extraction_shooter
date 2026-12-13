#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WeatherRig.h"
#include "WeatherSession.generated.h"

/** Weather carries between gameplay maps for this play session. No actor, FX or timer travels. */
UCLASS()
class UWeatherSession final : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	TOptional<FWeatherBlend> State;
	UPROPERTY(Transient) TObjectPtr<UWeatherPreset> Preset;
	float SecondsPerGameHour = 300.f;

	void Clear()
	{
		State.Reset();
		Preset = nullptr;
	}

	void Advance(double Seconds)
	{
		if (State) State->Advance(Seconds);
	}
};
