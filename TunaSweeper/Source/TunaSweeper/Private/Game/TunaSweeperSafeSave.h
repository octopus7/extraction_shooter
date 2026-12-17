#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"

namespace TunaSweeperSafeSave
{
	using FSaveValidator = TFunction<bool(const USaveGame&)>;
	enum class EReadPolicy { AllowLegacy, RequireEnvelope };

	FString GetCandidateFilePath(const FString& PrimaryFilePath);
	FString GetPreviousFilePath(const FString& PrimaryFilePath);

	USaveGame* LoadVerifiedSaveFile(
		const FString& SaveFilePath,
		const FSaveValidator& Validator,
		EReadPolicy Policy = EReadPolicy::AllowLegacy);

	USaveGame* LoadSaveFileWithRecovery(
		const FString& PrimaryFilePath,
		const TArray<FString>& RecoveryFilePaths,
		const FSaveValidator& Validator,
		FString* OutRecoveryFilePath = nullptr,
		EReadPolicy Policy = EReadPolicy::AllowLegacy);

	bool SaveGameFileFailClosed(
		USaveGame* SaveGame,
		const FString& PrimaryFilePath,
		const FSaveValidator& Validator,
		EReadPolicy Policy = EReadPolicy::AllowLegacy);

	bool DeleteSaveArtifacts(const FString& PrimaryFilePath);
}
