#pragma once

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "NavigationSystem.h"
#include "Settings/LevelEditorPlaySettings.h"

namespace HopperPlayTest
{
// UE 5.8 keeps editor navigation locked across frames until async map assets
// finish compiling. PIE duplicates the static tiles, so build before requesting it.
class FStartPlay final : public IAutomationLatentCommand
{
public:
    FStartPlay(FAutomationTestBase* InTest, const FVector& InLocation, const FRotator& InRotation, int32 InHeight)
        : Test(InTest), Location(InLocation), Rotation(InRotation), Height(InHeight) {}

    bool Update() override
    {
        auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GEditor->GetEditorWorldContext().World());
        if (!Navigation || Navigation->IsNavigationBuildingLocked(ENavigationBuildLock::AsyncLoadLock))
        {
            if (FPlatformTime::Seconds() - StartTime < 60.) return false;
            Test->AddError(TEXT("Editor navigation did not finish loading the Hopper test map"));
            return true;
        }
        Navigation->Build();
        FRequestPlaySessionParams Play;
        Play.StartLocation = Location;
        Play.StartRotation = Rotation;
        Play.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>(GetTransientPackage());
        Play.EditorPlaySettings->NewWindowWidth = 1280;
        Play.EditorPlaySettings->NewWindowHeight = Height;
        GEditor->RequestPlaySession(Play);
        return true;
    }

private:
    FAutomationTestBase* Test;
    FVector Location;
    FRotator Rotation;
    int32 Height;
};
}
#endif
