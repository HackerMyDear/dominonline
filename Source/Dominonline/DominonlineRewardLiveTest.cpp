#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineRewardWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace
{
 class FVisualHttp : public IDominonlineAccountTransport
 {
  struct FPending {EDominonlineAccountRequest Kind;FString Body;FDominonlineHttpCompletion Complete;};
  TArray<FPending> Queue;
 public:
  bool bClaimed=false,bDuplicate=false,bOffline=false,bAd=false;
  int32 Coins=0;
  const FString User=TEXT("11111111-1111-4111-8111-111111111111"),Match=TEXT("22222222-2222-4222-8222-222222222222"),Event=TEXT("33333333-3333-4333-8333-333333333333");
  TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString& Body,const FString&,const FString&,FDominonlineHttpCompletion Complete) override {Queue.Add({Kind,Body,MoveTemp(Complete)});return nullptr;}
  void Tick()
  {
   if(Queue.IsEmpty())return;auto P=MoveTemp(Queue[0]);Queue.RemoveAt(0);FDominonlineHttpResult R{true,200,FString()};
   if(P.Kind==EDominonlineAccountRequest::Login)R.Json=FString::Printf(TEXT("{\"access_token\":\"visual.reward.token\",\"refresh_token\":\"visual-reward-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*User);
   else if(P.Kind==EDominonlineAccountRequest::Profile)R.Json=FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"reward_visual\",\"display_name\":\"Visual QA\",\"level\":%d,\"xp\":%d,\"coins\":%d}]"),*User,bClaimed?2:1,bClaimed?100:95,Coins);
   else if(P.Kind==EDominonlineAccountRequest::Role)R.Json=TEXT("\"player\"");
   else if(P.Kind==EDominonlineAccountRequest::Progression)R.Json=FString::Printf(TEXT("[{\"level\":%d,\"total_xp\":%d,\"level_start_xp\":%d,\"next_level\":%d,\"next_level_xp\":%d}]"),bClaimed?2:1,bClaimed?100:95,bClaimed?100:0,bClaimed?3:2,bClaimed?200:100);
   else if(P.Kind==EDominonlineAccountRequest::RewardLookup)R.Json=FString::Printf(TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"pending\",\"normal_coins\":1,\"rewarded_total_coins\":10,\"xp_amount\":5,\"enabled\":true,\"ad_available\":%s}"),*Event,*Match,*User,bAd?TEXT("true"):TEXT("false"));
   else if(P.Kind==EDominonlineAccountRequest::RewardClaim)
   {
    if(bOffline){bOffline=false;P.Complete({false,0,FString()});return;}
    bDuplicate=bClaimed; bClaimed=true;const bool Ad=P.Body.Contains(TEXT("rewarded"));Coins=Ad?10:1;
    R.Json=FString::Printf(TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"%s\",\"xp_gained\":5,\"coins_gained\":%d,\"total_xp\":100,\"coin_balance\":%d,\"level_before\":1,\"level\":2,\"level_up\":true,\"duplicate\":%s}"),*Event,*Match,*User,Ad?TEXT("rewarded_claimed"):TEXT("normal_claimed"),Coins,Coins,bDuplicate?TEXT("true"):TEXT("false"));
   }
   else R.Status=204;
   P.Complete(R);
  }
 };
 class FRewardCommand : public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;bool Visual;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> Owner;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineRewardSubsystem> Rewards;
  TSharedPtr<FVisualHttp> Http;FString Match;FGuid Slot;
  UDominonlineRewardWidget* Widget() const
  {for(TObjectIterator<UDominonlineRewardWidget> It;It;++It)if(!It->IsTemplate() && It->GetGameInstance()==Owner.Get() && It->IsInViewport())return *It;return nullptr;}
  void Capture(const TCHAR* Name)
  {if(Visual)FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("EconomyValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);}
  bool Finish(bool Success)
  {if(Account.IsValid())Account->Logout();if(Rewards.IsValid())Rewards->HideRewardPresentation();return Success;}
 public:
  FRewardCommand(FAutomationTestBase* InTest,bool InVisual):Test(InTest),Visual(InVisual){}
  bool Update() override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0)
   {
    for(const auto& C:GEngine->GetWorldContexts())if(C.World() && (C.WorldType==EWorldType::Game || C.WorldType==EWorldType::PIE)){Owner.Reset(C.World()->GetGameInstance());break;}
    if(!Owner.IsValid()){Test->AddError(TEXT("Reward validation requires a game viewport."));return true;}
    Account.Reset(Owner->GetSubsystem<UDominonlineAccountSubsystem>());Rewards.Reset(Owner->GetSubsystem<UDominonlineRewardSubsystem>());
    if(Visual)
    {Slot=FGuid::NewGuid();Http=MakeShared<FVisualHttp>();Account->InstallTestServices(Http.ToSharedRef(),DominonlineAccountServices::ProtectedTestStore(Slot));Match=Http->Match;Account->Login(TEXT("visual@example.invalid"),TEXT("visual-fixture-password"));}
    else
    {
     const FString Email=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));FString Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));Match=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_MATCH"));
     if(Email.IsEmpty() || Password.IsEmpty() || !DominonlineRewardProtocol::ValidId(Match) || !FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot))
     {Test->AddError(TEXT("Live reward test requires isolated fixture credentials and a trusted registered match."));return true;}
     Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));Account->Login(Email,Password);FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();
    }
    Rewards->InstallAccountForTest(Account.Get());Deadline=Now+100;Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(TEXT("Reward fixture timed out."));return Finish(true);}
   if(Now<Next)return false;
   if(Visual)Http->Tick();
   if(Phase==1)
   {
    if(Account->IsBusy())return false;
    if(!Test->TestTrue(TEXT("Ordinary Auth fixture Ready at XP95 coins0"),Account->IsReady() && Account->GetProfile().XP==95 && Account->GetProfile().Coins==0))return Finish(true);
    Rewards->RequestCompletedMatchReward(Match);Phase=2;return false;
   }
   if(Phase==2)
   {
    if(Rewards->IsBusy())return false;
    if(!Test->TestEqual(TEXT("Own trusted completed match becomes Pending"),Rewards->GetRewardState(),EDominonlineRewardState::Pending))return Finish(true);
    Test->TestFalse(TEXT("Production rewarded ad disabled"),Rewards->IsAdOptionAvailable());
    if(auto* W=Widget())
    {
     Test->TestTrue(TEXT("Pending UI shows backend coin/XP"),W->SummaryForTest().Contains(TEXT("+1 Coin")) && W->SummaryForTest().Contains(TEXT("+5 XP")));
     Test->TestTrue(TEXT("Pending result displays separate XP and Coin cards"),W->RewardCardsVisibleForTest() && W->XPRewardCardForTest().Contains(TEXT("+5 XP")) && W->CoinRewardCardForTest().Contains(TEXT("+1 Coin")));
     Test->TestFalse(TEXT("Unavailable ad button disabled"),W->AdEnabledForTest());
    }
    else Test->AddError(TEXT("Reward widget missing in viewport."));
    Capture(TEXT("01-normal-option-ad-unavailable"));Phase=3;Next=Now+1;return false;
   }
   if(Phase==3){if(Visual)Http->bOffline=true;Rewards->ClaimNormalReward();Phase=4;return false;}
   if(Phase==4)
   {
    if(Rewards->IsBusy())return false;
    if(Visual && Rewards->GetRewardState()==EDominonlineRewardState::Error)
    {Test->TestEqual(TEXT("Offline UI does not mutate balance"),Account->GetProfile().Coins,static_cast<int64>(0));Capture(TEXT("02-offline-retry"));Phase=5;Next=Now+1;return false;}
    Phase=6;
   }
   if(Phase==5){Rewards->RetryRewardRequest();Phase=6;return false;}
   if(Phase==6)
   {
    if(Rewards->IsBusy() || Account->IsBusy() || Account->IsRefreshingProfileSilently())return false;
    if(!Test->TestTrue(TEXT("Live normal reward exactly1 coin and5XP; crosses level2"),Rewards->GetRewardState()==EDominonlineRewardState::Claimed && Account->IsReady() && Account->GetProfile().Coins==1 && Account->GetProfile().XP==100 && Account->GetProfile().Level==2 && Rewards->GetRewardResult().bLevelUp && !Rewards->GetRewardResult().bDuplicate))return Finish(true);
    if(auto* W=Widget())
    {
     Test->TestTrue(TEXT("Result UI shows XP gain and level up"),W->SummaryForTest().Contains(TEXT("+5 XP")) && W->LevelUpForTest().Contains(TEXT("Səviyyə 2")));
     Test->TestTrue(TEXT("Claimed result keeps server receipt values in separate cards"),W->RewardCardsVisibleForTest() && W->XPRewardCardForTest().Contains(TEXT("+5 XP")) && W->CoinRewardCardForTest().Contains(TEXT("+1 Coin")));
    }
    Capture(TEXT("03-normal-level-up"));Phase=7;Next=Now+1;return false;
   }
   if(Phase==7){Rewards->ClaimNormalReward();Phase=8;return false;}
   if(Phase==8)
   {
    if(Rewards->IsBusy() || Account->IsBusy() || Account->IsRefreshingProfileSilently())return false;
    Test->TestTrue(TEXT("Live retry is duplicate with no balance increase"),Rewards->GetRewardState()==EDominonlineRewardState::Claimed && Rewards->GetRewardResult().bDuplicate && Account->GetProfile().Coins==1 && Account->GetProfile().XP==100);
    if(auto* W=Widget())Test->TestTrue(TEXT("Duplicate UI does not repeat level-up celebration"),W->LevelUpForTest().IsEmpty());
    Capture(TEXT("04-duplicate-receipt"));Phase=9;Next=Now+1;return false;
   }
   if(Phase==9)
   {
    if(!Visual){Account->Logout();Test->TestTrue(TEXT("Logout clears reward/profile/token state"),Rewards->GetRewardState()==EDominonlineRewardState::Idle && !Account->HasSession() && Account->GetProfile().UserId.IsEmpty());return true;}
    // This is a rendered response fixture, never real ad verification.
    Http->bClaimed=false;Http->Coins=0;Http->bAd=true;Rewards->InstallAccountForTest(Account.Get(),true);Rewards->RequestCompletedMatchReward(Match);Phase=10;return false;
   }
   if(Phase==10){if(Rewards->IsBusy())return false;Capture(TEXT("05-test-only-ad-alternative"));Phase=11;Next=Now+1;return false;}
   if(Phase==11){Rewards->ClaimRewardedAlternative();Phase=12;return false;}
   if(Phase==12)
   {
    if(Rewards->IsBusy() || Account->IsBusy() || Account->IsRefreshingProfileSilently())return false;
    Test->TestTrue(TEXT("Test-only rendered alternative is10total"),Rewards->GetRewardState()==EDominonlineRewardState::Claimed && Rewards->GetRewardResult().CoinsGained==10 && Account->GetProfile().Coins==10);
    Capture(TEXT("06-test-only-ten-total"));Phase=13;Next=Now+1;return false;
   }
   return Finish(true);
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardLive,"Dominonline.Reward.Live.NormalFixture",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardLive::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(FRewardCommand(this,false));return true;}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardVisual,"Dominonline.Reward.Visual",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRewardVisual::RunTest(const FString&){AddInfo(TEXT("Rendered reward responses are fixtures. Ten-coin ad alternative is test-only; physical input and real ad verification require separate validation."));ADD_LATENT_AUTOMATION_COMMAND(FRewardCommand(this,true));return true;}
#endif
