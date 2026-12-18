#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DaylightCycle.generated.h"

class UPostProcessComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class AWeatherRig;
class ULocalLightComponent;
class UMaterialInstanceDynamic;
struct FWeatherSample;

/** Multipliers relative to each map's authored midday lighting. Colors are linear. */
USTRUCT(BlueprintType)
struct TUNASWEEPER_API FDaylightKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="23.99"))
	float Hour = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
	float Direct = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
	float Ambient = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.1", ClampMax="1.5"))
	float Elevation = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AzimuthOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
	float FogDensity = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor SunTint = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor SkyTint = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor ShadowGain = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor HighlightGain = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor MidtoneGain = FLinearColor::White;
};

/** One instance per gameplay world. No time is accumulated in menus, loading or paused worlds. */
UCLASS(Blueprintable)
class TUNASWEEPER_API ADaylightCycle : public AActor
{
	GENERATED_BODY()

public:
	ADaylightCycle();
	static void StartForWorld(UWorld* World);
	static bool IsOutdoorLevel(FName Level);
	static FDaylightKey Sample(const TArray<FDaylightKey>& Keys, float Hour);
	static double Advance(double Minutes, double DeltaSeconds, double SecondsPerHour);
	static float LampPower(float Hour, const FWeatherSample& Weather, bool bInterior);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Clock", meta=(ClampMin="1", Units="s"))
	float SecondsPerGameHour = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Clock", meta=(TitleProperty="Hour"))
	TArray<FDaylightKey> Keyframes;

#if WITH_EDITORONLY_DATA
	/** Scrub lighting on the running PIE actor without writing the save slot. */
	UPROPERTY(EditInstanceOnly, Category="Clock")
	bool bPreviewTime = false;
	UPROPERTY(EditInstanceOnly, Category="Clock", meta=(EditCondition="bPreviewTime", ClampMin="0", ClampMax="24"))
	float PreviewHour = 12.f;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category="Clock")
	TObjectPtr<UPostProcessComponent> Grade;

	UPROPERTY(EditDefaultsOnly, Category="Clock|Lighting")
	TObjectPtr<UMaterialInterface> StreetLampGlass;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlassInstance;

	struct FFixture
	{
		TWeakObjectPtr<ULocalLightComponent> Component;
		float Intensity;
		bool bInterior;
	};
	TArray<FFixture> Fixtures;
	float LastStreetPower = -1.f;
	float LastRoomPower = -1.f;
	void CollectFixtures(FName Level);
	void ApplyFixtures(float Hour, const FWeatherSample& Weather);

	struct FSun
	{
		TWeakObjectPtr<UDirectionalLightComponent> Component;
		float Intensity;
		FLinearColor Color;
		FRotator Rotation;
	};
	TArray<FSun> Suns;
	TWeakObjectPtr<AWeatherRig> WeatherRig;
	float LastFlash = 0;
	TWeakObjectPtr<USkyLightComponent> Sky;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	float SkyIntensity = 0.f;
	float BaseFogDensity = 0.f;
	float BaseExposureBias = 0.f;
	FLinearColor SkyColor;
	FLinearColor BaseFogColor;
	bool bOutdoors = false;
	float UntilUpdate = 0.f;
	void ApplyLight(float Hour);
};
