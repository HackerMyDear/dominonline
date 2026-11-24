#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineAccountWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineSocialWidget.h"
#include "DominonlineSocialSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineRewardWidget.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineRewardPreviewPanel.h"
#include "DominoPlayerController.h"
#include "DominoUiKit.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoNoScrollAccessor
{
    static void Resize(UDominonlineInventoryWidget& W,FIntPoint Size){W.UpdateResponsiveLayout(Size);}
    static void Resize(UDominonlineTournamentWidget& W,FIntPoint Size){W.UpdateResponsiveLayout(Size);}
    static void Resize(UDominonlineSocialWidget& W,FIntPoint Size){W.UpdateResponsiveLayout(Size);}
    static FString Page(UDominonlineInventoryWidget& W){return W.PageLabel->GetText().ToString();}
    static FString Page(UDominonlineTournamentWidget& W){return W.PageLabel->GetText().ToString();}
    static FString Page(UDominonlineSocialWidget& W){return W.PageLabel->GetText().ToString();}
    static void Next(UDominonlineInventoryWidget& W){W.PageNext->OnClicked.Broadcast();}
    static void Next(UDominonlineTournamentWidget& W){W.PageNext->OnClicked.Broadcast();}
    static void Next(UDominonlineSocialWidget& W){W.PageNext->OnClicked.Broadcast();}
    static void Previous(UDominonlineInventoryWidget& W){W.PagePrev->OnClicked.Broadcast();}
    static void Previous(UDominonlineTournamentWidget& W){W.PagePrev->OnClicked.Broadcast();}
    static void Previous(UDominonlineSocialWidget& W){W.PagePrev->OnClicked.Broadcast();}
    static bool Last(UDominonlineInventoryWidget& W){return !W.PageNext->GetIsEnabled();}
    static bool Last(UDominonlineTournamentWidget& W){return !W.PageNext->GetIsEnabled();}
    static bool Last(UDominonlineSocialWidget& W){return !W.PageNext->GetIsEnabled();}
    static bool Hidden(UDominonlineInventoryWidget& W){return W.Pager->GetVisibility()==ESlateVisibility::Collapsed;}
    static bool Hidden(UDominonlineTournamentWidget& W){return W.Pager->GetVisibility()==ESlateVisibility::Collapsed;}
    static bool Hidden(UDominonlineSocialWidget& W){return W.Pager->GetVisibility()==ESlateVisibility::Collapsed;}
    static void Profile(UDominonlineAccountWidget& W){W.HandleProfileMenu();}
    static void Delete(UDominonlineAccountWidget& W){W.HandleDeleteSettings();}
    static void Form(UDominonlineTournamentWidget& W){W.View=TEXT("create");W.Inputs.Empty();W.Choices.Empty();W.Refresh();}
    static FString Draft(UDominonlineTournamentWidget& W){return W.Value(TEXT("name"));}
    static int32 Pages(UDominonlineTournamentWidget& W){return DominoUi::PageCount(W.PageItems,W.bPortraitLayout?8:4);}
    static void FinishPreview(UDominonlineRewardWidget& W){W.PreviewElapsed=2.4f;W.UpdatePreviewAnimation();}
    static void GiftLookup(UDominonlineInventoryWidget& W){W.SearchText=TEXT("recipient_qa");if(W.UsernameEdit)W.UsernameEdit->SetText(FText::AsCultureInvariant(W.SearchText));W.Refresh();}
};

namespace DominoNoScroll
{
class FSession final:public IDominonlineSessionStore
{
public:
    bool Load(FString&)override{return false;}
    bool Save(const FString&)override{return true;}
    bool Clear()override{return true;}
};
class FGiftStore final:public IDominonlineGiftIntentStore
{
public:
    bool Load(const FString&,FDominonlineGiftIntent& Out,bool& Exists)override{Out={};Exists=false;return true;}
    bool Save(const FDominonlineGiftIntent&)override{return true;}
    bool Clear(const FString&)override{return true;}
};
class FTransport final:public IDominonlineAccountTransport
{
    struct FPending{EDominonlineAccountRequest Kind;FDominonlineHttpCompletion Complete;};
    TArray<FPending> Pending;
public:
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString&,const FString&,const FString&,FDominonlineHttpCompletion Complete)override
    {Pending.Add({Kind,MoveTemp(Complete)});return nullptr;}
    bool Reply(EDominonlineAccountRequest Kind,const FString& Json)
    {
        const int32 Index=Pending.IndexOfByPredicate([&](const auto& P){return P.Kind==Kind;});
        if(Index==INDEX_NONE)return false;
        auto P=MoveTemp(Pending[Index]);Pending.RemoveAt(Index);P.Complete({true,200,Json});return true;
    }
};
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Instance{NewObject<UGameInstance>(GEngine)};
    TSharedRef<FTransport> Http=MakeShared<FTransport>();
    FString User=TEXT("21111111-1111-4111-8111-111111111111");
    UWorld* World=nullptr;
    ADominoPlayerController* Controller=nullptr;
    UDominonlineAccountSubsystem* Account=nullptr;
    UDominonlineInventorySubsystem* Inventory=nullptr;
    UDominonlineTournamentSubsystem* Tournaments=nullptr;
    UDominonlineGiftSubsystem* Gifts=nullptr;
    FFixture()
    {
        Instance->InitializeForMinimalNetRPC(FName(*(TEXT("/Temp/DominoNoScroll_")+FGuid::NewGuid().ToString(EGuidFormats::Digits))));
        World=Instance->GetWorld();Account=Instance->GetSubsystem<UDominonlineAccountSubsystem>();
        Account->InstallTestServices(Http,MakeShared<FSession>());
        Inventory=Instance->GetSubsystem<UDominonlineInventorySubsystem>();
        Tournaments=Instance->GetSubsystem<UDominonlineTournamentSubsystem>();
        Gifts=Instance->GetSubsystem<UDominonlineGiftSubsystem>();Gifts->InstallForTest(Account,Inventory,MakeShared<FGiftStore>());
        auto* Player=NewObject<ULocalPlayer>(GEngine);Instance->AddLocalPlayer(Player,FPlatformUserId::CreateFromInternalId(0));
        Controller=World->SpawnActor<ADominoPlayerController>();Controller->Player=Player;Player->PlayerController=Controller;Controller->SetAsLocalPlayerController();
    }
    void Ready()
    {
        Account->Login(TEXT("noscroll@example.invalid"),TEXT("fixture-password"));
        Http->Reply(EDominonlineAccountRequest::Login,FString::Printf(TEXT("{\"access_token\":\"fixture.token\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*User));
        Http->Reply(EDominonlineAccountRequest::Profile,FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"noscroll_qa\",\"display_name\":\"Əhməd Şükürov\",\"level\":5,\"xp\":425,\"coins\":999999999}]"),*User));
        Http->Reply(EDominonlineAccountRequest::Role,TEXT("\"admin\""));
        Http->Reply(EDominonlineAccountRequest::Progression,TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
        FString Catalog,Owned;
        for(int32 I=0;I<9;++I)
        {
            const FString Id=FString::Printf(TEXT("31111111-1111-4111-8111-%012d"),I+1);
            if(I)Catalog+=TEXT(",");
            Catalog+=FString::Printf(TEXT("{\"id\":\"%s\",\"item_key\":\"name_%d\",\"display_name\":\"Qızılı ad %d\",\"description\":\"Oxunaqlı premium oyunçu adı\",\"category\":\"name_style\",\"rarity\":\"rare\",\"required_level\":1,\"coin_price\":1000,\"real_money_sku\":null,\"is_active\":true,\"is_giftable\":true,\"is_purchasable_with_coins\":true,\"is_real_money\":false,\"is_tournament_exclusive\":false,\"allow_tournament_coin_purchase\":false,\"is_admin_grant_only\":false,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{}}"),*Id,I,I);
            if(I%2==0)
            {
                if(!Owned.IsEmpty())Owned+=TEXT(",");
                Owned+=FString::Printf(TEXT("{\"id\":\"41111111-1111-4111-8111-%012d\",\"user_id\":\"%s\",\"item_id\":\"%s\",\"quantity\":1,\"acquisition_source\":\"default\",\"acquisition_reference\":null,\"acquired_at\":\"2026-11-23T12:00:00Z\",\"expires_at\":null}"),I+1,*User,*Id);
            }
        }
        Http->Reply(EDominonlineAccountRequest::CosmeticsSnapshot,FString::Printf(TEXT("{\"user_id\":\"%s\",\"server_time\":\"2026-11-24T12:00:00Z\",\"profile_level\":5,\"categories\":[{\"category\":\"name_style\"}],\"catalog\":[%s],\"owned\":[%s],\"equipped\":[{\"category\":\"name_style\",\"item_id\":\"31111111-1111-4111-8111-000000000001\"}]}"),*User,*Catalog,*Owned));
        Http->Reply(EDominonlineAccountRequest::GiftHistory,FString::Printf(TEXT("{\"user_id\":\"%s\",\"unread_count\":0,\"gifts\":[]}"),*User));
        Http->Reply(EDominonlineAccountRequest::TournamentList,TEXT("{\"tournaments\":[],\"formats\":[\"single_elimination\"],\"team_modes\":[\"solo_1v1\"],\"refund_policies\":[\"none\"],\"has_more\":false}"));
        auto& List=const_cast<TArray<FDominonlineTournament>&>(Tournaments->GetList());List.Reset();
        for(int32 I=0;I<5;++I){auto& T=List.AddDefaulted_GetRef();T.Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);T.Name=TEXT("Bakı Çay Evi Kuboku ")+FString::FromInt(I);T.Status=TEXT("registration_open");T.Format=TEXT("single_elimination");T.TeamMode=TEXT("solo_1v1");T.MinimumLevel=1;T.EntryCost=100;T.MaxParticipants=16;T.ParticipantCount=12;T.RegistrationEnd=TEXT("2026-11-25T12:00:00Z");T.StartAt=TEXT("2026-11-25T13:00:00Z");}
        auto& Details=const_cast<FDominonlineTournamentDetails&>(Tournaments->GetDetails());Details.Tournament=List[0];
        for(int32 I=0;I<40;++I)Details.Tournament.Description+=TEXT("Long tournament rules and description.\n");
        for(int32 I=0;I<5;++I){auto& M=Details.Matches.AddDefaulted_GetRef();M.Id=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);M.Round=I/2+1;M.Number=I+1;M.Status=TEXT("ready");}
        auto& History=const_cast<TArray<FDominonlineGiftHistoryRow>&>(Gifts->GetHistory());
        for(int32 I=0;I<18;++I){auto& G=History.AddDefaulted_GetRef();G.GiftId=FString::FromInt(I);G.ItemName=TEXT("Qızılı ad");G.ItemKey=TEXT("name_0");G.SenderName=TEXT("Rəşad");G.RecipientName=TEXT("Əhməd");G.SenderUsername=TEXT("rashad_92");G.RecipientUsername=TEXT("ahmad_qa");G.bReceived=I<9;G.Message=TEXT("Turnirdə uğurlar! Yeni hədiyyədən zövq alın.");G.CreatedAt=TEXT("2026-11-24T12:00:00Z");G.Cost=1000;G.Status=TEXT("completed");}
    }
    ~FFixture(){Account->Logout();FlushRenderingCommands();Instance->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPagerBoundsTest,"Dominonline.UI.PagerBounds",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoPagerBoundsTest::RunTest(const FString&)
{
    TStrongObjectPtr<UWidgetTree> Tree(NewObject<UWidgetTree>());
    UButton* Prev=nullptr;UButton* Next=nullptr;UTextBlock* Label=nullptr;
    auto* Pager=DominoUi::MakePager(*Tree,TEXT("Bounds"),Prev,Label,Next);Tree->RootWidget=Pager;
    int32 Page=8;DominoUi::UpdatePager(Pager,Prev,Label,Next,Page,9,4);
    TestEqual(TEXT("Shrinking data clamps to last page"),Page,2);
    TestEqual(TEXT("Last page label"),Label->GetText().ToString(),FString(TEXT("3 / 3")));
    TestTrue(TEXT("Last page can go back"),Prev->GetIsEnabled());TestFalse(TEXT("Last page cannot go forward"),Next->GetIsEnabled());
    DominoUi::UpdatePager(Pager,Prev,Label,Next,Page,0,4);
    TestEqual(TEXT("Empty data resets to page one"),Page,0);TestEqual(TEXT("Empty page label"),Label->GetText().ToString(),FString(TEXT("1 / 1")));
    TestEqual(TEXT("Empty pager hidden"),Pager->GetVisibility(),ESlateVisibility::Collapsed);
    TestEqual(TEXT("Previous touch height"),Cast<USizeBox>(Prev->GetParent())->GetHeightOverride(),56.f);
    TestEqual(TEXT("Next touch height"),Cast<USizeBox>(Next->GetParent())->GetHeightOverride(),56.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoNoScrollPagesTest,"Dominonline.UI.NoScrollPages",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoNoScrollPagesTest::RunTest(const FString&)
{
    using namespace DominoNoScroll;
    FFixture Fixture;
    FWidgetRenderer Renderer(true);
    // Keep each Slate tree alive; a discarded TakeWidget() result destructs the widget (NativeDestruct clears its subsystems).
    TArray<TSharedRef<SWidget>> Live;
    // Draw actual Slate layout; ForceLayoutPrepass alone cannot measure scroll extent.
    auto CheckFits=[&](UUserWidget* Widget,FIntPoint Size,const TCHAR* Screen)
    {
        TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size),TF_Bilinear,false));
        const auto Slate=Widget->TakeWidget();
        for(int32 Frame=0;Frame<4;++Frame){Renderer.DrawWidget(Target.Get(),Slate,FVector2D(Size),.1f);FlushRenderingCommands();}
        int32 Scrolls=0;
        Widget->WidgetTree->ForEachWidget([&](UWidget* Child){if(auto* Scroll=Cast<UScrollBox>(Child)){
            ++Scrolls;
            TestTrue(*FString::Printf(TEXT("%s %dx%d scroll extent < 1 (actual %.2f)"),Screen,Size.X,Size.Y,Scroll->GetScrollOffsetOfEnd()),Scroll->GetScrollOffsetOfEnd()<1.f);
            TestEqual(TEXT("Scroll bar is collapsed"),Scroll->GetScrollBarVisibility(),ESlateVisibility::Collapsed);
        }});
        TestTrue(TEXT("Real retained scroll container checked"),Scrolls>0);
    };
    // First exercise login, registration and OTP before the fixture signs in.
    auto* Auth=CreateWidget<UDominonlineAccountWidget>(Fixture.Controller);Live.Add(Auth->TakeWidget());
    for(const FIntPoint Size:{FIntPoint(1280,720),FIntPoint(720,1280)})
    {
        Auth->SetFormForTest(false);CheckFits(Auth,Size,TEXT("Login"));
        Auth->SetFormForTest(true);CheckFits(Auth,Size,TEXT("Register"));
        Auth->ShowOtpForTest();CheckFits(Auth,Size,TEXT("OTP"));
    }
    Auth->SetFormForTest(false);Fixture.Ready();
    if(!TestTrue(TEXT("Real account fixture is ready"),Fixture.Account->IsReady())||!TestEqual(TEXT("Nine real shop items parsed"),Fixture.Inventory->GetSnapshot().Catalog.Num(),9))return false;
    auto* Shop=CreateWidget<UDominonlineInventoryWidget>(Fixture.Controller);Live.Add(Shop->TakeWidget());
    auto* Tournament=CreateWidget<UDominonlineTournamentWidget>(Fixture.Controller);Live.Add(Tournament->TakeWidget());
    Fixture.Http->Reply(EDominonlineAccountRequest::TournamentNotifications,TEXT("{\"notifications\":[],\"unread_count\":0,\"has_more\":false}"));
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(Fixture.Instance.Get()));
    auto& Friends=const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    for(int32 I=0;I<19;++I)Friends.Add({FString::FromInt(I),FString::FromInt(I),TEXT("Əhməd Şükürov ")+FString::FromInt(I),I<12?TEXT("accepted"):TEXT("pending"),I%2?TEXT("incoming"):TEXT("outgoing"),5,true});
    auto* FriendsUI=CreateWidget<UDominonlineSocialWidget>(Fixture.Controller);Live.Add(FriendsUI->TakeWidget());FriendsUI->Configure(Social.Get());
    auto CheckPages=[&](auto* Widget,FIntPoint Size,int32 Pages,const TCHAR* Screen)
    {
        for(int32 Page=1;Page<=Pages;++Page){CheckFits(Widget,Size,Screen);TestEqual(TEXT("Page label is correct"),FDominoNoScrollAccessor::Page(*Widget),FString::Printf(TEXT("%d / %d"),Page,Pages));if(Page<Pages)FDominoNoScrollAccessor::Next(*Widget);}
        TestTrue(TEXT("Next is disabled on last page"),FDominoNoScrollAccessor::Last(*Widget));
        if(Pages>1){FDominoNoScrollAccessor::Previous(*Widget);TestEqual(TEXT("Previous goes back one page"),FDominoNoScrollAccessor::Page(*Widget),FString::Printf(TEXT("%d / %d"),Pages-1,Pages));}
    };
    for(const FIntPoint Size:{FIntPoint(1280,720),FIntPoint(720,1280)})
    {
        const bool Portrait=Size.Y>Size.X;
        FDominoNoScrollAccessor::Resize(*Shop,Size);Shop->ViewForTest(0);
        TestEqual(TEXT("Section heading plus one fixed page of shop cards is mounted"),Shop->CardCountForTest(),Portrait?5:4);
        CheckPages(Shop,Size,3,TEXT("Shop"));
        Shop->ViewForTest(1);CheckPages(Shop,Size,2,TEXT("Owned items"));
        Shop->ViewForTest(3);CheckPages(Shop,Size,3,TEXT("Received gifts"));
        Shop->ViewForTest(2);CheckPages(Shop,Size,3,TEXT("Sent gifts"));
        Shop->ViewForTest(0);Shop->FilterForTest(TEXT("drink"));CheckFits(Shop,Size,TEXT("Empty category"));TestTrue(TEXT("Single page pager is hidden"),FDominoNoScrollAccessor::Hidden(*Shop));Shop->FilterForTest(TEXT("name_style"));
        Shop->BeginBuy(TEXT("name_1"));TestEqual(TEXT("Purchase confirmation opened"),Shop->ModalForTest(),1);CheckFits(Shop,Size,TEXT("Purchase confirmation"));Shop->CancelForTest();
        auto& Recipients=const_cast<TArray<FDominonlineGiftRecipient>&>(Fixture.Gifts->GetRecipients());Recipients.Reset();Recipients.Add({TEXT("51111111-1111-4111-8111-111111111111"),TEXT("recipient_qa"),TEXT("Rəşad Şükürov"),3});
        Shop->BeginGift(TEXT("name_1"));FDominoNoScrollAccessor::GiftLookup(*Shop);TestEqual(TEXT("Gift recipient page opened"),Shop->ModalForTest(),2);CheckFits(Shop,Size,TEXT("Gift recipient"));
        Shop->SelectForTest();TestEqual(TEXT("Gift confirmation opened"),Shop->ModalForTest(),3);CheckFits(Shop,Size,TEXT("Gift confirmation"));Shop->CancelForTest();
        FDominoNoScrollAccessor::Resize(*Tournament,Size);Tournament->Act(TEXT("filter"),TEXT("registration_open"));CheckPages(Tournament,Size,3,TEXT("Tournaments"));
        Tournament->Act(TEXT("filter"),TEXT("completed"));CheckFits(Tournament,Size,TEXT("Empty tournaments"));TestTrue(TEXT("Empty tournament pager hidden"),FDominoNoScrollAccessor::Hidden(*Tournament));
        Tournament->Act(TEXT("bracket"));CheckPages(Tournament,Size,Portrait?3:2,TEXT("Bracket columns"));
        Tournament->Act(TEXT("details_local"));CheckPages(Tournament,Size,FDominoNoScrollAccessor::Pages(*Tournament),TEXT("Long tournament description"));
        FDominoNoScrollAccessor::Form(*Tournament);Tournament->FillForTest(TEXT("name"),TEXT("Retained draft"));CheckPages(Tournament,Size,Portrait?3:5,TEXT("Tournament form"));
        TestEqual(TEXT("Paging preserves draft input"),FDominoNoScrollAccessor::Draft(*Tournament),FString(TEXT("Retained draft")));Tournament->Configure(false);
        FDominoNoScrollAccessor::Resize(*FriendsUI,Size);FriendsUI->Act(TEXT("friends"));CheckPages(FriendsUI,Size,Portrait?3:6,TEXT("Friends"));
        FriendsUI->Act(TEXT("requests"));CheckPages(FriendsUI,Size,Portrait?2:4,TEXT("Requests"));
        FDominoNoScrollAccessor::Profile(*Auth);CheckFits(Auth,Size,TEXT("Profile utility"));Auth->CloseUtilityForTest();
        Auth->OpenPasswordForTest();CheckFits(Auth,Size,TEXT("Password utility"));Auth->CloseUtilityForTest();
        FDominoNoScrollAccessor::Delete(*Auth);CheckFits(Auth,Size,TEXT("Delete utility"));Auth->CloseUtilityForTest();Auth->CloseUtilityForTest();
        auto* Reward=CreateWidget<UDominonlineRewardWidget>(Fixture.Controller);
        Live.Add(Reward->TakeWidget());
        CheckFits(Reward,Size,TEXT("Reward lookup state"));
        for(const auto Kind:{EDominonlineRewardPreviewKind::Victory,EDominonlineRewardPreviewKind::Defeat,EDominonlineRewardPreviewKind::LevelUp}){Reward->PresentPreview(DominonlineRewardPreview::Build(Kind));FDominoNoScrollAccessor::FinishPreview(*Reward);CheckFits(Reward,Size,TEXT("Reward result"));}
        auto* Preview=CreateWidget<UDominonlineRewardPreviewPanel>(Fixture.Controller);Live.Add(Preview->TakeWidget());CheckFits(Preview,Size,TEXT("Reward preview controls"));
    }
    return true;
}
#endif
