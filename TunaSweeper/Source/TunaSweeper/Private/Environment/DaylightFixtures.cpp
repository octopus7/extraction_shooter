#include "Environment/DaylightCycle.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Light.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Settings/TunaSweeperRaidLevels.h"
#include "WeatherRig.h"

float ADaylightCycle::LampPower(float Hour, const FWeatherSample& Weather, bool bInterior)
{
	// Use the blended sky, never the instantaneous brightness of a lightning flash.
	const float Precipitation = FMath::Max3(Weather.Rain, Weather.Storm, Weather.Snow * .85f);
	const float Darkness = FMath::Clamp(.55f * Weather.Cloud + .65f * Precipitation, 0.f, 1.f);
	const float Extension = Darkness * 1.5f + (bInterior ? .75f : 0.f);
	const float Dawn = 1.f - FMath::SmoothStep(5.5f + Extension, 6.75f + Extension, Hour);
	const float Dusk = FMath::SmoothStep(17.75f - Extension, 18.75f - Extension, Hour);
	const float DayPower = FMath::SmoothStep(bInterior ? .32f : .55f, 1.f, Darkness);
	return FMath::Lerp(DayPower, 1.f, FMath::Max(Dawn, Dusk));
}

void ADaylightCycle::CollectFixtures(FName Level)
{
	const bool bVillage = TunaSweeperRaidLevels::RegionForLevel(Level) == TunaSweeperRaidLevels::Village;
	TArray<UPointLightComponent*> StreetLights;
	TArray<UStaticMeshComponent*> Posts;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->ActorHasTag(TEXT("ManualLight"))) continue;
		if (bVillage && Actor->IsA<AStaticMeshActor>())
		{
			auto* Mesh = CastChecked<AStaticMeshActor>(Actor)->GetStaticMeshComponent();
			if (Mesh && Mesh->GetStaticMesh())
			{
				const FName Name = Mesh->GetStaticMesh()->GetFName();
				if (Name == TEXT("SM_Prairie_VillageStreetLamp") || Name == TEXT("SM_VillageStreetLamp"))
					Posts.Add(Mesh);
			}
		}

		// Only standalone map lights and explicitly selected components participate.
		// Garage power, candles, hearths, projected sunlight and transient effects own their light.
		TInlineComponentArray<ULocalLightComponent*> Lights(Actor);
		for (auto* Light : Lights)
		{
			if (Light->Mobility == EComponentMobility::Static || !Light->IsVisible() ||
				Light->ComponentHasTag(TEXT("ManualLight"))) continue;
			const bool bRoom = Light->GetFName() == TEXT("WarmDiningRoomBounce") ||
				Light->ComponentHasTag(TEXT("AutoRoomLight")) || Actor->ActorHasTag(TEXT("AutoRoomLight"));
			const bool bStreet = Light->ComponentHasTag(TEXT("AutoStreetLight")) ||
				Actor->ActorHasTag(TEXT("AutoStreetLight")) || Actor->ActorHasTag(TEXT("VillageStreet_Light"));
			const bool bMapLight = (bVillage || !bOutdoors) && Actor->IsA<ALight>() && Actor->IsNetStartupActor();
			if (!bRoom && !bStreet && !bMapLight) continue;
			Fixtures.Add({Light, Light->Intensity, bRoom || (!bStreet && !bOutdoors)});
			if (Actor->ActorHasTag(TEXT("VillageStreet_Light")))
				if (auto* Point = Cast<UPointLightComponent>(Light)) StreetLights.Add(Point);
		}
	}

	// The two village models have different glass geometry. Work in mesh space so
	// the smaller, rotated Prairie posts keep their bulb centered as well.
	for (auto* Post : Posts)
	{
		const bool bPrairie = Post->GetStaticMesh()->GetFName() == TEXT("SM_Prairie_VillageStreetLamp");
		const FVector Center = bPrairie ? FVector(78.63, 0, 291.6) : FVector(76, 0, 293);
		const FVector Position = Post->GetComponentTransform().TransformPosition(Center);
		const int32 Index = StreetLights.IndexOfByPredicate([Position](const auto* Light)
		{
			return FVector::DistSquared(Position, Light->GetComponentLocation()) < FMath::Square(40.);
		});
		if (Index != INDEX_NONE)
		{
			StreetLights[Index]->SetWorldLocation(Position);
			StreetLights.RemoveAtSwap(Index);
		}
		else
		{
			auto* Bulb = NewObject<UPointLightComponent>(Post->GetOwner(), NAME_None, RF_Transient);
			Bulb->SetupAttachment(Post);
			Bulb->SetRelativeLocation(Center);
			Bulb->SetMobility(EComponentMobility::Movable);
			Bulb->SetIntensityUnits(ELightUnits::Lumens);
			Bulb->SetIntensity(860.f);
			Bulb->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 231, 200)));
			Bulb->SetAttenuationRadius(670.f);
			Bulb->SetCastShadows(false);
			Bulb->RegisterComponent();
			Fixtures.Add({Bulb, Bulb->Intensity, false});
		}
		if (!StreetLampGlass || Post->GetOverlayMaterial()) continue;
		if (!GlassInstance)
		{
			GlassInstance = UMaterialInstanceDynamic::Create(StreetLampGlass, this);
			GlassInstance->SetScalarParameterValue(TEXT("GlassHeight"), Center.Z);
			GlassInstance->SetScalarParameterValue(TEXT("GlassHalfHeight"), bPrairie ? 19.f : 8.f);
		}
		Post->SetOverlayMaterial(GlassInstance);
	}
}

void ADaylightCycle::ApplyFixtures(float Hour, const FWeatherSample& Weather)
{
	if (Fixtures.IsEmpty()) return;
	const float Street = LampPower(Hour, Weather, false);
	// The underground base has no sunlight. Retain enough ambient light for navigation.
	const float Room = FMath::Lerp(bOutdoors ? 0.f : .4f, 1.f, LampPower(Hour, Weather, true));
	if (Street == LastStreetPower && Room == LastRoomPower) return;
	for (const auto& Fixture : Fixtures)
	{
		if (auto* Light = Fixture.Component.Get())
			Light->SetIntensity(Fixture.Intensity * (Fixture.bInterior ? Room : Street));
	}
	if (GlassInstance && Street != LastStreetPower)
		GlassInstance->SetScalarParameterValue(TEXT("LampPower"), Street);
	LastStreetPower = Street;
	LastRoomPower = Room;
}
