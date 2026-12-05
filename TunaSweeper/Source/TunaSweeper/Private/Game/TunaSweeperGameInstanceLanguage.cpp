#include "TunaSweeperGameInstanceShared.h"
#include "Settings/TunaSweeperBuildFlavor.h"
#include "Misc/CommandLine.h"
#include "Serialization/Csv/CsvParser.h"
#include "Settings/TunaSweeperWorkshopLanguagePacks.h"

namespace
{
	FString QuoteCsvCell(const FString& Cell)
	{
		return TEXT("\"") + Cell.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"");
	}

	FString LocalPackDirectory()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("LanguagePacks"), TunaSweeperBuildFlavor::GetName().ToString());
	}
}

bool UTunaSweeperGameInstance::ExportLocalLanguageTemplate()
{
	TArray<FString> Sources;
	TunaSweeperBuildFlavor::GetQuestTextStringPaths(Sources);
	Sources.Add(TunaSweeperBuildFlavor::GetScenarioTextStringsPath());
	for (const TCHAR* File : {TEXT("UITextStrings.csv"), TEXT("ItemNameStrings.csv"), TEXT("MemoTextStrings.csv"), TEXT("DifficultyTextStrings.csv")})
	{
		Sources.Add(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data"), File));
	}

	TMap<FName, FString> Lines;
	for (const FString& Path : Sources)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *Path)) return false;
		FCsvParser Csv(Contents);
		const auto& Rows = Csv.GetRows();
		const FString Context = FPaths::GetBaseFilename(Path);
		for (int32 Index = 1; Index < Rows.Num(); ++Index)
		{
			const auto& Row = Rows[Index];
			if (Row.Num() != 7 || !*Row[0]) return false;
			Lines.Add(FName(Row[0]), FString::Join(TArray<FString>{QuoteCsvCell(Row[0]), QuoteCsvCell(Row[1]),
				QuoteCsvCell(Row[2]), QuoteCsvCell(Context), FString()}, TEXT(",")));
		}
	}
	Lines.KeySort(FNameLexicalLess());
	FString Output = TEXT("string_key,ko,en,context,translation\r\n");
	for (const auto& Line : Lines)
	{
		Output += Line.Value + TEXT("\r\n");
	}
	const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("LanguagePackTemplates"), TunaSweeperBuildFlavor::GetName().ToString());
	IFileManager::Get().MakeDirectory(*Directory, true);
	return FFileHelper::SaveStringToFile(Output, *FPaths::Combine(Directory, TEXT("template.csv")), FFileHelper::EEncodingOptions::ForceUTF8);
}

namespace
{
	TMap<FString, FString> DiscoverPackPaths()
	{
		TMap<FString, FString> Paths;
		const FString Local = LocalPackDirectory();
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(Local, TEXT("*.csv")), true, false);
		for (const FString& File : Files)
		{
			Paths.Add(FPaths::GetBaseFilename(File), FPaths::Combine(Local, File));
		}
		TunaSweeperWorkshopLanguagePacks::AppendInstalled(Paths);
		return Paths;
	}
}

TArray<FString> UTunaSweeperGameInstance::GetLocalLanguagePacks(TMap<FString, FString>* OutLabels)
{
	const auto Paths = DiscoverPackPaths();
	TArray<FString> Ids;
	Paths.GetKeys(Ids);
	Ids.Sort();
	if (OutLabels)
	{
		OutLabels->Reset();
		for (const auto& Pack : Paths)
		{
			FString ItemId;
			const FString Label = Pack.Key.Split(TEXT(":"), nullptr, &ItemId)
				? FString::Printf(TEXT("%s (#%s)"), *FPaths::GetBaseFilename(Pack.Value), *ItemId)
				: Pack.Key;
			OutLabels->Add(Pack.Key, Label);
		}
	}
	return Ids;
}

bool UTunaSweeperGameInstance::SelectLocalLanguagePack(const FString& Name, bool bSaveImmediately)
{
	const auto Paths = DiscoverPackPaths();
	const FString* Path = Paths.Find(Name);
	FString Contents;
	if (!Path || !FFileHelper::LoadFileToString(Contents, **Path)) return false;
	FCsvParser Csv(Contents);
	const auto& Rows = Csv.GetRows();
	if (Rows.IsEmpty() || Rows[0].Num() != 5 || FCString::Strcmp(Rows[0][0], TEXT("string_key")) ||
		FCString::Strcmp(Rows[0][4], TEXT("translation"))) return false;

	TMap<FName, FText> Translations;
	for (int32 Index = 1; Index < Rows.Num(); ++Index)
	{
		const auto& Row = Rows[Index];
		if (Row.Num() != 5) return false;
		const FString Value = FString(Row[4]).TrimStartAndEnd();
		if (!Value.IsEmpty()) Translations.Add(FName(Row[0]), FText::FromString(Value));
	}

	const FString PreviousPack = ActiveLocalPack;
	ActiveLocalPack = Name;
	if (bSaveImmediately && !SaveGlobalLanguageSetting(ETunaSweeperItemTextLanguage::LocalPack))
	{
		ActiveLocalPack = PreviousPack;
		return false;
	}
	LocalPackText = MoveTemp(Translations);
	CurrentTextLanguage = ETunaSweeperItemTextLanguage::LocalPack;
	ApplyCurrentLanguageCulture();
	OnLanguageChanged.Broadcast();
	return true;
}

FText UTunaSweeperGameInstance::ResolveLocalPackText(FName Key, const FText& English) const
{
	const FText* Text = LocalPackText.Find(Key);
	return Text ? *Text : English;
}

void UTunaSweeperGameInstance::SetCurrentTextLanguage(ETunaSweeperItemTextLanguage Language, bool bSaveImmediately)
{
	const auto PreviousLanguage = GetCurrentTextLanguage();
	if (Language == ETunaSweeperItemTextLanguage::LocalPack) return;
	ActiveLocalPack.Reset();
	LocalPackText.Reset();
	CurrentTextLanguage = Language;
	ApplyCurrentLanguageCulture();

	if (bSaveImmediately)
	{
		SaveGlobalLanguageSetting(Language);
	}

	if (PreviousLanguage != GetCurrentTextLanguage())
	{
		OnLanguageChanged.Broadcast();
	}
}

bool UTunaSweeperGameInstance::HasConfirmedTextLanguage() const
{
	ETunaSweeperItemTextLanguage SavedLanguage = ETunaSweeperItemTextLanguage::English;
	return LoadGlobalLanguageSetting(SavedLanguage);
}

bool UTunaSweeperGameInstance::ConfirmInitialTextLanguage(ETunaSweeperItemTextLanguage Language)
{
	if (!SaveGlobalLanguageSetting(Language))
	{
		return false;
	}
	SetCurrentTextLanguage(Language, false);
	return true;
}

void UTunaSweeperGameInstance::SetTextLanguageOverride(TOptional<ETunaSweeperItemTextLanguage> Language)
{
	const auto PreviousLanguage = GetCurrentTextLanguage();
	TextLanguageOverride = Language;
	if (PreviousLanguage != GetCurrentTextLanguage())
	{
		ApplyCurrentLanguageCulture();
		OnLanguageChanged.Broadcast();
	}
}

FText UTunaSweeperGameInstance::ResolveLocalizedText(FName StringKey, const FText& FallbackText) const
{
	if (StringKey.IsNone())
	{
		return FallbackText;
	}

	if (const UTunaSweeperTextSubsystem* TextSubsystem = GetSubsystem<UTunaSweeperTextSubsystem>())
	{
		return TextSubsystem->ResolveText(StringKey, GetCurrentTextLanguage(), FallbackText);
	}

	return FallbackText;
}

void UTunaSweeperGameInstance::InitializeGlobalLanguageSetting()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("ExportLanguageTemplate")) && !ExportLocalLanguageTemplate())
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to export the local language pack template."));
	}
	ETunaSweeperItemTextLanguage LoadedLanguage = ETunaSweeperItemTextLanguage::English;
	if (LoadGlobalLanguageSetting(LoadedLanguage))
	{
		if (LoadedLanguage == ETunaSweeperItemTextLanguage::LocalPack)
		{
			FString Code;
			GConfig->GetString(TunaSweeperLanguage::SectionName, TunaSweeperLanguage::LanguageKey, Code, GGameUserSettingsIni);
			if (SelectLocalLanguagePack(Code.RightChop(5), false)) return;
			LoadedLanguage = ETunaSweeperItemTextLanguage::English;
		}
		CurrentTextLanguage = LoadedLanguage;
		ApplyCurrentLanguageCulture();
		return;
	}

	// Keep OS detection available; the first-launch flow currently suggests English.
	CurrentTextLanguage = ETunaSweeperItemTextLanguage::English;
	ApplyCurrentLanguageCulture();
}

bool UTunaSweeperGameInstance::LoadGlobalLanguageSetting(ETunaSweeperItemTextLanguage& OutLanguage) const
{
	if (!GConfig)
	{
		return false;
	}

	FString SavedLanguageCode;
	if (!GConfig->GetString(
		TunaSweeperLanguage::SectionName,
		TunaSweeperLanguage::LanguageKey,
		SavedLanguageCode,
		GGameUserSettingsIni))
	{
		return false;
	}

	if (SavedLanguageCode.StartsWith(TEXT("pack:")))
	{
		OutLanguage = ETunaSweeperItemTextLanguage::LocalPack;
		return true;
	}
	return TunaSweeperLanguage::TryParseLanguageCode(SavedLanguageCode, OutLanguage);
}

bool UTunaSweeperGameInstance::SaveGlobalLanguageSetting(ETunaSweeperItemTextLanguage Language) const
{
	const FConfigBranch* Settings = GConfig
		? GConfig->FindBranch(FName(*GGameUserSettingsIni), GGameUserSettingsIni)
		: nullptr;
	if (!Settings || Settings->IniPath.IsEmpty())
	{
		return false;
	}

	using namespace TunaSweeperLanguage;
	const FString Code = Language == ETunaSweeperItemTextLanguage::LocalPack ? TEXT("pack:") + ActiveLocalPack : FString(ToLanguageCode(Language));
	FString PreviousCode;
	const bool bHadPreviousCode = GConfig->GetString(SectionName, LanguageKey, PreviousCode, GGameUserSettingsIni);
	GConfig->SetString(SectionName, LanguageKey, *Code, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	FConfigFile SavedConfig;
	// The cache accepts a named branch such as GameUserSettings. Read requires its disk path.
	SavedConfig.Read(Settings->IniPath);
	FString SavedCode;
	if (SavedConfig.GetString(SectionName, LanguageKey, SavedCode) && SavedCode == Code)
	{
		return true;
	}
	if (bHadPreviousCode)
	{
		GConfig->SetString(SectionName, LanguageKey, *PreviousCode, GGameUserSettingsIni);
	}
	else
	{
		GConfig->RemoveKey(SectionName, LanguageKey, GGameUserSettingsIni);
	}
	return false;
}

ETunaSweeperItemTextLanguage UTunaSweeperGameInstance::DetectDefaultLanguageFromOS() const
{
	ETunaSweeperItemTextLanguage DetectedLanguage = ETunaSweeperItemTextLanguage::English;
	if (TunaSweeperLanguage::TryParseLanguageCode(FPlatformMisc::GetDefaultLanguage(), DetectedLanguage))
	{
		return DetectedLanguage;
	}

	if (TunaSweeperLanguage::TryParseLanguageCode(FPlatformMisc::GetDefaultLocale(), DetectedLanguage))
	{
		return DetectedLanguage;
	}

	return ETunaSweeperItemTextLanguage::English;
}

void UTunaSweeperGameInstance::ApplyCurrentLanguageCulture() const
{
#if WITH_EDITOR
	if (GIsEditor)
	{
		return;
	}
#endif

	FInternationalization::Get().SetCurrentCulture(TunaSweeperLanguage::ToLanguageCode(GetCurrentTextLanguage()));
}

