#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Interaction/TunaSweeperRaidLiftActor.h"
#include "Misc/AutomationTest.h"
#include "UI/TunaSweeperRaidLiftWidget.h"
#include "WidgetBlueprint.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaidLiftScreenTest, "TunaSweeper.RaidLift.DestinationScreen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRaidLiftScreenTest::RunTest(const FString& Parameters)
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/UI/RaidLift/WBP_RaidLift_GPT63Astra"));
    UClass* LiftClass = LoadClass<ATunaSweeperRaidLiftActor>(nullptr, TEXT("/Game/Interaction/RaidLift/BP_RaidLift.BP_RaidLift_C"));
    if (!TestNotNull(TEXT("Lift Blueprint"), LiftClass) || !TestNotNull(TEXT("Picker Blueprint"), BP) ||
        !TestNotNull(TEXT("Saved layout"), BP->WidgetTree.Get()) || !TestNotNull(TEXT("Compiled picker"), BP->GeneratedClass.Get()))
        return false;
    const auto* Lift = LiftClass->GetDefaultObject<ATunaSweeperRaidLiftActor>();
    TestTrue(TEXT("The lift opens the authored screen"), Lift->PickerClass.LoadSynchronous() == BP->GeneratedClass);
    for (TFieldIterator<FObjectPropertyBase> It(UTunaSweeperRaidLiftWidget::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
    {
        if (!It->HasMetaData(TEXT("BindWidget"))) continue;
        const UWidget* Widget = BP->WidgetTree->FindWidget(It->GetFName());
        TestTrue(It->GetName(), Widget && Widget->IsA(It->PropertyClass));
    }

    auto* Row = Cast<UHorizontalBox>(BP->WidgetTree->FindWidget(TEXT("RouteCards")));
    if (!TestNotNull(TEXT("Destination row"), Row) || !TestEqual(TEXT("Four authored stops"), Row->GetChildrenCount(), 4)) return false;
    // VillageWest precedes VillageEast on screen, but follows it in the saved arrival array.
    using EGroup = ETunaSweeperRaidArrivalGroup;
    struct FCard { const TCHAR* Id; EGroup Group; };
    const FCard Cards[] = {{TEXT("Forest"), EGroup::Forest}, {TEXT("VillageWest"), EGroup::VillageWest},
        {TEXT("VillageEast"), EGroup::VillageEast}, {TEXT("Plains"), EGroup::Plains}};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cards); ++Index)
    {
        const FString Id = Cards[Index].Id;
        const UWidget* Button = Row->GetChildAt(Index);
        TestTrue(Id + TEXT(" card order"), Button && Button->IsA<UButton>() && Button->GetName() == Id + TEXT("Button"));
        auto* Picture = Cast<UImage>(BP->WidgetTree->FindWidget(FName(*(Id + TEXT("Image")))));
        auto* Texture = Lift->GetDestinationImage(static_cast<int32>(Cards[Index].Group) - 1);
        if (!TestNotNull(Id + TEXT(" picture"), Picture) || !TestNotNull(Id + TEXT(" texture"), Texture)) continue;
        TestEqual(Id + TEXT(" asset"), Texture->GetName(), TEXT("T_Lift_") + Id);
        TestTrue(Id + TEXT(" preview matches the lift"), Picture->GetBrush().GetResourceObject() == Texture);
        TestTrue(Id + TEXT(" portrait aspect"), Texture->Source.GetSizeX() > 0 &&
            Texture->Source.GetSizeX() * 5 == Texture->Source.GetSizeY() * 4);
        TestTrue(Id + TEXT(" UI color and sampling"), Texture->SRGB && Texture->LODGroup == TEXTUREGROUP_UI &&
            Texture->CompressionSettings == TC_EditorIcon && Texture->MipGenSettings == TMGS_NoMipmaps);
    }
    return true;
}
#endif
