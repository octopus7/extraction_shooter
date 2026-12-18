#include "Environment/DaylightCycle.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Game/TunaSweeperGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Settings/TunaSweeperRaidLevels.h"
#include "Environment/WeatherSession.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ADaylightCycle::ADaylightCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("TimeOfDayGrade"));
	SetRootComponent(Grade);
	Grade->bUnbound = true;
	Grade->Priority = 5.f;
	Grade->bEnabled = false;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glass(TEXT("/Game/Core/M_StreetLampGlass.M_StreetLampGlass"));
	StreetLampGlass = Glass.Object;

	// Night keeps a cool readable floor. Avoid grazing the horizon or flipping the sun at midnight.
	Keyframes = {
		{ 0, .30f, .52f, .62f, 0, 1.2f, {.43f,.60f,1}, {.50f,.68f,1}, {.78f,.87f,1.08f}, {.88f,.94f,1.08f}, {.72f,.81f,1} },
		{ 4, .29f, .50f, .47f,-35,1.5f, {.47f,.58f,1}, {.58f,.62f,1}, {.82f,.83f,1.08f}, {.93f,.95f,1.08f}, {.77f,.81f,1} },
		{ 6, .65f, .85f, .32f,-66,2.1f, {1,.63f,.52f}, {.71f,.79f,1}, {.88f,.90f,1.1f}, {1.09f,.98f,.93f}, {1,.95f,1.03f} },
		{ 8, .94f, 1, .65f,-43,1.35f, {1,.92f,.78f}, {.86f,.97f,1}, {.94f,1,1.03f}, {1.04f,1.02f,.97f}, {1,1.03f,1} },
		{ 12, 1, 1, 1, 0, 1 },
		{ 16, 1, .98f, .68f,35,1, {1,.84f,.62f}, {.91f,.94f,1}, {.98f,.97f,1.04f}, {1.06f,1,.94f}, {1.03f,1,.97f} },
		{ 18, .89f, .86f, .31f,61,1.3f, {1,.48f,.24f}, {.77f,.72f,1}, {.93f,.86f,1.12f}, {1.13f,.97f,.84f}, {1.08f,.94f,.93f} },
		{ 19.5f, .48f,.66f,.37f,52,1.25f, {.78f,.60f,.91f}, {.58f,.69f,1}, {.83f,.84f,1.1f}, {1.03f,.93f,1}, {.86f,.86f,1.04f} },
		{ 21, .31f,.52f,.53f,32,1.2f, {.43f,.60f,1}, {.50f,.68f,1}, {.78f,.87f,1.08f}, {.88f,.94f,1.08f}, {.72f,.81f,1} }
	};
}

bool ADaylightCycle::IsOutdoorLevel(FName Level)
{
	const FName Region = TunaSweeperRaidLevels::RegionForLevel(Level);
	return Region == TunaSweeperRaidLevels::Forest || Region == TunaSweeperRaidLevels::Village ||
		Region == TunaSweeperRaidLevels::Plains || Level == TEXT("DemoRaidMap") || Level == TEXT("DemoBoxRaidMap");
}

void ADaylightCycle::StartForWorld(UWorld* World)
{
	if (!World || !World->IsGameWorld()) return;
	const FName Level(*UGameplayStatics::GetCurrentLevelName(World, true));
	if (!IsOutdoorLevel(Level) && Level != TunaSweeperBuildFlavor::GetBunkerLevelName() &&
		Level != TEXT("RaidAntCave")) return;
	if (TActorIterator<ADaylightCycle> Existing(World); Existing) return;
	UClass* Class = LoadClass<ADaylightCycle>(nullptr, TEXT("/Game/Core/BP_DaylightCycle.BP_DaylightCycle_C"));
	if (!ensure(Class)) return;
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	World->SpawnActor<ADaylightCycle>(Class, Spawn);
}

double ADaylightCycle::Advance(double Minutes, double DeltaSeconds, double SecondsPerHour)
{
	return FMath::Fmod(Minutes + 60.0 * FMath::Max(0.0, DeltaSeconds) / FMath::Max(1.0, SecondsPerHour), 1440.0);
}

FDaylightKey ADaylightCycle::Sample(const TArray<FDaylightKey>& Keys, float Hour)
{
	// Search cyclically so array order is editable and the last sample blends into the first.
	const FDaylightKey* A = nullptr;
	const FDaylightKey* B = nullptr;
	float Before = 25, After = 25;
	for (const auto& Key : Keys)
	{
		const float Elapsed = FMath::Fmod(24.f + Hour - Key.Hour, 24.f);
		if (Elapsed < Before) { Before = Elapsed; A = &Key; }
		if (24.f - Elapsed < After) { After = 24.f - Elapsed; B = &Key; }
	}
	if (!A || !B) return {};
	const float T = FMath::SmoothStep(0.f, Before + After, Before);
	return { Hour, FMath::Lerp(A->Direct, B->Direct, T), FMath::Lerp(A->Ambient, B->Ambient, T),
		FMath::Lerp(A->Elevation, B->Elevation, T), FMath::Lerp(A->AzimuthOffset, B->AzimuthOffset, T),
		FMath::Lerp(A->FogDensity, B->FogDensity, T), FMath::Lerp(A->SunTint, B->SunTint, T),
		FMath::Lerp(A->SkyTint, B->SkyTint, T), FMath::Lerp(A->ShadowGain, B->ShadowGain, T),
		FMath::Lerp(A->HighlightGain, B->HighlightGain, T), FMath::Lerp(A->MidtoneGain, B->MidtoneGain, T) };
}

void ADaylightCycle::BeginPlay()
{
	Super::BeginPlay();
	const FName Level(*UGameplayStatics::GetCurrentLevelName(this, true));
	bOutdoors = IsOutdoorLevel(Level);
	if (auto* Session = GetGameInstance()->GetSubsystem<UWeatherSession>())
		Session->SecondsPerGameHour = SecondsPerGameHour;
	if (bOutdoors || Level == TunaSweeperBuildFlavor::GetBunkerLevelName())
		CollectFixtures(Level);
	if (!bOutdoors)
	{
		if (const auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
			ApplyLight(Game->GetDayMinutes() / 60.);
		return;
	}

	for (TActorIterator<AWeatherRig> It(GetWorld()); It; ++It) { WeatherRig=*It; break; }
	if (!WeatherRig.IsValid())
	{
		if (UClass* Type=LoadClass<AWeatherRig>(nullptr,TEXT("/EnvironmentWeather/BP_WeatherRig.BP_WeatherRig_C")))
		{
			WeatherRig = GetWorld()->SpawnActor<AWeatherRig>(Type);
			// Map-authored rigs keep their own preset. Only resume the automatic outdoor rig.
			auto* Session = GetGameInstance()->GetSubsystem<UWeatherSession>();
			if (Session && Session->State && WeatherRig.IsValid())
				WeatherRig->Resume(Session->State.GetValue(), Session->Preset);
		}
	}
	if (WeatherRig.IsValid()) AddTickPrerequisiteActor(WeatherRig.Get());

	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		auto* C = It->FindComponentByClass<UDirectionalLightComponent>();
		if (C && C->Mobility == EComponentMobility::Movable && C->IsVisible())
			Suns.Add({C, C->Intensity, C->GetLightColor(), C->GetComponentRotation()});
	}
	Suns.Sort([](const FSun& A, const FSun& B) { return A.Intensity > B.Intensity; });
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		auto* C = It->GetLightComponent();
		if (!C || C->Mobility != EComponentMobility::Movable || !C->IsVisible()) continue;
		Sky = C;
		SkyColor = C->GetLightColor();
		SkyIntensity = C->Intensity;
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		auto* C = It->GetComponent();
		if (!C || !C->IsVisible()) continue;
		Fog = C;
		BaseFogDensity = C->FogDensity;
		BaseFogColor = C->FogInscatteringLuminance;
		break;
	}
	// Retain every map's LUT and coastal volume. Compensate for eye adaptation only
	// on levels with automatic exposure, which otherwise brighten night back to daytime.
	if (Level == TEXT("RaidPlains") || Level == TEXT("DemoRaidMap") || Level == TEXT("DemoBoxRaidMap"))
	{
		BaseExposureBias = Grade->Settings.AutoExposureBias;
		for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
		{
			if (It->bEnabled && It->bUnbound && It->Settings.bOverride_AutoExposureBias)
				BaseExposureBias = It->Settings.AutoExposureBias;
		}
		Grade->Settings.bOverride_AutoExposureBias = true;
	}
	Grade->Settings.bOverride_ColorGainShadows = true;
	Grade->Settings.bOverride_ColorGainMidtones = true;
	Grade->Settings.bOverride_ColorGainHighlights = true;
	if (const auto* Game = GetGameInstance<UTunaSweeperGameInstance>())
		ApplyLight(Game->GetDayMinutes() / 60.);
}

void ADaylightCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* Game = GetGameInstance<UTunaSweeperGameInstance>();
	if (!Game || DeltaSeconds <= 0) return;
#if WITH_EDITORONLY_DATA
	if (bPreviewTime && GetWorld()->WorldType == EWorldType::PIE)
	{
		ApplyLight(PreviewHour);
		return;
	}
#endif
	if (auto* Session = Game->GetSubsystem<UWeatherSession>())
	{
		if (auto* Rig = WeatherRig.Get())
		{
			Session->State = Rig->GetState();
			Session->Preset = Rig->Preset;
		}
		else Session->Advance(DeltaSeconds);
	}
	Game->DayMinutes = Advance(Game->DayMinutes, DeltaSeconds, SecondsPerGameHour);
	UntilUpdate -= DeltaSeconds;
	const float Flash=WeatherRig.IsValid()?WeatherRig->GetFlash():0.f;
	if ((!bOutdoors && Fixtures.IsEmpty()) || (UntilUpdate > 0 && LastFlash==Flash)) return;
	UntilUpdate = .1f;
	ApplyLight(Game->DayMinutes / 60.);
}

void ADaylightCycle::ApplyLight(float Hour)
{
	if (!bOutdoors)
	{
		const auto* Session = GetGameInstance()->GetSubsystem<UWeatherSession>();
		ApplyFixtures(Hour, Session && Session->State ? Session->State->Current : FWeatherSample{});
		return;
	}
	const FWeatherSample Weather = WeatherRig.IsValid() ? WeatherRig->GetSample() : FWeatherSample{};
	ApplyFixtures(Hour, Weather);
	FDaylightKey Key = Sample(Keyframes, Hour);
	if (const auto* Rig=WeatherRig.Get())
	{
		LastFlash=Rig->GetFlash();
		const float Cloud=Weather.Cloud;
		const float Rain=Weather.Rain;
		Key.Direct*=1.f-.64f*Cloud-.18f*Rain;
		Key.Direct+=LastFlash*2.7f;
		Key.Ambient*=1.f+.12f*Cloud-.18f*Rain;
		Key.Ambient+=LastFlash*.7f;
		const float Snow=Weather.Snow;
		Key.FogDensity*=1.f+Cloud*1.35f+Rain*2.3f+Snow*1.6f;
		Key.Ambient*=1.f+Snow*.19f;
		Key.HighlightGain*=FMath::Lerp(FLinearColor::White,FLinearColor(.93f,.967f,1.f),Snow);
		Key.SunTint=FMath::Lerp(Key.SunTint,FLinearColor(.69f,.82f,1),Cloud*.67f);
		Key.SkyTint*=FMath::Lerp(FLinearColor::White,FLinearColor(.66f,.81f,1.f),Cloud);
		Key.MidtoneGain*=FMath::Lerp(FLinearColor::White,FLinearColor(.85f,.93f,1.04f),Cloud);
		Key.ShadowGain*=FMath::Lerp(FLinearColor::White,FLinearColor(1.11f,1.13f,1.17f),Cloud);
		Grade->Settings.bOverride_ColorSaturation=Cloud>0 || Rain>0 || Snow>0;
		Grade->Settings.ColorSaturation=FVector4(1,1,1,1-.16f*Cloud-.08f*Rain-.1f*Snow);
	}
	for (int32 Index = 0; Index < Suns.Num(); ++Index)
	{
		const FSun& Base = Suns[Index];
		auto* C = Base.Component.Get();
		if (!C) continue;
		const bool bPrimary = Index == 0;
		C->SetIntensity(Base.Intensity * (bPrimary ? Key.Direct : Key.Ambient));
		C->SetLightColor(Base.Color * (bPrimary ? Key.SunTint : Key.SkyTint));
		if (bPrimary)
		{
			FRotator R = Base.Rotation;
			R.Pitch = FMath::Clamp(R.Pitch * Key.Elevation, -89., -12.);
			R.Yaw += Key.AzimuthOffset;
			C->SetWorldRotation(R);
		}
	}
	if (auto* C = Sky.Get())
	{
		C->SetIntensity(SkyIntensity * Key.Ambient);
		C->SetLightColor(SkyColor * Key.SkyTint);
	}
	if (auto* C = Fog.Get())
	{
		C->SetFogDensity(BaseFogDensity * Key.FogDensity);
		C->SetFogInscatteringColor(BaseFogColor * Key.SkyTint);
	}
	Grade->bEnabled = true;
	if (Grade->Settings.bOverride_AutoExposureBias)
		Grade->Settings.AutoExposureBias = BaseExposureBias + 1.3f * FMath::Log2(FMath::Clamp(Key.Direct, .15f, 1.f));
	Grade->Settings.ColorGainShadows = FVector4(Key.ShadowGain);
	Grade->Settings.ColorGainMidtones = FVector4(Key.MidtoneGain);
	Grade->Settings.ColorGainHighlights = FVector4(Key.HighlightGain);
}
