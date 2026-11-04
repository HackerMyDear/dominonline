#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoSeasonalEvents.h"
#include "DominoText.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonalEventsTest, "Dominonline.Seasonal.EventsAndCloths",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonalEventsTest::RunTest(const FString&)
{
    auto KeyOn = [](int32 Month, int32 Day) { const FDominoSeasonalEvent* Event = DominoSeasonalEvents::ActiveOn(Month, Day); return Event ? FString(Event->Key) : FString(); };
    TestEqual(TEXT("Novruz week"), KeyOn(3, 20), FString(TEXT("novruz")));
    TestEqual(TEXT("Pomegranate festival"), KeyOn(11, 4), FString(TEXT("pomegranate")));
    TestEqual(TEXT("New Year before midnight"), KeyOn(12, 31), FString(TEXT("new_year")));
    TestEqual(TEXT("New Year wraps into January"), KeyOn(1, 3), FString(TEXT("new_year")));
    TestEqual(TEXT("An ordinary June day"), KeyOn(6, 1), FString());
    TestEqual(TEXT("The day after Novruz"), KeyOn(3, 25), FString());

    const FDominoSeasonalEvent* Festival = DominoSeasonalEvents::ActiveOn(11, 4);
    FLinearColor Color;
    TestFalse(TEXT("Classic keeps the approved felt"), DominoTableCloth::Color(TEXT("classic"), Festival, Color));
    TestTrue(TEXT("Burgundy tints the felt"), DominoTableCloth::Color(TEXT("burgundy"), nullptr, Color));
    TestTrue(TEXT("The festive cloth follows the event"), DominoTableCloth::Color(TEXT("seasonal"), Festival, Color) && Color.Equals(Festival->Cloth));
    TestFalse(TEXT("The festive cloth is plain felt off-season"), DominoTableCloth::Color(TEXT("seasonal"), nullptr, Color));
    TestEqual(TEXT("Off-season the cycle skips the festive cloth"), DominoTableCloth::Next(TEXT("walnut"), nullptr), FString(TEXT("classic")));
    TestEqual(TEXT("In season the cycle offers it"), DominoTableCloth::Next(TEXT("walnut"), Festival), FString(TEXT("seasonal")));

    for (int32 Index = 0; Index < DominoTableCloth::Count(); ++Index)
        TestTrue(FString::Printf(TEXT("Cloth %d is translated"), Index), DominoText::HasTranslation(DominoTableCloth::Name(DominoTableCloth::KeyAt(Index), nullptr)));
    for (const auto& Date : {FIntPoint(3, 20), FIntPoint(11, 4), FIntPoint(1, 1)})
    {
        const FDominoSeasonalEvent* Event = DominoSeasonalEvents::ActiveOn(Date.X, Date.Y);
        if (!TestNotNull(TEXT("Event exists"), Event)) continue;
        TestTrue(FString::Printf(TEXT("%s greeting is translated"), Event->Key), DominoText::HasTranslation(Event->Greeting));
        TestTrue(FString::Printf(TEXT("%s cloth name is translated"), Event->Key), DominoText::HasTranslation(Event->ClothName));
    }
    return true;
}
#endif
