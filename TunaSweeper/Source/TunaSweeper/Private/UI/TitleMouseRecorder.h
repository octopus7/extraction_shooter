#pragma once

#if WITH_EDITOR
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"

// Owned by one title PIE session. No editor desktop coordinates or input outside the title.
class FTitleMouseRecorder
{
public:
	static bool Enabled() { return Record.GetValueOnGameThread() != 0; }
	bool IsRecording() const { return File.IsValid(); }

	void Stop()
	{
		File.Reset();
		Path.Reset();
		IgnoreRelease = FKey();
	}

	bool Sample(FVector2f Position, FKey Button, bool bDown, bool bUp)
	{
		const double Now = FPlatformTime::Seconds();
		if (!File)
		{
			if (!bDown) return false;
			if (Path.IsEmpty())
			{
				const FString Dir = FPaths::ProjectSavedDir() / TEXT("TitleMouse");
				IFileManager::Get().MakeDirectory(*Dir, true);
				Path = Dir / (FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S-")) +
					FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8) + TEXT(".csv"));
			}
			File.Reset(IFileManager::Get().CreateFileWriter(*Path, FILEWRITE_AllowRead));
			if (!File)
			{
				UE_LOG(LogTemp, Warning, TEXT("Cannot open title mouse recording %s"), *Path);
				return false;
			}
			Start = LastFlush = Now;
			IgnoreRelease = Button;
			Write(TEXT("seconds,x,y,event,button\n"));
			UE_LOG(LogTemp, Display, TEXT("Title mouse recording: %s"), *Path);
			return true;
		}
		if (bUp && Button == IgnoreRelease)
		{
			IgnoreRelease = FKey();
			return false;
		}
		if (bDown && Button == IgnoreRelease) IgnoreRelease = FKey();
		Write(FString::Printf(TEXT("%.6f,%.7f,%.7f,%s,%s\n"), Now - Start, Position.X, Position.Y,
			bDown ? TEXT("down") : bUp ? TEXT("up") : TEXT("move"),
			(bDown || bUp) ? *Button.ToString() : TEXT("")));
		if (bDown || bUp || Now - LastFlush >= .25)
		{
			File->Flush();
			LastFlush = Now;
		}
		return false;
	}

private:
	friend class FTitleMouseRecorderTest;
	inline static TAutoConsoleVariable<int32> Record{TEXT("Title.RecordMouse"), 0,
		TEXT("Record title PIE mouse input after the first click. 0 stops and disarms recording.")};
	FString Path;
	void Write(const FString& Line)
	{
		FTCHARToUTF8 Bytes(*Line);
		File->Serialize((void*)Bytes.Get(), Bytes.Length());
	}
	TUniquePtr<FArchive> File;
	FKey IgnoreRelease;
	double Start = 0, LastFlush = 0;
};
#endif
