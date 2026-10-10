#include "Misc/AutomationTest.h"
#include "DominonlineMatchSessionTypes.h"
#include "DominonlineAccountServices.h"
#include "DominoGameMode.h"
#include "DominonlineMatchServerRuntime.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DomSessionTests
{
 const FString Session=TEXT("11111111-1111-4111-8111-111111111111"),User=TEXT("22222222-2222-4222-8222-222222222222");
 TSharedRef<FJsonObject> JoinObject(){auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("session_id"),Session);O->SetStringField(TEXT("user_id"),User);O->SetStringField(TEXT("host"),TEXT("127.0.0.1"));O->SetNumberField(TEXT("port"),7777);O->SetStringField(TEXT("join_token"),FString::ChrN(64,'a'));O->SetStringField(TEXT("encryption_token"),Session+TEXT(".")+User);O->SetStringField(TEXT("encryption_key"),FString::ChrN(64,'b'));O->SetNumberField(TEXT("seat_index"),2);O->SetNumberField(TEXT("team_index"),0);O->SetNumberField(TEXT("protocol_version"),2);O->SetStringField(TEXT("build_version"),TEXT("dominonline-2"));O->SetStringField(TEXT("expires_at"),(FDateTime::UtcNow()+FTimespan::FromSeconds(90)).ToIso8601());return O;}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionStartupTest,"Dominonline.Server.Unit.CommandLine",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FSessionStartupTest::RunTest(const FString&)
{
 FDomServerStartup S;TestTrue(TEXT("Non tournament no-op"),DomSessionProtocol::Startup(TEXT("-server -port=7777"),S)&&!S.Requested);
 TestFalse(TEXT("Partial tournament fails closed"),DomSessionProtocol::Startup(TEXT("-TournamentMatchId=bad"),S));
 const FString Cmd=FString::Printf(TEXT("-MatchSessionId=%s -TournamentId=%s -TournamentMatchId=%s -ServerInstanceId=%s -StartupNonce=%s -ServerHost=127.0.0.1 -port=7777"),*DomSessionTests::Session,*DomSessionTests::User,*DomSessionTests::User,*DomSessionTests::User,*DomSessionTests::User);
 TestTrue(TEXT("Public immutable startup identifiers"),DomSessionProtocol::Startup(*Cmd,S)&&S.Requested&&S.Port==7777);
 TestFalse(TEXT("Endpoint injection denied"),DomSessionProtocol::Startup(*(Cmd.Replace(TEXT("127.0.0.1"),TEXT("host?JoinToken=bad"))),S));
 TestFalse(TEXT("No short secret"),DomSessionProtocol::Token(TEXT("1234")));TestFalse(TEXT("No URL separator in proof"),DomSessionProtocol::Token(FString::ChrN(63,'a')+TEXT("?")));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionJoinTest,"Dominonline.Server.Unit.JoinAuthorization",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FSessionJoinTest::RunTest(const FString&)
{
 FDomJoinAuthorization J;auto O=DomSessionTests::JoinObject();auto Parse=[&](){return DomSessionProtocol::Join(DominonlineTournamentProtocol::Write(O),DomSessionTests::Session,DomSessionTests::User,J);};
 TestTrue(TEXT("Valid short token response"),Parse());TestEqual(TEXT("Seat 2 is team 0"),J.Team,0);TestFalse(TEXT("Key is never a URL option"),J.TravelUrl().Contains(J.EncryptionKey));
 O->RemoveField(TEXT("encryption_key"));TestFalse(TEXT("Missing encryption material denied"),Parse());O=DomSessionTests::JoinObject();O->SetStringField(TEXT("encryption_token"),DomSessionTests::User+TEXT(".")+DomSessionTests::User);TestFalse(TEXT("Encryption wrong session denied"),Parse());O=DomSessionTests::JoinObject();
 O->SetNumberField(TEXT("team_index"),1);TestFalse(TEXT("Seat spoof parity rejected"),Parse());O=DomSessionTests::JoinObject();O->SetStringField(TEXT("session_id"),DomSessionTests::User);TestFalse(TEXT("Wrong session"),Parse());
 O=DomSessionTests::JoinObject();O->SetStringField(TEXT("user_id"),DomSessionTests::Session);TestFalse(TEXT("Wrong owner"),Parse());
 O=DomSessionTests::JoinObject();O->SetStringField(TEXT("expires_at"),(FDateTime::UtcNow()-FTimespan::FromSeconds(1)).ToIso8601());TestFalse(TEXT("Expired token"),Parse());
 O=DomSessionTests::JoinObject();O->SetNumberField(TEXT("protocol_version"),3);TestFalse(TEXT("Protocol mismatch"),Parse());
 O=DomSessionTests::JoinObject();O->SetStringField(TEXT("build_version"),TEXT("other-build"));TestFalse(TEXT("Build mismatch"),Parse());
 O=DomSessionTests::JoinObject();O->SetStringField(TEXT("host"),TEXT("host?unsafe"));TestFalse(TEXT("Travel injection"),Parse());
 TestTrue(TEXT("Join endpoint is own authenticated RPC"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::MatchJoin,DomSessionTests::User).EndsWith(TEXT("request_match_join")));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionModelTest,"Dominonline.Server.Unit.SessionAndSeatMapping",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FSessionModelTest::RunTest(const FString&)
{
 for(int32 Seat=0;Seat<4;++Seat){auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("user_id"),DomSessionTests::User);O->SetNumberField(TEXT("seat_index"),Seat);O->SetNumberField(TEXT("team_index"),Seat%2);O->SetStringField(TEXT("assignment_status"),TEXT("disconnected"));FDomSessionPlayer P;TestTrue(TEXT("Assignment reconnect and existing gameplay parity"),DomSessionProtocol::Player(O,P)&&P.Team==ADominoGameMode::GetTeamIndexForPlayer(Seat));O->SetNumberField(TEXT("seat_index"),4);TestFalse(TEXT("Fifth seat"),DomSessionProtocol::Player(O,P));}
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),DomSessionTests::Session);O->SetStringField(TEXT("tournament_id"),DomSessionTests::User);O->SetStringField(TEXT("tournament_match_id"),DomSessionTests::User);O->SetStringField(TEXT("status"),TEXT("server_starting"));O->SetNumberField(TEXT("expected_player_count"),4);O->SetNumberField(TEXT("connected_player_count"),0);O->SetStringField(TEXT("build_version"),TEXT("dominonline-2"));O->SetNumberField(TEXT("protocol_version"),2);FDomMatchSession S;
 TestTrue(TEXT("Starting headless server not joinable"),DomSessionProtocol::Session(O,S)&&!S.Joinable());O->SetStringField(TEXT("status"),TEXT("ready"));TestFalse(TEXT("Joinable server needs endpoint"),DomSessionProtocol::Session(O,S));O->SetStringField(TEXT("host"),TEXT("127.0.0.1"));O->SetNumberField(TEXT("port"),7777);TestTrue(TEXT("Ready state"),DomSessionProtocol::Session(O,S)&&S.Joinable());O->SetNumberField(TEXT("connected_player_count"),5);TestFalse(TEXT("Impossible heartbeat count"),DomSessionProtocol::Session(O,S));
 TestFalse(TEXT("Completed session no joins"),FDomMatchSession{.Status=TEXT("completed")}.Joinable());
 return true;
}
#endif
