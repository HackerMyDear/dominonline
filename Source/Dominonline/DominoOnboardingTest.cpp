#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoOnboarding.h"
#include "DominoText.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoOnboardingTest, "Dominonline.Onboarding",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoOnboardingTest::RunTest(const FString&)
{
    using namespace DominoOnboarding;
    FDominoCoachInput Input;
    TestEqual(TEXT("Online and finished players never see tips"), Next(EDominoCoachStep::None, Input), EDominoCoachStep::None);
    Input.bEligible = true;
    TestEqual(TEXT("Tips wait for the player's own move"), Next(EDominoCoachStep::None, Input), EDominoCoachStep::None);
    Input.bMyMove = true;
    TestEqual(TEXT("The first own move asks for a tile"), Next(EDominoCoachStep::None, Input), EDominoCoachStep::ChooseTile);
    Input.bTileSelected = true;
    TestEqual(TEXT("A chosen tile asks for its spot"), Next(EDominoCoachStep::ChooseTile, Input), EDominoCoachStep::PlaceTile);
    Input.bTileSelected = false;
    TestEqual(TEXT("A dropped selection goes back one tip"), Next(EDominoCoachStep::PlaceTile, Input), EDominoCoachStep::ChooseTile);
    Input.bPlacedOwnTile = true; Input.bMyMove = false;
    TestEqual(TEXT("A landed tile wins over the cleared selection"), Next(EDominoCoachStep::PlaceTile, Input), EDominoCoachStep::WellDone);
    TestTrue(TEXT("The closing tip stays up after the turn passes"), IsVisible(EDominoCoachStep::WellDone, Input));
    TestFalse(TEXT("Move tips hide on the computer's turn"), IsVisible(EDominoCoachStep::ChooseTile, Input));
    Input.SecondsInStep = WellDoneSeconds;
    TestEqual(TEXT("The closing tip finishes the tips"), Next(EDominoCoachStep::WellDone, Input), EDominoCoachStep::Finished);
    TestEqual(TEXT("Finished stays finished"), Next(EDominoCoachStep::Finished, Input), EDominoCoachStep::Finished);
    for (EDominoCoachStep Step : {EDominoCoachStep::ChooseTile, EDominoCoachStep::PlaceTile, EDominoCoachStep::WellDone})
        TestTrue(FString::Printf(TEXT("Tip %d is translated"), int32(Step)), DominoText::HasTranslation(Message(Step)));

    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Onboarding") /
        FString::Printf(TEXT("Onboarding-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.Onboarding]\n"), *Path);
    GConfig->LoadFile(Path);
    TestFalse(TEXT("A new player has not seen the tips"), IsDone(Path));
    MarkDone(Path);
    TestTrue(TEXT("Seen tips are remembered"), IsDone(Path));
    GConfig->UnloadFile(Path);
    return true;
}
#endif
