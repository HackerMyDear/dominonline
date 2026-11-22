#include "Misc/AutomationTest.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineRewardTestInternal
{
 const FString User=TEXT("11111111-1111-4111-8111-111111111111"), Match=TEXT("22222222-2222-4222-8222-222222222222"), EventId=TEXT("33333333-3333-4333-8333-333333333333");
 FString EventJson(bool Ad=false) { return FString::Printf(TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"pending\",\"normal_coins\":1,\"rewarded_total_coins\":10,\"xp_amount\":5,\"enabled\":true,\"ad_available\":%s}"),*EventId,*Match,*User,Ad?TEXT("true"):TEXT("false")); }
 FString Receipt(bool Rewarded=false,bool Duplicate=false) { return FString::Printf(TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"%s\",\"xp_gained\":5,\"coins_gained\":%d,\"total_xp\":100,\"coin_balance\":%d,\"level_before\":1,\"level\":2,\"level_up\":true,\"duplicate\":%s}"),*EventId,*Match,*User,Rewarded?TEXT("rewarded_claimed"):TEXT("normal_claimed"),Rewarded?10:1,Rewarded?10:1,Duplicate?TEXT("true"):TEXT("false")); }
 class FStore : public IDominonlineSessionStore
 { FString Value; public: bool Load(FString& Out) override {Out=Value;return !Value.IsEmpty();} bool Save(const FString& In) override {Value=In;return true;} bool Clear() override {Value.Empty();return true;} };
 class FHttp : public IDominonlineAccountTransport
 {
 public:
  struct FPending { EDominonlineAccountRequest Kind; FString Body; FDominonlineHttpCompletion Complete; };
  TArray<FPending> Queue;
  TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString& Body,const FString&,const FString&,FDominonlineHttpCompletion Complete) override { Queue.Add({Kind,Body,MoveTemp(Complete)});return nullptr; }
  void Reply(const FString& Json,int32 Status=200,bool Connected=true) {if(Queue.IsEmpty())return;auto P=MoveTemp(Queue[0]);Queue.RemoveAt(0);P.Complete({Connected,Status,Json});}
 };
 struct FRewardFixture
 {
  TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
  TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
  TStrongObjectPtr<UDominonlineRewardSubsystem> Rewards{NewObject<UDominonlineRewardSubsystem>(Owner.Get())};
  TSharedRef<FHttp> Http=MakeShared<FHttp>();
  FRewardFixture(bool TestAd=false) {Account->InstallTestServices(Http,MakeShared<FStore>());Rewards->InstallAccountForTest(Account.Get(),TestAd);}
  void Profile(int64 Coins,int64 XP)
  {
   const int32 Level=XP>=100?2:1;
   Http->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"reward_fixture\",\"display_name\":\"QA\",\"level\":%d,\"xp\":%lld,\"coins\":%lld}]"),*User,Level,static_cast<long long>(XP),static_cast<long long>(Coins)));
   Http->Reply(TEXT("\"player\""));
   Http->Reply(FString::Printf(TEXT("[{\"level\":%d,\"total_xp\":%lld,\"level_start_xp\":%d,\"next_level\":%d,\"next_level_xp\":%d}]"),Level,static_cast<long long>(XP),Level==2?100:0,Level+1,Level==2?200:100));
  }
  void Ready() {Account->Login(TEXT("qa@example.invalid"),TEXT("fixture-password"));Http->Reply(FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*User));Profile(0,95);}
  void Lookup(bool Ad=false) {Rewards->RequestCompletedMatchReward(Match);Http->Reply(EventJson(Ad));}
 };
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardProtocol,"Dominonline.Reward.Unit.Protocol",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardProtocol::RunTest(const FString&)
{
 using namespace DominonlineRewardProtocol; FDominonlineRewardEvent E; FDominonlineRewardResult R;
 TestTrue(TEXT("Normal event parses"),ParseEvent(EventJson(),User,Match,E));
 TestTrue(TEXT("Normal receipt parses level-up and separate balances"),ParseResult(Receipt(),User,E,R) && R.CoinsGained==1 && R.XPGained==5 && R.Level==2 && R.bLevelUp);
 TestTrue(TEXT("Rewarded receipt is total ten"),ParseResult(Receipt(true),User,E,R) && R.CoinsGained==10 && R.CoinBalance==10);
 TestFalse(TEXT("Wrong owner rejected"),ParseResult(Receipt(),Match,E,R));
 TestFalse(TEXT("Wrong event rejected"),ParseResult(Receipt().Replace(*EventId,*Match),User,E,R));
 TestFalse(TEXT("Inconsistent level-up rejected"),ParseResult(Receipt().Replace(TEXT("\"level_up\":true"),TEXT("\"level_up\":false")),User,E,R));
 TestFalse(TEXT("Pending receipt rejected"),ParseResult(Receipt().Replace(TEXT("normal_claimed"),TEXT("pending")),User,E,R));
 TestTrue(TEXT("Int64 exact precision"),ParseResult(Receipt().Replace(TEXT("\"coin_balance\":1"),TEXT("\"coin_balance\":9223372036854775807")),User,E,R) && R.CoinBalance==MAX_int64);
 for(const auto Bad:{TEXT("-1"),TEXT("1.1"),TEXT("1e3"),TEXT("9223372036854775808")})
  TestFalse(TEXT("Invalid coin amount rejected"),ParseResult(Receipt().Replace(TEXT("\"coin_balance\":1"),*(FString(TEXT("\"coin_balance\":"))+Bad)),User,E,R));
 TestFalse(TEXT("Malformed event rejected"),ParseEvent(TEXT("[]"),User,Match,E));
 TestTrue(TEXT("Error detail sanitized"),!SafeError(500,TEXT("{\"message\":\"secret-detail\"}")).Contains(TEXT("secret-detail")));
 const FString Body=ClaimBody(EventId,false)+LookupBody(Match);
 TestFalse(TEXT("RPC carries no amount or chosen user"),Body.Contains(TEXT("amount")) || Body.Contains(TEXT("user_id")) || Body.Contains(TEXT("xp")));
 TestTrue(TEXT("Reward endpoint is constrained RPC"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::RewardClaim,User).Equals(TEXT("/rest/v1/rpc/claim_my_match_reward")));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardFlow,"Dominonline.Reward.Unit.NormalRetryAndLogout",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardFlow::RunTest(const FString&)
{
 FRewardFixture F; F.Ready();F.Lookup();
 TestEqual(TEXT("Completed-event lookup reaches Pending"),F.Rewards->GetRewardState(),EDominonlineRewardState::Pending);
 F.Rewards->ClaimRewardedAlternative();TestTrue(TEXT("Production ad unavailable sends no request"),F.Http->Queue.IsEmpty());
 F.Rewards->ClaimNormalReward();F.Rewards->ClaimNormalReward();TestEqual(TEXT("Claim serialized"),F.Http->Queue.Num(),1);
 F.Http->Reply(TEXT(""),0,false);
 TestEqual(TEXT("Offline claim exposes retry state"),F.Rewards->GetRewardState(),EDominonlineRewardState::Error);
 TestEqual(TEXT("Offline claim never awards coins locally"),F.Account->GetProfile().Coins,static_cast<int64>(0));
 F.Rewards->RetryRewardRequest();F.Http->Reply(Receipt());F.Profile(1,100);
 TestTrue(TEXT("Server profile refresh updates independent balance and XP"),F.Account->IsReady() && F.Account->GetProfile().Coins==1 && F.Account->GetProfile().XP==100 && F.Account->GetProfile().Level==2);
 TestTrue(TEXT("XP gained and level-up exposed"),F.Rewards->GetRewardResult().XPGained==5 && F.Rewards->GetRewardResult().bLevelUp);
 F.Rewards->ClaimNormalReward();F.Http->Reply(Receipt(false,true));F.Profile(12,150);
 TestTrue(TEXT("Duplicate receipt is historical; cache uses fresh profile"),F.Rewards->GetRewardResult().bDuplicate && F.Account->GetProfile().Coins==12 && F.Account->GetProfile().XP==150);
 F.Rewards->RequestCompletedMatchReward(Match);auto Late=MoveTemp(F.Http->Queue[0]);F.Http->Queue.RemoveAt(0);
 F.Account->Logout();Late.Complete({true,200,EventJson()});
 TestTrue(TEXT("Late callback cannot restore logout reward state"),F.Rewards->GetRewardState()==EDominonlineRewardState::Idle && F.Rewards->GetRewardEvent().EventId.IsEmpty());
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardAlternative,"Dominonline.Reward.Unit.TrustedAlternativeAndErrors",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardAlternative::RunTest(const FString&)
{
 FRewardFixture F(true);F.Ready();F.Lookup(true);F.Rewards->ClaimRewardedAlternative();
 TestTrue(TEXT("Test-only trusted alternative sends choice, not amount"),F.Http->Queue.Num()==1 && F.Http->Queue[0].Body.Contains(TEXT("rewarded")) && !F.Http->Queue[0].Body.Contains(TEXT("10")));
 F.Http->Reply(Receipt(true));F.Profile(10,100);
 TestTrue(TEXT("Rewarded alternative returns ten total"),F.Rewards->GetRewardResult().CoinsGained==10 && F.Account->GetProfile().Coins==10);
 F.Rewards->ClaimNormalReward();F.Http->Reply(TEXT("{\"message\":\"reward_outcome_conflict\"}"),400);
 TestEqual(TEXT("Opposite outcome error surfaces"),F.Rewards->GetRewardState(),EDominonlineRewardState::Error);
 TestEqual(TEXT("Conflict leaves cached balance unchanged"),F.Account->GetProfile().Coins,static_cast<int64>(10));
 F.Rewards->RequestCompletedMatchReward(Match);F.Http->Reply(EventJson().Replace(TEXT("pending"),TEXT("rewarded_claimed")));
 TestEqual(TEXT("Reopening claimed event automatically requests receipt"),F.Rewards->GetRewardState(),EDominonlineRewardState::Claiming);
 F.Http->Reply(Receipt(true,true));F.Http->Reply(TEXT(""),0,false);
 TestTrue(TEXT("Profile refresh failure keeps successful immutable receipt"),F.Rewards->GetRewardState()==EDominonlineRewardState::Claimed && F.Rewards->GetRewardResult().bDuplicate);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardOfflineMatchFlow,"Dominonline.Reward.Unit.OfflineMatchCoinFlow",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardOfflineMatchFlow::RunTest(const FString&)
{
 using namespace DominonlineRewardProtocol;
 // 1. Endpoints and error mapping for all offline_match_* codes.
 TestEqual(TEXT("Begin offline endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::OfflineMatchBegin, User), FString(TEXT("/rest/v1/rpc/begin_offline_match")));
 TestEqual(TEXT("Finish offline endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::OfflineMatchFinish, User), FString(TEXT("/rest/v1/rpc/finish_offline_match")));
 for (const TCHAR* Code : {TEXT("offline_auth_required"), TEXT("offline_match_invalid"), TEXT("offline_match_not_found"), TEXT("offline_match_cancelled"), TEXT("offline_match_expired"), TEXT("offline_match_too_short")})
 {
  const FString Msg = SafeError(400, FString::Printf(TEXT("{\"message\":\"%s\"}"), Code));
  TestFalse(FString::Printf(TEXT("Raw %s code not exposed"), Code), Msg.Contains(Code));
  TestFalse(FString::Printf(TEXT("%s produces non-empty message"), Code), Msg.IsEmpty());
 }
 const FString ShortMsg = SafeError(400, TEXT("{\"error\":\"offline_match_too_short\",\"seconds_left\":47}"));
 TestTrue(TEXT("Too-short error includes seconds_left"), ShortMsg.Contains(TEXT("47")));

 // 2. Happy path: begin_offline_match -> finish_offline_match(rewarded=true) -> get_my_match_reward -> claim_my_match_reward.
 FRewardFixture F;
 F.Ready();
 F.Rewards->BeginOfflineMatch();
 TestEqual(TEXT("Begin sends OfflineMatchBegin RPC"), F.Http->Queue.Num(), 1);
 TestEqual(TEXT("Begin request kind"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::OfflineMatchBegin);
 F.Http->Reply(FString::Printf(TEXT("{\"match_id\":\"%s\",\"started_at\":\"2026-11-22T10:00:00Z\"}"), *Match));

 F.Rewards->FinishOfflineMatch(true);
 TestEqual(TEXT("Finish sends OfflineMatchFinish RPC"), F.Http->Queue.Num(), 1);
 TestEqual(TEXT("Finish request kind"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::OfflineMatchFinish);
 TestTrue(TEXT("Finish body carries p_match and p_won"), F.Http->Queue[0].Body.Contains(Match) && F.Http->Queue[0].Body.Contains(TEXT("\"p_won\"")) && F.Http->Queue[0].Body.Contains(TEXT("true")));
 F.Http->Reply(FString::Printf(TEXT("{\"finished\":true,\"duplicate\":false,\"match_id\":\"%s\",\"won\":true,\"rewarded\":true,\"reward_event_id\":\"%s\",\"paid_today\":1,\"daily_paid_limit\":15}"), *Match, *EventId));
 TestEqual(TEXT("Rewarded finish triggers RewardLookup"), F.Http->Queue.Num(), 1);
 TestEqual(TEXT("Lookup request kind"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::RewardLookup);
 F.Http->Reply(EventJson(false));
 TestEqual(TEXT("Reward lookup reaches Pending"), F.Rewards->GetRewardState(), EDominonlineRewardState::Pending);
 F.Rewards->ClaimNormalReward();
 TestEqual(TEXT("Claim sends RewardClaim"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::RewardClaim);
 F.Http->Reply(Receipt(false));
 F.Profile(10, 100);
 TestEqual(TEXT("Claimed state reached"), F.Rewards->GetRewardState(), EDominonlineRewardState::Claimed);

 // 3. Daily cap reached (rewarded=false) shows Azerbaijani limit message and does not call RewardLookup.
 F.Rewards->BeginOfflineMatch();
 F.Http->Reply(FString::Printf(TEXT("{\"match_id\":\"%s\",\"started_at\":\"2026-11-22T10:10:00Z\"}"), *Match));
 F.Rewards->FinishOfflineMatch(false);
 F.Http->Reply(FString::Printf(TEXT("{\"finished\":true,\"duplicate\":false,\"match_id\":\"%s\",\"won\":false,\"rewarded\":false,\"reward_event_id\":null,\"paid_today\":15,\"daily_paid_limit\":15}"), *Match));
 TestTrue(TEXT("No RewardLookup after cap"), F.Http->Queue.IsEmpty());
 TestTrue(TEXT("Cap message shows 15/15"), F.Rewards->GetRewardMessage().Contains(TEXT("15/15")));

 // 4. Match started offline (no BeginOfflineMatch / network failed) awards no coin and shows safe message.
 F.Rewards->FinishOfflineMatch(true);
 TestTrue(TEXT("No RPC sent for unstarted offline match"), F.Http->Queue.IsEmpty());
 TestEqual(TEXT("Error state for offline-started match"), F.Rewards->GetRewardState(), EDominonlineRewardState::Error);
 TestTrue(TEXT("Offline-started match message explains no coin"), F.Rewards->GetRewardMessage().Contains(TEXT("coin")));

 // 5. Too-short error from finish_offline_match surfaces localized message with remaining seconds.
 F.Rewards->BeginOfflineMatch();
 F.Http->Reply(FString::Printf(TEXT("{\"match_id\":\"%s\",\"started_at\":\"2026-11-22T10:15:00Z\"}"), *Match));
 F.Rewards->FinishOfflineMatch(true);
 F.Http->Reply(TEXT("{\"error\":\"offline_match_too_short\",\"seconds_left\":95}"), 400);
 TestEqual(TEXT("Too-short sets Error state"), F.Rewards->GetRewardState(), EDominonlineRewardState::Error);
 TestTrue(TEXT("Too-short message shows 95s"), F.Rewards->GetRewardMessage().Contains(TEXT("95")));

 // 6. Duplicate unrewarded finish_offline_match (e.g., paid_today=0) never displays 0/15 cap.
 F.Rewards->BeginOfflineMatch();
 F.Http->Reply(FString::Printf(TEXT("{\"match_id\":\"%s\",\"started_at\":\"2026-11-22T10:20:00Z\"}"), *Match));
 F.Rewards->FinishOfflineMatch(true);
 F.Http->Reply(FString::Printf(TEXT("{\"finished\":true,\"duplicate\":true,\"match_id\":\"%s\",\"won\":true,\"rewarded\":false,\"reward_event_id\":null,\"paid_today\":0,\"daily_paid_limit\":15}"), *Match));
 TestTrue(TEXT("No RewardLookup on duplicate unrewarded finish"), F.Http->Queue.IsEmpty());
 TestEqual(TEXT("Duplicate unrewarded finish sets Idle"), F.Rewards->GetRewardState(), EDominonlineRewardState::Idle);
 TestFalse(TEXT("Duplicate unrewarded finish never shows 0/15"), F.Rewards->GetRewardMessage().Contains(TEXT("0/15")));
 TestTrue(TEXT("Duplicate unrewarded finish explains already recorded"), F.Rewards->GetRewardMessage().Contains(TEXT("qeydə alınıb")));

 // 7. BeginOfflineMatch while Account is busy queues and sends once Account becomes Ready.
 F.Account->RefreshSession();
 TestTrue(TEXT("Account is busy during RefreshSession"), F.Account->IsBusy());
 F.Rewards->BeginOfflineMatch();
 TestEqual(TEXT("Only Refresh request queued while Account is busy"), F.Http->Queue.Num(), 1);
 TestEqual(TEXT("Queued request is Refresh"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::Refresh);
 F.Http->Reply(FString::Printf(TEXT("{\"access_token\":\"fixture.token.value2\",\"refresh_token\":\"fixture-refresh-2\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
 F.Profile(10, 100);
 TestEqual(TEXT("Pending OfflineMatchBegin sent automatically when Account ready"), F.Http->Queue.Num(), 1);
 TestEqual(TEXT("Auto-sent request is OfflineMatchBegin"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::OfflineMatchBegin);
 F.Http->Reply(FString::Printf(TEXT("{\"match_id\":\"%s\",\"started_at\":\"2026-11-22T10:25:00Z\"}"), *Match));

 // 8. Offline guest / signed-out FinishOfflineMatch shows sign-in prompt.
 F.Account->SignInAsGuest();
 F.Rewards->FinishOfflineMatch(true);
 TestTrue(TEXT("No RPC sent for guest"), F.Http->Queue.IsEmpty());
 TestEqual(TEXT("Guest finish sets Error"), F.Rewards->GetRewardState(), EDominonlineRewardState::Error);
 TestEqual(TEXT("Guest message prompts sign-in"), F.Rewards->GetRewardMessage(), FString(TEXT("Coin qazanmaq üçün hesabınıza daxil olun.")));
 return true;
}
}
#endif
