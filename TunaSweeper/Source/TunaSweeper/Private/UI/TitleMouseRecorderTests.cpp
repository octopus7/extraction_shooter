#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "UI/TitleMouseRecorder.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleMouseRecorderTest, "TunaSweeper.UI.Title.MouseRecorder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTitleMouseRecorderTest::RunTest(const FString&)
{
	FTitleMouseRecorder Recorder;
	const FString Temp = FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(), TEXT("TestMouse"), TEXT(".csv"));
	Recorder.Path = Temp;
	const FVector2f Pos(.25f, .75f);
	Recorder.Sample(Pos, FKey(), false, false);
	TestFalse(TEXT("Movement alone does not start a file"), Recorder.File.IsValid());
	TestTrue(TEXT("First click arms recording"), Recorder.Sample(Pos, EKeys::LeftMouseButton, true, false));
	Recorder.Sample(Pos, EKeys::LeftMouseButton, false, true);
	Recorder.Sample(Pos, FKey(), false, false);
	TestFalse(TEXT("Later clicks burst"), Recorder.Sample(Pos, EKeys::LeftMouseButton, true, false));
	Recorder.Sample(Pos, EKeys::LeftMouseButton, false, true);
	Recorder.Stop();
	TArray<FString> Lines;
	const bool bRead = FFileHelper::LoadFileToStringArray(Lines, *Temp);
	IFileManager::Get().Delete(*Temp);
	TestTrue(TEXT("Only move and second click follow the header"), bRead && Lines.Num() == 4 &&
		Lines[1].EndsWith(TEXT(",0.2500000,0.7500000,move,")) &&
		Lines[2].EndsWith(TEXT(",down,LeftMouseButton")) && Lines[3].EndsWith(TEXT(",up,LeftMouseButton")));
	return true;
}
#endif
