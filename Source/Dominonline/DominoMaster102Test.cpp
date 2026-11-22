#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoText.h"
#include "DominoTransportSubsystem.h"
#include "DominoMainMenuWidget.h"
#include "DominoPremiumTablePresentation.h"
#include "Components/TextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster102TextTest,"Dominonline.Master10_2.Localization.LiveSwitch",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster102TextTest::RunTest(const FString&)
{
    const FString Previous=DominoText::GetLanguage();DominoText::SetLanguage(TEXT("az"),FString());
    auto* Label=NewObject<UTextBlock>();Label->AddToRoot();
    Label->SetText(DominoText::Text(DominoText::Format(TEXT("Room %d · %d/4 players · JOIN"),1,2)));
    const FText Error=DominoText::Text(TEXT("Qonaq rejimi hazır deyil. Yenidən cəhd edin."));
    const FText Cosmetics=DominoText::Text(TEXT("KOSMETİKA"));
    const FText Initial=DominoText::Text(TEXT("Yeni matç: ilkin 13 xal mərhələsi"));
    for(int32 I=0;I<3;++I)
    {
        DominoText::SetLanguage(TEXT("en"),FString());
        TestEqual(TEXT("Existing formatted widget switches without rebuild"),Label->GetText().ToString(),FString(TEXT("Room 1 · 2/4 players · JOIN")));
        TestEqual(TEXT("Existing error switches"),Error.ToString(),FString(TEXT("Guest mode is not ready. Please try again.")));
        TestEqual(TEXT("Reverse aliases keep canonical capitalization"),Cosmetics.ToString(),FString(TEXT("COSMETICS")));
        TestEqual(TEXT("13-point explanation switches"),Initial.ToString(),FString(TEXT("New match: initial 13-point phase")));
        DominoText::SetLanguage(TEXT("az"),FString());
        TestEqual(TEXT("Existing formatted widget returns to Azerbaijani"),Label->GetText().ToString(),FString(TEXT("Otaq 1 · 2/4 oyunçu · QOŞUL")));
    }
    TestEqual(TEXT("Literal arguments are preserved"),DominoText::Format(TEXT("Room %d · %d/4 players · JOIN"),3,1),FString(TEXT("Otaq 3 · 1/4 oyunçu · QOŞUL")));
    TestEqual(TEXT("Percent text is not scanned as an arbitrary placeholder"),DominoText::OrderedFormat(TEXT("100% readable")),FString(TEXT("100% readable")));
    struct FPair{const TCHAR* En;const TCHAR* Az;};
    const FPair Pairs[]={
#include "DominoTextCatalog.inl"
    };
    for(const FString& Language:{FString(TEXT("en")),FString(TEXT("az"))})
    {
        DominoText::SetLanguage(Language,FString());
        for(const auto& Pair:Pairs)
        {
            const bool How=FCString::Strcmp(Pair.En,TEXT("HOW TO PLAY GUIDE"))==0;
            const bool Camera=FCString::Strcmp(Pair.En,TEXT("CAMERA AND SOUND GUIDE"))==0;
            if(Language==TEXT("en")&&(How||Camera))
            {TestTrue(TEXT("English guide expands into readable prose"),DominoText::Text(Pair.En).ToString().StartsWith(How?TEXT("Four players form two teams."):TEXT("Choose sound and language below.")));continue;}
            TestEqual(FString(TEXT("Catalogue "))+Language+TEXT(": ")+Pair.En,DominoText::Text(Pair.En).ToString(),DominoText::OrderedFormat(Language==TEXT("en")?Pair.En:Pair.Az));
        }
    }
    Label->RemoveFromRoot();DominoText::SetLanguage(Previous,FString());return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster102RoomsTest,"Dominonline.Master10_2.RoomBrowser.PrivacyContract",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster102RoomsTest::RunTest(const FString&)
{
    TArray<FDominoOnlineRoom> Rooms;
    const FString Row=TEXT("{\"matchId\":\"0123456789abcdef0123456789abcdef\",\"players\":2,\"capacity\":4,\"resume\":false}");
    auto List=[](const FString& R){return TEXT("{\"v\":1,\"type\":\"rooms\",\"rooms\":[")+R+TEXT("]}");};
    TestTrue(TEXT("Valid discovery parsed"),UDominoTransportSubsystem::ParseOnlineRoomList(List(Row),Rooms));
    TestEqual(TEXT("One room"),Rooms.Num(),1);
    TestTrue(TEXT("Members may return to their own full room"),UDominoTransportSubsystem::ParseOnlineRoomList(List(Row.Replace(TEXT("\"players\":2"),TEXT("\"players\":4")).Replace(TEXT("\"resume\":false"),TEXT("\"resume\":true"))),Rooms));
    for(const FString& Bad:{List(Row.Replace(TEXT("\"players\":2"),TEXT("\"players\":2,\"hand\":[0]"))),List(Row.Replace(TEXT("\"players\":2"),TEXT("\"players\":4"))),List(Row+TEXT(",")+Row),FString(TEXT("{\"v\":{},\"type\":\"rooms\",\"rooms\":[]}"))})
    {TestFalse(TEXT("Private/malformed/stale-full room lists fail closed"),UDominoTransportSubsystem::ParseOnlineRoomList(Bad,Rooms));TestTrue(TEXT("No partial rows retained"),Rooms.IsEmpty());}
    auto MakeRows = [](int32 Count)
    {
        FString Out;
        for (int32 I = 0; I < Count; ++I)
        {
            if (I > 0) Out += TEXT(",");
            Out += FString::Printf(TEXT("{\"matchId\":\"%032x\",\"players\":2,\"capacity\":4,\"resume\":false}"), I + 1);
        }
        return Out;
    };
    TestTrue(TEXT("Up to 20 rooms parsed"), UDominoTransportSubsystem::ParseOnlineRoomList(List(MakeRows(20)), Rooms));
    TestEqual(TEXT("Twenty rooms retained"), Rooms.Num(), 20);
    TestFalse(TEXT("21 rooms rejected"), UDominoTransportSubsystem::ParseOnlineRoomList(List(MakeRows(21)), Rooms));
    TestTrue(TEXT("Overflow leaves no partial rows"), Rooms.IsEmpty());
    TestTrue(TEXT("Adaptive cafe exposure preserves desktop and balanced mobile compensation"),
        FMath::IsNearlyEqual(DominoPremiumTablePresentation::DesktopExposureBias,-.30f)
        && FMath::IsNearlyEqual(DominoPremiumTablePresentation::ExposureBias,DominoPremiumTablePresentation::MobileExposureBias)
        && DominoPremiumTablePresentation::MobileExposureBias > -0.5f
        && DominoPremiumTablePresentation::MobileExposureBias < 1.2f);
    return true;
}
#endif
