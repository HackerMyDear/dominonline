#include "Misc/AutomationTest.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineNameRenderer.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_DEV_AUTOMATION_TESTS
// Reuse the committed catalog fixture; gift tests extend its transport scenarios.
namespace DominonlineInventoryTestInternal { FString Snapshot(bool GoldOwned,bool GoldEquipped,int32 Level); }
namespace DominonlineGiftTestInternal
{
 const FString User=TEXT("11111111-1111-4111-8111-111111111111"),GiftTargetUser=TEXT("66666666-6666-4666-8666-666666666666"),GiftId=TEXT("77777777-7777-4777-8777-777777777777");
 FString Lookup(const FString& Username=TEXT("gift_target"),const FString& Id=GiftTargetUser)
 {return FString::Printf(TEXT("[{\"user_id\":\"%s\",\"username\":\"%s\",\"display_name\":\"Əhməd\",\"level\":1}]"),*Id,*Username);}
 FString Receipt(const FDominonlineGiftIntent& I,bool Duplicate=false)
 {return FString::Printf(TEXT("{\"gift_id\":\"%s\",\"request_id\":\"%s\",\"sender_user_id\":\"%s\",\"recipient_user_id\":\"%s\",\"recipient_username\":\"%s\",\"item_id\":\"33333333-3333-4333-8333-333333333333\",\"inventory_id\":\"88888888-8888-4888-8888-888888888888\",\"item_key\":\"name_gold\",\"coin_cost\":1000,\"coin_balance\":1000,\"status\":\"completed\",\"duplicate\":%s}"),*GiftId,*I.Reference,*I.OwnerId,*I.RecipientId,*I.Username,Duplicate?TEXT("true"):TEXT("false"));}
 FString History(const FString& Own,bool Received=false)
 {return FString::Printf(TEXT("{\"user_id\":\"%s\",\"unread_count\":%d,\"gifts\":[{\"gift_id\":\"%s\",\"request_id\":\"99999999-9999-4999-8999-999999999999\",\"sender_user_id\":\"%s\",\"recipient_user_id\":\"%s\",\"sender_username\":\"gift_sender\",\"sender_display_name\":\"Göndərən\",\"recipient_username\":\"gift_target\",\"recipient_display_name\":\"Əhməd\",\"item_key\":\"name_gold\",\"item_name\":\"Qızılı ad\",\"coin_cost\":1000,\"status\":\"completed\",\"message\":\"Təbriklər!\",\"created_at\":\"2026-10-09T10:00:00Z\",\"is_received\":%s,\"is_read\":false}]}"),*Own,Received?1:0,*GiftId,*User,*GiftTargetUser,Received?TEXT("true"):TEXT("false"));}
 class FSessionStore:public IDominonlineSessionStore {public:bool Load(FString&) override{return false;}bool Save(const FString&) override{return true;}bool Clear() override{return true;}};
 class FIntentStore:public IDominonlineGiftIntentStore
 {public:FDominonlineGiftIntent Value;bool Writable=true;
 bool Load(const FString& Own,FDominonlineGiftIntent& Out,bool& Exists) override{Exists=!Value.Reference.IsEmpty();Out=Value;return !Exists||Value.OwnerId==Own;}
 bool Save(const FDominonlineGiftIntent& I) override{if(!Writable)return false;Value=I;return true;}
 bool Clear(const FString&) override{Value={};return true;}};
 class FHttp:public IDominonlineAccountTransport
 {public:struct FPending{EDominonlineAccountRequest Kind;FString Body;FDominonlineHttpCompletion Callback;};TArray<FPending> Queue;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest K,const FString& B,const FString&,const FString&,FDominonlineHttpCompletion C) override{Queue.Add({K,B,MoveTemp(C)});return nullptr;}
 void Reply(EDominonlineAccountRequest K,const FString& Json,int32 Status=200,bool Connected=true){const int32 N=Queue.IndexOfByPredicate([&](const auto& P){return P.Kind==K;});if(N==INDEX_NONE)return;auto P=MoveTemp(Queue[N]);Queue.RemoveAt(N);P.Callback({Connected,Status,Json});}
 int32 Count(EDominonlineAccountRequest K) const{return Queue.FilterByPredicate([&](const auto& P){return P.Kind==K;}).Num();}
 };
 struct FFixture
 {
 TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory{NewObject<UDominonlineInventorySubsystem>(Owner.Get())};TStrongObjectPtr<UDominonlineGiftSubsystem> Gifts{NewObject<UDominonlineGiftSubsystem>(Owner.Get())};
 TSharedRef<FHttp> Http=MakeShared<FHttp>();TSharedRef<FIntentStore> Store=MakeShared<FIntentStore>();
 FFixture(){Account->InstallTestServices(Http,MakeShared<FSessionStore>());Inventory->InstallAccountForTest(Account.Get());Gifts->InstallForTest(Account.Get(),Inventory.Get(),Store);}
 void Profile(int64 Coins){Http->Reply(EDominonlineAccountRequest::Profile,FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"gift_sender\",\"display_name\":\"Göndərən\",\"level\":5,\"xp\":400,\"coins\":%lld}]"),*User,static_cast<long long>(Coins)));Http->Reply(EDominonlineAccountRequest::Role,TEXT("\"player\""));Http->Reply(EDominonlineAccountRequest::Progression,TEXT("[{\"level\":5,\"total_xp\":400,\"level_start_xp\":400,\"next_level\":null,\"next_level_xp\":null}]"));Http->Reply(EDominonlineAccountRequest::CosmeticsSnapshot,DominonlineInventoryTestInternal::Snapshot(false,false,5));Http->Reply(EDominonlineAccountRequest::GiftHistory,FString::Printf(TEXT("{\"user_id\":\"%s\",\"unread_count\":0,\"gifts\":[]}"),*User));}
 void Ready(){Account->Login(TEXT("qa@example.invalid"),TEXT("fixture-password"));Http->Reply(EDominonlineAccountRequest::Login,FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*User));Profile(2000);}
 void Target(){Gifts->Lookup(TEXT("GIFT_TARGET"));Http->Reply(EDominonlineAccountRequest::GiftLookup,Lookup());}
 };
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiftLookupTest,"Dominonline.Gift.Unit.ExactLookupAndHistoryPrivacy",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FGiftLookupTest::RunTest(const FString&)
{
 TArray<FDominonlineGiftRecipient> R;TestTrue(TEXT("Exact case insensitive identity and lower level recipient"),DominonlineGiftProtocol::ParseLookup(Lookup(),TEXT("GIFT_TARGET"),R)&&R.Num()==1&&R[0].Level==1);
 TestFalse(TEXT("Wrong username cannot be selected"),DominonlineGiftProtocol::ParseLookup(Lookup(),TEXT("other_target"),R));TestFalse(TEXT("Prefix wildcard rejected"),DominonlineGiftProtocol::ValidUsername(TEXT("gift_%")));
 TestTrue(TEXT("Unknown recipient empty result"),DominonlineGiftProtocol::ParseLookup(TEXT("[]"),TEXT("gift_target"),R)&&R.IsEmpty());
 TArray<FDominonlineGiftHistoryRow> Rows;int64 Unread=0;TestTrue(TEXT("Sent history parsed"),DominonlineGiftProtocol::ParseHistory(History(User),User,Rows,Unread)&&!Rows[0].bReceived&&Rows[0].Cost==1000);
 TestTrue(TEXT("Received identity item date message and notification"),DominonlineGiftProtocol::ParseHistory(History(GiftTargetUser,true),GiftTargetUser,Rows,Unread)&&Rows[0].bReceived&&Unread==1&&Rows[0].Message==TEXT("Təbriklər!"));
 TestFalse(TEXT("Unrelated rows rejected"),DominonlineGiftProtocol::ParseHistory(History(GiftId),GiftId,Rows,Unread));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiftRulesTest,"Dominonline.Gift.Unit.RulesErrorsPreviewAndConfirmationMath",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FGiftRulesTest::RunTest(const FString&)
{
 FDominonlineCosmeticItem I;I.bGiftable=I.bCoinPurchasable=I.bHasCoinPrice=true;I.RequiredLevel=5;I.CoinPrice=1000;
 TestTrue(TEXT("Eligible sender may gift to lower level recipient; recipient level absent from spend gate"),DominonlineGiftProtocol::Giftable(I,5,2000));
 TestFalse(TEXT("Below level sender denied"),DominonlineGiftProtocol::Giftable(I,1,2000));TestFalse(TEXT("Insufficient coins denied"),DominonlineGiftProtocol::Giftable(I,5,999));I.bGiftable=false;TestFalse(TEXT("Non giftable denied"),DominonlineGiftProtocol::Giftable(I,5,2000));I.bGiftable=true;I.bTournamentExclusive=true;TestFalse(TEXT("Tournament gift denied by default"),DominonlineGiftProtocol::Giftable(I,5,2000));
 int64 After=0;TestTrue(TEXT("Purchase and gift confirmation exact math"),DominonlineGiftProtocol::BalanceAfter(2500,1000,After)&&After==1500);TestTrue(TEXT("Max bigint safe subtraction"),DominonlineGiftProtocol::BalanceAfter(MAX_int64,MAX_int64,After)&&After==0);TestFalse(TEXT("No negative confirmation balance"),DominonlineGiftProtocol::BalanceAfter(999,1000,After));
 for(const auto* Code:{TEXT("gift_self_denied"),TEXT("gift_insufficient_coins"),TEXT("gift_not_giftable"),TEXT("gift_already_owned"),TEXT("gift_level_required"),TEXT("gift_sender_too_new")})TestFalse(TEXT("Raw rejection code not shown"),DominonlineGiftProtocol::SafeError(400,DominonlineGiftProtocol::FieldBody(TEXT("message"),Code)).Contains(Code));
 TestTrue(TEXT("gift_sender_too_new explains 5 online matches requirement"),DominonlineGiftProtocol::SafeError(400,DominonlineGiftProtocol::FieldBody(TEXT("message"),TEXT("gift_sender_too_new"))).Contains(TEXT("5 online matç")));
 TestFalse(TEXT("Backend details never exposed"),DominonlineGiftProtocol::SafeError(500,TEXT("{\"message\":\"server-secret\"}")).Contains(TEXT("server-secret")));
 TestFalse(TEXT("Rich text denied"),DominonlineGiftProtocol::ValidMessage(TEXT("<b>gift</b>")));TestFalse(TEXT("Long message denied"),DominonlineGiftProtocol::ValidMessage(FString::ChrN(81,'x')));
 auto* L=NewObject<UTextBlock>();const auto Style=DominonlineInventoryProtocol::ParseNameStyle(TEXT("{\"text_color\":\"#E8BE62\",\"outline_strength\":1,\"badge_key\":\"premium\"}"));DominonlineNameRenderer::Apply(L,TEXT("Əhməd"),Style);TestTrue(TEXT("Warm gold premium preview static outline no shader"),Style.TextColor.R>Style.TextColor.B&&L->GetFont().OutlineSettings.OutlineSize==1&&L->GetFont().FontMaterial==nullptr);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiftRetryTest,"Dominonline.Gift.Unit.DurableRetryDoubleClickAndAuthoritativeBalance",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FGiftRetryTest::RunTest(const FString&)
{
 FFixture F;F.Ready();F.Target();TestTrue(TEXT("Gift UI ready after exact lookup"),F.Gifts->CanGift(TEXT("name_gold")));
 F.Gifts->SendGift(TEXT("name_gold"),GiftTargetUser,TEXT("Təbriklər!"));const auto Intent=F.Gifts->PendingForTest();TestTrue(TEXT("Confirmed intent persisted before send"),F.Store->Value.Reference==Intent.Reference&&!Intent.Reference.IsEmpty());
 F.Gifts->SendGift(TEXT("name_gold"),GiftTargetUser,TEXT("Təbriklər!"));TestEqual(TEXT("Double click sends one RPC"),F.Http->Count(EDominonlineAccountRequest::GiftSend),1);
 F.Http->Reply(EDominonlineAccountRequest::GiftSend,FString(),0,false);TestTrue(TEXT("Offline retains UUID and balance"),F.Gifts->HasPendingGift()&&F.Account->GetProfile().Coins==2000);
 // New subsystem models a fresh process reading the durable store.
 F.Gifts->Deinitialize();TStrongObjectPtr<UDominonlineGiftSubsystem> Restart{NewObject<UDominonlineGiftSubsystem>(F.Owner.Get())};Restart->InstallForTest(F.Account.Get(),F.Inventory.Get(),F.Store);F.Http->Reply(EDominonlineAccountRequest::GiftHistory,FString::Printf(TEXT("{\"user_id\":\"%s\",\"unread_count\":0,\"gifts\":[]}"),*User));
 TestTrue(TEXT("App restart loads pending request without auto spend"),Restart->HasPendingGift()&&F.Http->Count(EDominonlineAccountRequest::GiftSend)==0);
 Restart->RetryPending();TestEqual(TEXT("Restart retry original UUID"),Restart->PendingForTest().Reference,Intent.Reference);
 F.Http->Reply(EDominonlineAccountRequest::GiftSend,Receipt(Intent,true));F.Profile(1500);
 TestTrue(TEXT("Duplicate receipt accepted cleared durable request"),Restart->GetReceipt().bDuplicate&&!Restart->HasPendingGift()&&F.Store->Value.Reference.IsEmpty());
 TestEqual(TEXT("Historical receipt balance does not overwrite newer profile"),F.Account->GetProfile().Coins,static_cast<int64>(1500));
 FDominonlineGiftReceipt R;TestFalse(TEXT("Wrong recipient receipt denied"),DominonlineGiftProtocol::ParseReceipt(Receipt(Intent).Replace(*GiftTargetUser,*User),Intent,R));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiftGuardTest,"Dominonline.Gift.Unit.SelfSelectionPersistenceFailureAndLogout",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FGiftGuardTest::RunTest(const FString&)
{
 FFixture F;F.Ready();F.Gifts->Lookup(TEXT("gift_sender"));F.Http->Reply(EDominonlineAccountRequest::GiftLookup,Lookup(TEXT("gift_sender"),User));F.Gifts->SendGift(TEXT("name_gold"),User,FString());TestEqual(TEXT("Self gift sends no request"),F.Http->Count(EDominonlineAccountRequest::GiftSend),0);
 F.Target();F.Store->Writable=false;F.Gifts->SendGift(TEXT("name_gold"),GiftTargetUser,FString());TestTrue(TEXT("Failed durable save cannot spend"),F.Http->Count(EDominonlineAccountRequest::GiftSend)==0&&F.Gifts->HasPendingGift());
 F.Store->Writable=true;F.Gifts->RetryPending();const auto I=F.Gifts->PendingForTest();auto Late=MoveTemp(F.Http->Queue[F.Http->Queue.IndexOfByPredicate([](const auto& Q){return Q.Kind==EDominonlineAccountRequest::GiftSend;})]);F.Http->Queue.RemoveAll([](const auto& Q){return Q.Kind==EDominonlineAccountRequest::GiftSend;});
 F.Account->Logout();Late.Callback({true,200,Receipt(I)});TestTrue(TEXT("Logout clears UI and ignores late response; restart intent retained"),F.Gifts->GetHistory().IsEmpty()&&F.Gifts->GetRecipients().IsEmpty()&&F.Gifts->GetReceipt().GiftId.IsEmpty()&&!F.Store->Value.Reference.IsEmpty());
 return true;
}
}
#endif
