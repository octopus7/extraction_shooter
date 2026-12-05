#include "Settings/TunaSweeperWorkshopLanguagePacks.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"

#if WITH_TUNASWEEPER_WORKSHOP
#include "OnlineSubsystem.h"
#include "Settings/TunaSweeperBuildTargetSettings.h"
THIRD_PARTY_INCLUDES_START
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
#include "steam/steam_api.h"
#pragma pop_macro("ARRAY_COUNT")
THIRD_PARTY_INCLUDES_END
#endif

namespace TunaSweeperWorkshopLanguagePacks
{
#if WITH_DEV_AUTOMATION_TESTS
	const TMap<uint64, FString>* InstalledForTesting = nullptr;
#endif

	static void AppendFolder(uint64 ItemId, const FString& Folder, TMap<FString, FString>& Paths)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(Folder, TEXT("*.csv")), true, false);
		if (Files.Num() != 1) return;

		const FString Path = FPaths::Combine(Folder, Files[0]);
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
		if (!Reader || Reader->TotalSize() <= 0 || Reader->TotalSize() > 16 * 1024 * 1024) return;

		// Only read the CSV header when refreshing the menu, even with large packs.
		uint8 Bytes[256];
		const int32 Count = static_cast<int32>(FMath::Min<int64>(Reader->TotalSize(), sizeof(Bytes)));
		Reader->Serialize(Bytes, Count);
		int32 End = 0;
		while (End < Count && Bytes[End] != '\n' && Bytes[End] != '\r') ++End;
		if (Reader->IsError() || End == Count) return;
		FString Header;
		FFileHelper::BufferToString(Header, Bytes, End);
		FCsvParser Csv(Header);
		const auto& Rows = Csv.GetRows();
		const TCHAR* Columns[] = {TEXT("string_key"), TEXT("ko"), TEXT("en"), TEXT("context"), TEXT("translation")};
		if (Rows.Num() != 1 || Rows[0].Num() != UE_ARRAY_COUNT(Columns)) return;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Columns); ++Index)
		{
			if (FCString::Strcmp(Rows[0][Index], Columns[Index]) != 0) return;
		}
		Paths.Add(FString::Printf(TEXT("workshop:%llu"), ItemId), Path);
	}

	void AppendInstalled(TMap<FString, FString>& Paths)
	{
#if WITH_DEV_AUTOMATION_TESTS
		if (InstalledForTesting)
		{
			for (const auto& Item : *InstalledForTesting) AppendFolder(Item.Key, Item.Value, Paths);
			return;
		}
#endif
#if WITH_TUNASWEEPER_WORKSHOP
#if WITH_EDITOR
		if (GetDefault<UTunaSweeperBuildTargetSettings>()->BuildTarget != ETunaSweeperBuildTarget::SteamFull) return;
#endif
		const IOnlineSubsystem* Steam = IOnlineSubsystem::Get(TEXT("STEAM"));
		if (!Steam || Steam->GetAppId() != TEXT("5137900")) return;
		ISteamUGC* UGC = SteamUGC();
		if (!UGC) return;
		const uint32 Count = UGC->GetNumSubscribedItems();
		if (!Count || Count > MAX_int32) return;
		TArray<PublishedFileId_t> Ids;
		Ids.SetNumUninitialized(Count);
		const uint32 Written = UGC->GetSubscribedItems(Ids.GetData(), Count);
		for (uint32 Index = 0; Index < FMath::Min(Count, Written); ++Index)
		{
			const auto Id = Ids[Index];
			const uint32 State = UGC->GetItemState(Id);
			constexpr uint32 Required = k_EItemStateSubscribed | k_EItemStateInstalled;
			constexpr uint32 Busy = k_EItemStateLegacyItem | k_EItemStateDownloading | k_EItemStateDownloadPending | k_EItemStateNeedsUpdate;
			if ((State & Required) != Required || (State & Busy)) continue;
			char Folder[4096] = {};
			if (UGC->GetItemInstallInfo(Id, nullptr, Folder, sizeof(Folder), nullptr))
			{
				AppendFolder(Id, UTF8_TO_TCHAR(Folder), Paths);
			}
		}
#endif
	}
}
