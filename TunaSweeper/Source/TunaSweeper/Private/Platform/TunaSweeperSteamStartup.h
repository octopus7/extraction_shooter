#pragma once

namespace TunaSweeperSteamStartup
{
	// Only populated from a successfully initialized Steam subsystem. An empty
	// result (including UE's NULL fallback) must never authorize a local game.
	struct FSession
	{
		unsigned int AppId = 0;
		bool bHasAccount = false;
		bool bSubscribed = false;

		constexpr bool AllowsPlay(unsigned int RequiredAppId) const
		{
			return RequiredAppId != 0 && AppId == RequiredAppId && bHasAccount && bSubscribed;
		}
	};
}
