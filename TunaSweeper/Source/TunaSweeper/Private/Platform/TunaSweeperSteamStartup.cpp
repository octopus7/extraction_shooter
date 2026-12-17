#include "Platform/TunaSweeperSteamStartup.h"

#if WITH_TUNASWEEPER_STEAM_FULL

#include "CoreMinimal.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "OnlineSubsystem.h"
#include "Serialization/Csv/CsvParser.h"
#include "Settings/TunaSweeperLanguage.h"
#include "SteamSharedModule.h"

THIRD_PARTY_INCLUDES_START
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
#include "steam/steam_api.h"
#pragma pop_macro("ARRAY_COUNT")
THIRD_PARTY_INCLUDES_END

namespace TunaSweeperSteamStartup
{
	static constexpr uint32 FullAppId = UE_PROJECT_STEAMSHIPPINGID;
	static_assert(FullAppId != 0);
	static bool bLaunchChecked = false;

	// The installed engine's precompiled Steam plugin may not have our shipping
	// App ID. Run the project's check before OnlineSubsystem starts at PostConfigInit.
	// SteamShared loads the DLL here; UE still owns SteamAPI_Init and shutdown.
	static const FDelayedAutoRegisterHelper CheckLaunch(EDelayedRegisterRunPhase::EarliestPossiblePluginsLoaded, []
	{
		FSteamSharedModule* Shared = FModuleManager::LoadModulePtr<FSteamSharedModule>(TEXT("SteamShared"));
		if (!Shared || !Shared->AreSteamDllsLoaded()) return;
		if (SteamAPI_RestartAppIfNecessary(FullAppId))
		{
			FPlatformMisc::RequestExitWithStatus(false, 0);
			return;
		}
		// A development steam_appid.txt also returns false. It grants no access.
		bLaunchChecked = true;
	});

	static FSession ReadSession()
	{
		const IOnlineSubsystem* Steam = IOnlineSubsystem::Get();
		if (!Steam || Steam->GetSubsystemName() != FName(TEXT("STEAM"))) return {};

		const IOnlineIdentityPtr Identity = Steam->GetIdentityInterface();
		const FUniqueNetIdPtr Account = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
		ISteamUtils* Utils = SteamUtils();
		ISteamApps* Apps = SteamApps();
		if (!Utils || !Apps) return {};

		// Use the same local identity as Steam Auto-Cloud. BLoggedOn() would also
		// reject licensed users running the Steam client in offline mode.
		return {Utils->GetAppID(), Account.IsValid() && Account->IsValid(), Apps->BIsSubscribed()};
	}

	static void ShowAccessError()
	{
		// The object system (including the text subsystem) isn't available yet.
		// Read the same UI table directly without mounting Workshop packs.
		ETunaSweeperItemTextLanguage Language = ETunaSweeperItemTextLanguage::English;
		FString Code;
		if (!GConfig->GetString(TunaSweeperLanguage::SectionName, TunaSweeperLanguage::LanguageKey, Code, GGameUserSettingsIni)
			|| !TunaSweeperLanguage::TryParseLanguageCode(Code, Language))
		{
			TunaSweeperLanguage::TryParseLanguageCode(FPlatformMisc::GetDefaultLanguage(), Language);
		}
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *(FPaths::ProjectContentDir() / TEXT("Data/UITextStrings.csv")))) return;
		FCsvParser Csv(Contents);
		const auto& Rows = Csv.GetRows();
		if (Rows.IsEmpty()) return;
		const int32 Column = Rows[0].IndexOfByPredicate([Language](const TCHAR* Name)
		{
			return FCString::Stricmp(Name, TunaSweeperLanguage::ToLanguageCode(Language)) == 0;
		});
		for (const auto& Row : Rows)
		{
			if (Row.Num() != 7 || FCString::Strcmp(Row[0], TEXT("ui.steam.startup_failed")) != 0) continue;
			const TCHAR* Text = Row.IsValidIndex(Column) && *Row[Column] ? Row[Column] : Row[2];
			FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text));
			return;
		}
	}

	// PostConfigInit has started the default online subsystem. Reject unavailable
	// Steam before any game class defaults, maps, or save systems are loaded.
	static const FDelayedAutoRegisterHelper CheckAccess(EDelayedRegisterRunPhase::PreRHIInit, []
	{
		if (IsEngineExitRequested()) return;
		if (bLaunchChecked && ReadSession().AllowsPlay(FullAppId)) return;

		UE_LOG(LogTemp, Error, TEXT("Steam full game access could not be verified. Exiting before game initialization."));
		ShowAccessError();
		FPlatformMisc::RequestExitWithStatus(false, 1);
	});
}

#endif
