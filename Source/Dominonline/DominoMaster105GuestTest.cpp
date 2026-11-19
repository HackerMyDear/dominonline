#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"
#include "DominoGuestFeature.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoMaster105GuestAccessor
{
    static void BuildMenu(UDominoMainMenuWidget* W, UDominonlineAccountSubsystem* A)
    { W->Initialize(); W->AccountSubsystem=A; W->BuildCafeWidgetTree(); W->MainMenuSurface=W->WidgetTree->RootWidget; W->HandleAccountState(A->GetAuthState()); }
    static FString MenuMessage(UDominoMainMenuWidget* W) { return W->PanelBodyText->GetText().ToString(); }
    static bool GuestControlsHidden(UDominoMainMenuWidget* W)
    { return W->StitchFriendsControls->GetVisibility()==ESlateVisibility::Collapsed && W->OnlineControls->GetVisibility()==ESlateVisibility::Collapsed; }
    static void BuildInventory(UDominonlineInventoryWidget* W, UDominonlineAccountSubsystem* A, UDominonlineInventorySubsystem* I)
    { W->Initialize(); W->AccountSession=A; W->Inventory=I; W->Build(); W->Refresh(); }
    static FString InventoryMessage(UDominonlineInventoryWidget* W) { return W->Status->GetText().ToString(); }
    static void ObserveAccount(UDominonlineInventoryWidget* W, UDominonlineAccountSubsystem* A)
    { A->OnAuthStateChanged.AddUniqueDynamic(W,&UDominonlineInventoryWidget::HandleAccountState); }
    static void RetryInventory(UDominonlineInventoryWidget* W) { W->Retry(); }
    static void InventoryActions(UDominonlineInventoryWidget* W)
    { W->Retry(); W->SentView(); W->ReceivedView(); W->BeginBuy(TEXT("name_gold")); W->BeginGift(TEXT("name_gold")); W->FindRecipient(); W->Confirm(); W->ReadGift(TEXT("11111111-1111-4111-8111-111111111111")); }
    static void BuildTournaments(UDominonlineTournamentWidget* W, UDominonlineAccountSubsystem* A, UDominonlineTournamentSubsystem* T, UDominonlineTournamentOperationsSubsystem* O)
    { W->Initialize(); W->AccountSession=A; W->Tournaments=T; W->Operations=O; W->Build(); W->Refresh(); }
    static FString TournamentMessage(UDominonlineTournamentWidget* W) { return W->Status->GetText().ToString(); }
    static void Poll(UDominonlineTournamentWidget* W) { W->NativeTick(FGeometry(),6.f); }
    static void PrimeTransientForms(UDominonlineInventoryWidget* Shop, UDominonlineTournamentWidget* Arena)
    {
        Shop->Modal=3;Shop->SelectedKey=TEXT("name_gold");Shop->SelectedRecipient=TEXT("recipient");
        Shop->Cards->ClearChildren();Shop->UsernameEdit=Shop->WidgetTree->ConstructWidget<UEditableTextBox>();
        Shop->UsernameEdit->SetText(FText::AsCultureInvariant(TEXT("typed recipient")));Shop->Cards->AddChild(Shop->UsernameEdit);
        Arena->View=TEXT("op_create");Arena->Selected=TEXT("selected tournament");Arena->Rows->ClearChildren();
        auto* Input=Arena->WidgetTree->ConstructWidget<UEditableTextBox>();Input->SetText(FText::AsCultureInvariant(TEXT("unsaved team")));
        Arena->Inputs.Add(TEXT("team_name"),Input);Arena->Rows->AddChild(Input);
    }
    static bool TransientFormsPreserved(UDominonlineInventoryWidget* Shop, UDominonlineTournamentWidget* Arena)
    {
        const auto* Input=Arena->Inputs.Find(TEXT("team_name"));
        return Shop->Modal==3&&Shop->SelectedKey==TEXT("name_gold")&&Shop->SelectedRecipient==TEXT("recipient")
            &&Shop->UsernameEdit&&Shop->UsernameEdit->GetText().ToString()==TEXT("typed recipient")
            &&Shop->Cards->GetChildrenCount()==1&&!Shop->Cards->GetIsEnabled()
            &&Arena->View==TEXT("op_create")&&Arena->Selected==TEXT("selected tournament")
            &&Input&&(*Input)->GetText().ToString()==TEXT("unsaved team")&&Arena->Rows->GetChildrenCount()==1&&!Arena->Rows->GetIsEnabled();
    }
};

namespace Master105GuestTest
{
    class FStore final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString& Out) override { Out.Empty(); return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FHttp final : public IDominonlineAccountTransport
    {
    public:
        int32 Requests=0;
        TArray<FDominonlineHttpCompletion> Pending;
        TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest,const FString&,const FString&,const FString&,FDominonlineHttpCompletion Completion) override
        { ++Requests; Pending.Add(MoveTemp(Completion)); return nullptr; }
        void Reply(const FString& Json,int32 Status=200)
        { auto Completion=MoveTemp(Pending[0]);Pending.RemoveAt(0);Completion({true,Status,Json}); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105GuestScreens,
    "Dominonline.Master10_5.Guest.StitchFeaturePromptsAndNoRpc",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoMaster105GuestScreens::RunTest(const FString&)
{
    using namespace Master105GuestTest;
    const FString Language=DominoText::GetLanguage();
    TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(GI.Get()));
    auto Http=MakeShared<FHttp>(); Account->InstallTestServices(Http,MakeShared<FStore>()); Account->SignInAsGuest();
    TestTrue(TEXT("Fixture is an unauthenticated offline Guest"),Account->IsOfflineGuest()&&!Account->HasSession());
    TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory(NewObject<UDominonlineInventorySubsystem>(GI.Get()));
    TStrongObjectPtr<UDominonlineTournamentSubsystem> Tournaments(NewObject<UDominonlineTournamentSubsystem>(GI.Get()));
    TStrongObjectPtr<UDominonlineTournamentOperationsSubsystem> Operations(NewObject<UDominonlineTournamentOperationsSubsystem>(GI.Get()));
    Inventory->InstallAccountForTest(Account.Get()); Tournaments->InstallAccountForTest(Account.Get()); Operations->InstallAccountForTest(Account.Get());
    TStrongObjectPtr<UDominoMainMenuWidget> Menu(NewObject<UDominoMainMenuWidget>(GI.Get()));
    TStrongObjectPtr<UDominonlineInventoryWidget> Shop(NewObject<UDominonlineInventoryWidget>(GI.Get()));
    TStrongObjectPtr<UDominonlineTournamentWidget> Arena(NewObject<UDominonlineTournamentWidget>(GI.Get()));
    FDominoMaster105GuestAccessor::BuildMenu(Menu.Get(),Account.Get());
    FDominoMaster105GuestAccessor::BuildInventory(Shop.Get(),Account.Get(),Inventory.Get());
    FDominoMaster105GuestAccessor::BuildTournaments(Arena.Get(),Account.Get(),Tournaments.Get(),Operations.Get());
    for(const FString& Culture : {FString(TEXT("az")),FString(TEXT("en"))})
    {
        DominoText::SetLanguage(Culture,FString());
        const FString Expected=Culture==TEXT("az")?FString(DominoGuestFeature::Message()):TEXT("Not available in Guest mode");
        for(const TCHAR* Name : {TEXT("Cosmetics"),TEXT("Tournaments")})
        {
            auto* Button=Cast<UButton>(Menu->GetWidgetFromName(Name));
            TestNotNull(FString::Printf(TEXT("Guest route exists: %s"),Name),Button);
            if(!Button)continue;
            TestTrue(TEXT("Guest can tap feature to learn why it is unavailable"),Button->GetIsEnabled());
            Button->OnClicked.Broadcast();
            TestEqual(TEXT("Tap displays the localized Guest information"),FDominoMaster105GuestAccessor::MenuMessage(Menu.Get()),Expected);
            TestTrue(TEXT("Guest information does not expose online actions"),FDominoMaster105GuestAccessor::GuestControlsHidden(Menu.Get()));
        }
        FDominoMaster105GuestAccessor::InventoryActions(Shop.Get());
        TestEqual(TEXT("Direct inventory entry/actions show the Guest prompt"),FDominoMaster105GuestAccessor::InventoryMessage(Shop.Get()),Expected);
        TestEqual(TEXT("Guest purchase and gift actions never open confirmation"),Shop->ModalForTest(),0);
        for(const TCHAR* Action : {TEXT("reload"),TEXT("details"),TEXT("confirm_join"),TEXT("retry"),TEXT("op_notifications"),TEXT("routing"),TEXT("routing_join"),TEXT("admin_confirmed")})
            Arena->Act(Action,TEXT("11111111-1111-4111-8111-111111111111"));
        FDominoMaster105GuestAccessor::Poll(Arena.Get());
        TestEqual(TEXT("Direct tournament entry, mutation, routing and polling show Guest prompt"),FDominoMaster105GuestAccessor::TournamentMessage(Arena.Get()),Expected);
        TestEqual(TEXT("No guest feature issues any account HTTP/RPC request"),Http->Requests,0);
    }
    Account->ExitOfflineGuest();
    FDominoMaster105GuestAccessor::InventoryActions(Shop.Get()); Arena->Act(TEXT("reload"));
    TestEqual(TEXT("Unauthenticated state also rejects account RPC calls"),Http->Requests,0);
    Inventory->Deinitialize(); Tournaments->Deinitialize(); Operations->Deinitialize();
    DominoText::SetLanguage(Language,FString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105SessionRefreshForms,
    "Dominonline.Master10_5.Guest.SessionVerificationPreservesForms",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoMaster105SessionRefreshForms::RunTest(const FString&)
{
    using namespace Master105GuestTest;
    TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(GI.Get()));
    auto Http=MakeShared<FHttp>();Account->InstallTestServices(Http,MakeShared<FStore>());
    Account->Login(TEXT("qa@example.invalid"),TEXT("fixture-password"));
    Http->Reply(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"11111111-1111-4111-8111-111111111111\"}}"));
    TestTrue(TEXT("Existing session is waiting for profile verification"),Account->HasSession()&&!Account->IsReady()&&!Account->IsOfflineGuest());
    TStrongObjectPtr<UDominonlineInventoryWidget> Shop(NewObject<UDominonlineInventoryWidget>(GI.Get()));
    TStrongObjectPtr<UDominonlineTournamentWidget> Arena(NewObject<UDominonlineTournamentWidget>(GI.Get()));
    FDominoMaster105GuestAccessor::BuildInventory(Shop.Get(),Account.Get(),nullptr);
    FDominoMaster105GuestAccessor::BuildTournaments(Arena.Get(),Account.Get(),nullptr,nullptr);
    FDominoMaster105GuestAccessor::PrimeTransientForms(Shop.Get(),Arena.Get());
    const int32 RequestsBeforeActions=Http->Requests;
    FDominoMaster105GuestAccessor::InventoryActions(Shop.Get());Arena->Act(TEXT("confirm_join"));Arena->Act(TEXT("routing"));
    FDominoMaster105GuestAccessor::Poll(Arena.Get());
    TestTrue(TEXT("Revalidation preserves selected items, recipients, views, rows and typed draft fields with account controls disabled"),FDominoMaster105GuestAccessor::TransientFormsPreserved(Shop.Get(),Arena.Get()));
    TestEqual(TEXT("Inventory shows session checking instead of Guest mode"),FDominoMaster105GuestAccessor::InventoryMessage(Shop.Get()),DominoText::String(TEXT("Sorğu yoxlanılır…")));
    TestEqual(TEXT("Tournaments show session checking instead of Guest mode"),FDominoMaster105GuestAccessor::TournamentMessage(Arena.Get()),DominoText::String(TEXT("Məlumatlar yoxlanılır…")));
    TestEqual(TEXT("Blocked feature actions do not issue additional RPC calls during revalidation"),Http->Requests,RequestsBeforeActions);
    FDominoMaster105GuestAccessor::ObserveAccount(Shop.Get(),Account.Get());
    Http->Reply(TEXT("{}"),500);
    TestEqual(TEXT("Shop displays the account error after profile verification fails"),FDominoMaster105GuestAccessor::InventoryMessage(Shop.Get()),DominoText::String(Account->GetUserMessage()));
    TestTrue(TEXT("Account failure preserves the draft form"),FDominoMaster105GuestAccessor::TransientFormsPreserved(Shop.Get(),Arena.Get()));
    const int32 RequestsBeforeRetry=Http->Requests;
    FDominoMaster105GuestAccessor::RetryInventory(Shop.Get());
    TestEqual(TEXT("Shop retry restarts account verification"),Http->Requests,RequestsBeforeRetry+1);
    TestEqual(TEXT("Shop returns to checking state while retry runs"),FDominoMaster105GuestAccessor::InventoryMessage(Shop.Get()),DominoText::String(TEXT("Sorğu yoxlanılır…")));
    Account->Deinitialize();
    return true;
}

#endif
