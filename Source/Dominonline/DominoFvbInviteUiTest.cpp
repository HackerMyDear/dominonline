#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoMainMenuWidget.h"
#include "DominonlineSocialTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoFvbInviteUiTestAccessor
{
    static void Build(UDominoMainMenuWidget& Menu)
    {
        Menu.WidgetTree = NewObject<UWidgetTree>(&Menu);
        auto* Root = Menu.WidgetTree->ConstructWidget<UVerticalBox>();
        Menu.WidgetTree->RootWidget = Root;
        Menu.BuildFriendsVsBotsControls(Root);
    }
    // Mock only the account availability/snapshot boundary. Build and update
    // the real controls; no account login, timers, HTTP or transport is started.
    static void Present(UDominoMainMenuWidget& Menu, bool bSignedIn, const TArray<FDominonlineSocialFriend>& Friends)
    {
        Menu.UpdateFriendsVsBotsControls(bSignedIn, Friends);
    }
    static UVerticalBox* Rows(UDominoMainMenuWidget& Menu) { return Menu.FriendsVsBotsRows; }
    static UVerticalBox* Codes(UDominoMainMenuWidget& Menu) { return Menu.FriendsVsBotsCodeControls; }
    static UVerticalBox* Empty(UDominoMainMenuWidget& Menu) { return Menu.FriendsVsBotsEmpty; }
    static UDominoFriendRoomButton* Play(UDominoMainMenuWidget& Menu, int32 Index)
    {
        auto* Row = Cast<UHorizontalBox>(Rows(Menu)->GetChildAt(Index));
        auto* Target = Row ? Cast<USizeBox>(Row->GetChildAt(Row->GetChildrenCount() - 1)) : nullptr;
        return Target ? Cast<UDominoFriendRoomButton>(Target->GetContent()) : nullptr;
    }
    static void Toggle(UDominoMainMenuWidget& Menu) { Menu.HandleToggleFriendsVsBotsCode(); }
    static void Connecting(UDominoMainMenuWidget& Menu, bool bValue) { Menu.bFriendsVsBotsConnecting = bValue; }
    static FString FriendId(UDominoFriendRoomButton& Button) { return Button.RoomCode; }
};

// Catches pending requests leaking into play, sorting after truncation, wrong
// invite user IDs, expanded code fallback and repeated taps while connecting.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFvbInviteSignedInUi,
    "Dominonline.Social.FriendsVsBots.SignedInUi",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoFvbInviteSignedInUi::RunTest(const FString&)
{
    TStrongObjectPtr<UDominoMainMenuWidget> Menu(NewObject<UDominoMainMenuWidget>());
    FDominoFvbInviteUiTestAccessor::Build(*Menu);
    TArray<FDominonlineSocialFriend> Friends;
    Friends.Add({TEXT("pending"), TEXT("pending-user"), TEXT("Pending"), TEXT("pending"), TEXT("incoming"), 2, true});
    for (int32 Index = 0; Index < 7; ++Index)
        Friends.Add({FString::Printf(TEXT("row-%d"), Index), FString::Printf(TEXT("user-%d"), Index),
            FString::Printf(TEXT("Friend %d"), Index), TEXT("accepted"), TEXT("outgoing"), 3, false});
    Friends.Add({TEXT("online-row"), TEXT("online-user"), TEXT("Online Friend"), TEXT("accepted"), TEXT("outgoing"), 7, true});
    FDominoFvbInviteUiTestAccessor::Present(*Menu, true, Friends);
    auto* Rows = FDominoFvbInviteUiTestAccessor::Rows(*Menu);
    int32 FriendRows = 0;
    for (int32 Index = 0; Index < Rows->GetChildrenCount(); ++Index) FriendRows += Cast<UHorizontalBox>(Rows->GetChildAt(Index)) ? 1 : 0;
    TestEqual(TEXT("Compact list has at most six accepted friends"), FriendRows, 6);
    TestEqual(TEXT("Friends beyond six get a hint row"), Rows->GetChildrenCount(), 7);
    auto* Play = FDominoFvbInviteUiTestAccessor::Play(*Menu, 0);
    if (!TestNotNull(TEXT("Signed-in friend has a play action"), Play)) return false;
    TestEqual(TEXT("Online friend sorts ahead of the six-row cutoff and uses user id"),
        FDominoFvbInviteUiTestAccessor::FriendId(*Play), FString(TEXT("online-user")));
    TestTrue(TEXT("Play starts enabled"), Play->GetIsEnabled());
    TestEqual(TEXT("Signed-in players do not see the guest sign-in hint"),
        Menu->GetWidgetFromName(TEXT("FriendsVsBotsGuestHint"))->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("A populated list hides the empty state"),
        FDominoFvbInviteUiTestAccessor::Empty(*Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Signed-in code fallback starts collapsed"), FDominoFvbInviteUiTestAccessor::Codes(*Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    FDominoFvbInviteUiTestAccessor::Toggle(*Menu);
    TestEqual(TEXT("Code toggle reveals fallback"), FDominoFvbInviteUiTestAccessor::Codes(*Menu)->GetVisibility(), ESlateVisibility::Visible);
    FDominoFvbInviteUiTestAccessor::Toggle(*Menu);
    TestEqual(TEXT("Code toggle collapses fallback again"), FDominoFvbInviteUiTestAccessor::Codes(*Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    FDominoFvbInviteUiTestAccessor::Connecting(*Menu, true);
    FDominoFvbInviteUiTestAccessor::Present(*Menu, true, Friends);
    for (int32 Index = 0; Index < 6; ++Index)
    {
        auto* DisabledPlay = FDominoFvbInviteUiTestAccessor::Play(*Menu, Index);
        if (!TestNotNull(TEXT("Friend action survives refresh"), DisabledPlay)) return false;
        TestFalse(TEXT("Friend play is disabled during connection"), DisabledPlay->GetIsEnabled());
    }
    TestFalse(TEXT("Create room is disabled during connection"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsCreate"))->GetIsEnabled());
    TestFalse(TEXT("Code join is disabled during connection"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsJoin"))->GetIsEnabled());
    FDominoFvbInviteUiTestAccessor::Connecting(*Menu, false);
    FDominoFvbInviteUiTestAccessor::Present(*Menu, true, {});
    TestNotNull(TEXT("Empty friend list offers the friends sheet"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsAddFriends")));
    TestEqual(TEXT("An empty accepted list shows its add-friend action"),
        FDominoFvbInviteUiTestAccessor::Empty(*Menu)->GetVisibility(), ESlateVisibility::Visible);
    TestTrue(TEXT("Connection failure or cancellation allows creating again"),
        Menu->GetWidgetFromName(TEXT("FriendsVsBotsCreate"))->GetIsEnabled());
    return true;
}

// Catches guests losing their only join path or retaining account-only rows.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFvbInviteGuestUi,
    "Dominonline.Social.FriendsVsBots.GuestUi",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoFvbInviteGuestUi::RunTest(const FString&)
{
    TStrongObjectPtr<UDominoMainMenuWidget> Menu(NewObject<UDominoMainMenuWidget>());
    FDominoFvbInviteUiTestAccessor::Build(*Menu);
    FDominoFvbInviteUiTestAccessor::Present(*Menu, false, {});
    TestEqual(TEXT("Guest code section is visible"), FDominoFvbInviteUiTestAccessor::Codes(*Menu)->GetVisibility(), ESlateVisibility::Visible);
    TestNotNull(TEXT("Guest has an editable invitation code"), Cast<UEditableTextBox>(Menu->GetWidgetFromName(TEXT("FriendsVsBotsCode"))));
    TestNotNull(TEXT("Guest can join by invitation"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsJoin")));
    TestEqual(TEXT("Guest has no friends rows"), FDominoFvbInviteUiTestAccessor::Rows(*Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Guest needs no code expansion toggle"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsCodeToggle"))->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Guest sees account hint"), Menu->GetWidgetFromName(TEXT("FriendsVsBotsGuestHint"))->GetVisibility(), ESlateVisibility::Visible);
    return true;
}
#endif
