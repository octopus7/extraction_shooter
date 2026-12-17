#include "../../TunaSweeper/Source/TunaSweeper/Private/Platform/TunaSweeperSteamStartup.h"
#include <cstdio>

int main()
{
	using TunaSweeperSteamStartup::FSession;
	constexpr unsigned int Full = 5137900;
	constexpr unsigned int Demo = 5158070;
	constexpr FSession Licensed{Full, true, true};
	constexpr struct
	{
		const char* Label;
		FSession Session;
		unsigned int Required;
		bool Allowed;
	} Cases[] = {
		{"Steam unavailable / NULL fallback", {}, Full, false},
		{"local App ID file without Steam", {Full, false, false}, Full, false},
		{"account without a license", {Full, true, false}, Full, false},
		{"license without a save account", {Full, false, true}, Full, false},
		{"demo license", {Demo, true, true}, Full, false},
		{"development App ID", {480, true, true}, Full, false},
		{"unknown App ID", {0, true, true}, Full, false},
		{"missing target App ID", {0, true, true}, 0, false},
		{"licensed account, including offline mode", Licensed, Full, true},
	};

	int Failures = 0;
	for (const auto& Test : Cases)
	{
		if (Test.Session.AllowsPlay(Test.Required) != Test.Allowed)
		{
			std::printf("FAIL: %s\n", Test.Label);
			++Failures;
		}
	}
	std::printf("Steam full game startup: %zu cases, %d failures\n", sizeof(Cases) / sizeof(Cases[0]), Failures);
	return Failures != 0;
}
