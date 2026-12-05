#include "DominonlineTournamentWeeklyCup.h"
#include "DominonlineTournamentTypes.h"
#include "DominoText.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineWeeklyCupTestInternal
{
const FString Next = TEXT("33333333-3333-4333-8333-333333333333"), Running = TEXT("44444444-4444-4444-8444-444444444444"),
              Done = TEXT("55555555-5555-4555-8555-555555555555");
FString Iso(const FDateTime& D){return D.ToIso8601();}
FString Card(const FString& Id,const FString& Status,const FString& State,const FDateTime& Close,const FDateTime& Start,int32 Count=3,
             const FString& Extra=FString())
{
 return FString::Printf(TEXT("{\"tournament_id\":\"%s\",\"tournament_key\":\"weekly_cup_20261205\",\"name\":\"Həftəsonu Çay Kuboku\","
  "\"status\":\"%s\",\"registration_end\":\"%s\",\"start_at\":\"%s\",\"max_participants\":32,\"participant_count\":%d,"
  "\"team_count\":2,\"mode\":\"classic_2v2\",\"my_state\":\"%s\",\"my_team_name\":%s,\"my_next_match_at\":null,"
  "\"champion_names\":[],\"champion_team_name\":null,\"cancel_reason\":null,\"carried_to\":null%s}"),
  *Id,*Status,*Iso(Close),*Iso(Start),Count,*State,State==TEXT("active")?TEXT("\"Samovar\""):TEXT("null"),*Extra);
}
TSharedPtr<FJsonObject> Json(const FString& S)
{
 TSharedPtr<FJsonObject> O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S),O);return O;
}
FString Summary(const FString& NextCard,const FString& Current=TEXT("null"),const FString& Last=TEXT("null"))
{
 return FString::Printf(TEXT("{\"enabled\":true,\"timezone\":\"Asia/Baku\",\"start_weekday\":6,\"start_time\":\"20:00\","
  "\"server_time\":\"2026-12-01T10:00:00+00:00\",\"next\":%s,\"current\":%s,\"last\":%s}"),*NextCard,*Current,*Last);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeeklyCupParsing,"Dominonline.Tournament.WeeklyCup.Unit.ParsingAndRules",
 EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FWeeklyCupParsing::RunTest(const FString&)
{
 using namespace DominonlineWeeklyCupTestInternal;
 const FDateTime Now=FDateTime::UtcNow(),Close=Now+FTimespan::FromHours(2),Start=Close+FTimespan::FromMinutes(10);
 FDominonlineWeeklyCup Cup;
 TestTrue(TEXT("summary parses"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(Card(Next,TEXT("registration_open"),TEXT("none"),Close,Start))),Cup));
 TestTrue(TEXT("enabled"),Cup.bEnabled);
 TestEqual(TEXT("next id"),Cup.Next.TournamentId,Next);
 TestFalse(TEXT("no running cup"),Cup.Current.IsValid());
 TestTrue(TEXT("free solo join allowed before the draw"),DominonlineWeeklyCupProtocol::CanJoin(Cup,Now));
 TestFalse(TEXT("join closes at the draw"),DominonlineWeeklyCupProtocol::CanJoin(Cup,Close+FTimespan::FromSeconds(1)));
 TestFalse(TEXT("nothing to leave yet"),DominonlineWeeklyCupProtocol::CanLeave(Cup,Now));
 TestTrue(TEXT("starting within 3 days is highlighted"),DominonlineWeeklyCupProtocol::ShouldHighlight(Cup,Now));
 TestFalse(TEXT("a cup 5 days away I have not joined is quiet"),DominonlineWeeklyCupProtocol::ShouldHighlight(Cup,Now-FTimespan::FromDays(5)));
 TestEqual(TEXT("featured is the open cup"),DominonlineWeeklyCupProtocol::Featured(Cup)->TournamentId,Next);

 TestTrue(TEXT("registered parses"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(Card(Next,TEXT("registration_open"),TEXT("registered_solo"),Close,Start))),Cup));
 TestFalse(TEXT("cannot join twice"),DominonlineWeeklyCupProtocol::CanJoin(Cup,Now));
 TestTrue(TEXT("solo entry may leave before the draw"),DominonlineWeeklyCupProtocol::CanLeave(Cup,Now));
 TestTrue(TEXT("entered cup always highlighted"),DominonlineWeeklyCupProtocol::ShouldHighlight(Cup,Now-FTimespan::FromDays(5)));

 // A running cup I play in beats next week's card; next week's carry-over wins when I am not in the running one.
 TestTrue(TEXT("running parses"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(
  Card(Next,TEXT("registration_open"),TEXT("carried_over"),Close+FTimespan::FromDays(7),Start+FTimespan::FromDays(7)),
  Card(Running,TEXT("in_progress"),TEXT("waitlisted"),Now-FTimespan::FromMinutes(20),Now-FTimespan::FromMinutes(10)))),Cup));
 TestEqual(TEXT("carried-over card featured over a cup I am not playing"),DominonlineWeeklyCupProtocol::Featured(Cup)->TournamentId,Next);
 TestTrue(TEXT("carried entry may still leave"),DominonlineWeeklyCupProtocol::CanLeave(Cup,Now));
 TestTrue(TEXT("active parses"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(
  Card(Next,TEXT("registration_open"),TEXT("none"),Close+FTimespan::FromDays(7),Start+FTimespan::FromDays(7)),
  Card(Running,TEXT("in_progress"),TEXT("active"),Now-FTimespan::FromMinutes(20),Now-FTimespan::FromMinutes(10)))),Cup));
 TestEqual(TEXT("my running cup featured"),DominonlineWeeklyCupProtocol::Featured(Cup)->TournamentId,Running);
 TestEqual(TEXT("team name"),Cup.Current.MyTeamName,FString(TEXT("Samovar")));

 // Champions from the last cup.
 TestTrue(TEXT("last parses"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(TEXT("null"),TEXT("null"),
  Card(Done,TEXT("completed"),TEXT("champion"),Now-FTimespan::FromHours(3),Now-FTimespan::FromHours(2),4,
   TEXT(",\"x\":1")).Replace(TEXT("\"champion_names\":[]"),TEXT("\"champion_names\":[\"Aysel\",\"Murad\"]")))),Cup));
 TestEqual(TEXT("champion names"),Cup.Last.ChampionNames.Num(),2);
 TestTrue(TEXT("fresh win highlighted"),DominonlineWeeklyCupProtocol::ShouldHighlight(Cup,Now));
 TestFalse(TEXT("old win quiet"),DominonlineWeeklyCupProtocol::ShouldHighlight(Cup,Now+FTimespan::FromDays(3)));

 // Malformed replies are refused and leave the old state alone.
 FDominonlineWeeklyCup Kept=Cup;
 TestFalse(TEXT("foreign key refused"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(
  Card(Next,TEXT("registration_open"),TEXT("none"),Close,Start).Replace(TEXT("weekly_cup_20261205"),TEXT("qa_tournament")))),Kept));
 TestFalse(TEXT("unknown state refused"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(Card(Next,TEXT("registration_open"),TEXT("hacker"),Close,Start))),Kept));
 TestFalse(TEXT("bad id refused"),DominonlineWeeklyCupProtocol::Parse(Json(Summary(Card(TEXT("x"),TEXT("registration_open"),TEXT("none"),Close,Start))),Kept));
 TestEqual(TEXT("state kept"),Kept.Last.TournamentId,Done);

 // get_tournaments carries the card; an old server without it simply disables the highlight.
 FDominonlineWeeklyCup FromList;
 TestTrue(TEXT("list without key"),DominonlineWeeklyCupProtocol::ParseFromList(TEXT("{\"tournaments\":[],\"has_more\":false}"),FromList));
 TestFalse(TEXT("disabled without key"),FromList.bEnabled);
 TestTrue(TEXT("list with key"),DominonlineWeeklyCupProtocol::ParseFromList(FString::Printf(TEXT("{\"tournaments\":[],\"has_more\":false,\"weekly_cup\":%s}"),
  *Summary(Card(Next,TEXT("registration_open"),TEXT("none"),Close,Start))),FromList));
 TestEqual(TEXT("list card"),FromList.Next.TournamentId,Next);
 TArray<FDominonlineTournament> Rows;TArray<FString> F,M,P;bool More=true;
 TestTrue(TEXT("existing list parser ignores the extra key"),DominonlineTournamentProtocol::ParseList(FString::Printf(
  TEXT("{\"tournaments\":[],\"has_more\":false,\"formats\":[\"single_elimination\"],\"team_modes\":[\"team_2v2\"],\"refund_policies\":[\"none\"],\"weekly_cup\":%s}"),
  *Summary(Card(Next,TEXT("registration_open"),TEXT("none"),Close,Start))),Rows,F,M,P,More));
 TestTrue(TEXT("weekly key"),DominonlineWeeklyCupProtocol::IsWeeklyCupKey(TEXT("weekly_cup_20261205")));
 TestFalse(TEXT("other key"),DominonlineWeeklyCupProtocol::IsWeeklyCupKey(TEXT("spring_open")));
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeeklyCupTexts,"Dominonline.Tournament.WeeklyCup.Unit.BakuTimeAndAzerbaijaniTexts",
 EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FWeeklyCupTexts::RunTest(const FString&)
{
 using namespace DominonlineWeeklyCupTestInternal;
 const FString Previous=DominoText::GetLanguage();
 DominoText::SetLanguage(TEXT("az"),FString());
 // Saturday 16:00 UTC is Saturday 20:00 in Baku.
 TestEqual(TEXT("Baku time"),DominonlineWeeklyCupProtocol::BakuTime(TEXT("2026-12-05T16:00:00+00:00")),FString(TEXT("Şənbə 20:00")));
 TestEqual(TEXT("day rollover"),DominonlineWeeklyCupProtocol::BakuTime(TEXT("2026-12-05T21:30:00Z")),FString(TEXT("Bazar 01:30")));
 const FDateTime Now(2026,12,3,12,0,0);
 TestEqual(TEXT("days"),DominonlineWeeklyCupProtocol::Countdown(TEXT("2026-12-05T16:00:00Z"),Now),FString(TEXT("2 gün 4 saat qalıb")));
 TestEqual(TEXT("minutes"),DominonlineWeeklyCupProtocol::Countdown(TEXT("2026-12-03T12:45:00Z"),Now),FString(TEXT("45 dəq qalıb")));
 TestTrue(TEXT("past is empty"),DominonlineWeeklyCupProtocol::Countdown(TEXT("2026-12-01T12:45:00Z"),Now).IsEmpty());
 FDominonlineWeeklyCup Cup;
 DominonlineWeeklyCupProtocol::Parse(Json(Summary(Card(Next,TEXT("registration_open"),TEXT("none"),
  FDateTime(2026,12,5,15,50,0),FDateTime(2026,12,5,16,0,0),7))),Cup);
 TestEqual(TEXT("headline"),DominonlineWeeklyCupProtocol::Headline(Cup,Now),FString(TEXT("Həftəsonu Çay Kuboku · Şənbə 20:00 · 7 nəfər yazılıb")));
 TestEqual(TEXT("open state"),DominonlineWeeklyCupProtocol::StateLine(Cup.Next,Now),FString(TEXT("Giriş pulsuzdur. Tək gəl, cütünü biz taparıq.")));
 Cup.Next.MyState=TEXT("registered_solo");
 TestEqual(TEXT("solo state"),DominonlineWeeklyCupProtocol::StateLine(Cup.Next,Now),FString(TEXT("Yazıldın! Cütlər Şənbə 19:50 püşklə seçilir.")));
 Cup.Next.MyState=TEXT("waitlisted");
 TestTrue(TEXT("wait-list explains next week"),DominonlineWeeklyCupProtocol::StateLine(Cup.Next,Now).Contains(TEXT("gələn həftə")));
 for(const TCHAR* Key:{TEXT("JOIN THE TEA CUP"),TEXT("OPEN THE CUP"),TEXT("Weekend Tea Cup"),TEXT("You are in the tea cup."),
   TEXT("Champion! The gold armudu glass and the title are yours.")})
 {
  TestTrue(FString::Printf(TEXT("catalog has '%s'"),Key),DominoText::HasTranslation(Key));
  TestFalse(FString::Printf(TEXT("no '?' in '%s'"),Key),DominoText::String(Key).Contains(TEXT("?")));
 }
 DominoText::SetLanguage(Previous,FString());
 return true;
}
#endif
