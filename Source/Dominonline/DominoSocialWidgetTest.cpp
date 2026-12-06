#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineSocialWidget.h"
#include "DominonlineSocialSubsystem.h"
#include "DominoText.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/PanelWidget.h"
#include "InputCoreTypes.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#endif

struct FDominoSocialWidgetTestAccessor
{
    static void Build(UDominonlineSocialWidget& Widget)
    {
        if (!Widget.WidgetTree) Widget.WidgetTree = NewObject<UWidgetTree>(&Widget);
        Widget.Build();
    }
    static void Resize(UDominonlineSocialWidget& Widget, FIntPoint Size) { Widget.UpdateResponsiveLayout(Size); }
    static USizeBox* Design(UDominonlineSocialWidget& Widget) { return Widget.DesignSize; }
    static UScrollBox* Scroll(UDominonlineSocialWidget& Widget) { return Widget.Scroll; }
    static UEditableTextBox* Input(UDominonlineSocialWidget& Widget) { return Widget.NameInput; }
    static UVerticalBox* Rows(UDominonlineSocialWidget& Widget) { return Widget.Rows; }
    static void FirstPage(UDominonlineSocialWidget& Widget) { Widget.PageIndex = 0; Widget.Refresh(); }
    static void NextPage(UDominonlineSocialWidget& Widget) { Widget.NextPage(); }
    static bool HasNextPage(UDominonlineSocialWidget& Widget) { return Widget.PageNext->GetIsEnabled(); }
    static UDominonlineSocialActionButton* Action(UDominonlineSocialWidget& Widget, const FString& Action)
    {
        UDominonlineSocialActionButton* Result = nullptr;
        Widget.WidgetTree->ForEachWidget([&](UWidget* Child)
        {
            if (auto* Button = Cast<UDominonlineSocialActionButton>(Child))
                if (Button->Action == Action) Result = Button;
        });
        return Result;
    }
    static TArray<UDominonlineSocialActionButton*> Actions(UDominonlineSocialWidget& Widget, const FString& Action)
    {
        TArray<UDominonlineSocialActionButton*> Results;
        Widget.WidgetTree->ForEachWidget([&](UWidget* Child)
        {
            if (auto* Button = Cast<UDominonlineSocialActionButton>(Child))
                if (Button->Action == Action) Results.Add(Button);
        });
        return Results;
    }
    static UBorder* SafetyOverlay(UDominonlineSocialWidget& Widget) { return Widget.SafetyOverlay; }
    static FString Payload(UDominonlineSocialActionButton& Button) { return Button.Payload; }
    static FReply Key(UDominonlineSocialWidget& Widget, const FKey& Key)
    {
        return Widget.NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetRivalry,
    "Dominonline.Social.Widget.FriendRivalry",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialWidgetRivalry::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    const FString Id = TEXT("22222222-2222-4222-8222-222222222222");
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    for (int32 I = 0; I < 5; ++I)
        Friends.Add({FString::FromInt(I), I == 0 ? Id : FString::FromInt(I), TEXT("Dost"), TEXT("accepted"), TEXT("accepted"), 5, true});
    auto& Rivalries = const_cast<TMap<FString, FDominonlineFriendRivalry>&>(Social->GetFriendRivalries());
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget);
    Widget->Configure(Social.Get());
    auto CountScore = [&](const FString& Expected)
    {
        int32 Count = 0;
        TFunction<void(UWidget*)> Visit = [&](UWidget* W)
        {
            if (const auto* Text = Cast<UTextBlock>(W))
                if (Text->GetText().ToString() == Expected) ++Count;
            if (const auto* Panel = Cast<UPanelWidget>(W))
                for (int32 I = 0; I < Panel->GetChildrenCount(); ++I) Visit(Panel->GetChildAt(I));
        };
        Visit(FDominoSocialWidgetTestAccessor::Rows(*Widget)); return Count;
    };
    const FString Opponent = DominoText::Format(TEXT("You %d – %d"), 5, 3);
    const FString Together = Opponent + DominoText::Format(TEXT(" · Together %d/%d"), 4, 6);
    TestEqual(TEXT("no ledger shown without data"), CountScore(Opponent), 0);
    Rivalries.Add(Id, {5, 3, 6, 4});
    Widget->Configure(Social.Get());
    TestEqual(TEXT("accepted friend shows opponent and partner counts"), CountScore(Together), 1);
    TestEqual(TEXT("landscape keeps two rows per page"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 2);
    FDominoSocialWidgetTestAccessor::Resize(*Widget, FIntPoint(720, 1280));
    TestEqual(TEXT("portrait keeps four rows per page"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 4);
    TestEqual(TEXT("rotation retains ledger"), CountScore(Together), 1);
    Rivalries.FindChecked(Id).TogetherGames = Rivalries.FindChecked(Id).TogetherWins = 0;
    Widget->Configure(Social.Get());
    TestEqual(TEXT("opponent-only history omits partner suffix"), CountScore(Opponent), 1);
    Friends[0].Status = TEXT("pending"); Friends[0].Direction = TEXT("incoming");
    Widget->Act(TEXT("requests"));
    TestEqual(TEXT("pending requests never display ledger"), CountScore(Opponent), 0);
    Friends[0].Status = TEXT("accepted"); Friends[0].Direction = TEXT("accepted");
    Rivalries.Reset(); Widget->Act(TEXT("friends"));
    TestEqual(TEXT("cleared history removes ledger"), CountScore(Opponent), 0);
    TestEqual(TEXT("scroll rail stays hidden"), FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetBringFriend,
    "Dominonline.Social.Widget.BringFriend",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialWidgetBringFriend::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(Instance.Get()));
    const FString Id = TEXT("22222222-2222-4222-8222-222222222222");
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    Friends.Add({Id, Id, TEXT("Dost"), TEXT("accepted"), TEXT("accepted"), 5, true});
    auto& Rewards = const_cast<TMap<FString, FDominonlineBringFriendReward>&>(Social->GetBringFriendRewards());
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget); Widget->Configure(Social.Get());
    auto CountText = [&](const FString& Expected)
    {
        int32 Count = 0;
        Widget->WidgetTree->ForEachWidget([&](UWidget* Child)
        { if (const auto* Text = Cast<UTextBlock>(Child)) if (Text->GetText().ToString() == Expected) ++Count; });
        return Count;
    };
    Rewards.Add(Id, {1, 3, false, false}); Widget->Configure(Social.Get());
    TestEqual(TEXT("progress hint shown"), CountText(DominoText::Format(TEXT("Together %d/3 games — for a gift"), 1)), 1);
    TestEqual(TEXT("in-progress reward has no claim action"), FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("bring_friend_claim")).Num(), 0);
    Rewards.FindChecked(Id) = {3, 3, true, false}; Widget->Configure(Social.Get());
    auto* Claim = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("bring_friend_claim"));
    if (!TestNotNull(TEXT("eligible friend has claim action"), Claim)) return false;
    TestEqual(TEXT("claim binds friend identity"), FDominoSocialWidgetTestAccessor::Payload(*Claim), Id);
    TestEqual(TEXT("claim displays localized reward"), CountText(DominoText::String(TEXT("Claim gift (100)"))), 1);
    FDominoSocialWidgetTestAccessor::Resize(*Widget, FIntPoint(720, 1280));
    TestEqual(TEXT("rotation retains one claim action"), FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("bring_friend_claim")).Num(), 1);
    Rewards.FindChecked(Id) = {3, 3, false, true}; Widget->Configure(Social.Get());
    TestEqual(TEXT("claimed reward hides action"), FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("bring_friend_claim")).Num(), 0);
    Rewards.FindChecked(Id) = {3, 3, true, false}; Friends[0].Status = TEXT("pending"); Friends[0].Direction = TEXT("incoming");
    Widget->Act(TEXT("requests"));
    TestEqual(TEXT("pending friendship has no claim action"), FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("bring_friend_claim")).Num(), 0);
    TestEqual(TEXT("scroll rail stays hidden"), FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
    return true;
}

#if WITH_EDITOR && !UE_BUILD_SHIPPING
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetBringFriendFits,
    "Dominonline.Social.Widget.BringFriendFits",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialWidgetBringFriendFits::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(Instance.Get()));
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    auto& Rewards = const_cast<TMap<FString, FDominonlineBringFriendReward>&>(Social->GetBringFriendRewards());
    auto& Rivalries = const_cast<TMap<FString, FDominonlineFriendRivalry>&>(Social->GetFriendRivalries());
    for (int32 I = 0; I < 8; ++I)
    {
        const FString Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
        Friends.Add({Id, Id, TEXT("Əhməd Şükürov"), TEXT("accepted"), TEXT("accepted"), 5, true, 48213907});
        Rewards.Add(Id, {3, 3, true, false}); Rivalries.Add(Id, {5, 3, 6, 4});
    }
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget); Widget->Configure(Social.Get());
    const auto Slate = Widget->TakeWidget();
    FWidgetRenderer Renderer(true);
    for (const bool bClaimable : {true, false})
    {
        for (auto& Reward : Rewards) Reward.Value = {bClaimable ? 3 : 1, 3, bClaimable, false};
        Widget->Configure(Social.Get());
        for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)})
        {
            FDominoSocialWidgetTestAccessor::Resize(*Widget, Size);
            TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
            FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
            const int32 PerPage = Size.Y > Size.X ? 3 : 1;
            int32 VisibleFriends = 0;
            for (int32 Page = 0; Page < FMath::DivideAndRoundUp(Friends.Num(), PerPage); ++Page)
            {
                for (int32 Frame = 0; Frame < 4; ++Frame)
                { Renderer.DrawWidget(Target.Get(), Slate, FVector2D(Size), .1f); FlushRenderingCommands(); }
                const int32 ExpectedRows = FMath::Min(PerPage, Friends.Num() - VisibleFriends);
                TestEqual(TEXT("reward page keeps readable row count"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), ExpectedRows);
                const auto Claims = FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("bring_friend_claim"));
                TestEqual(TEXT("each claimable row has its claim action"), Claims.Num(), bClaimable ? ExpectedRows : 0);
                const auto Invites = FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("invite"));
                TestEqual(TEXT("every displayed friend retains its invite action"), Invites.Num(), ExpectedRows);
                for (int32 Row = 0; Row < Invites.Num() && VisibleFriends + Row < Friends.Num(); ++Row)
                    TestEqual(TEXT("pagination retains friend order without skips"), Invites[Row]->GetPayload(), Friends[VisibleFriends + Row].FriendId);
                VisibleFriends += ExpectedRows;
                TestTrue(*FString::Printf(TEXT("Reward page %d %dx%d claimable=%d has no scroll extent (%.2f)"), Page, Size.X, Size.Y, bClaimable,
                    FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollOffsetOfEnd()),
                    FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollOffsetOfEnd() < 1.f);
                TestEqual(TEXT("next page available until all friends are shown"), FDominoSocialWidgetTestAccessor::HasNextPage(*Widget), VisibleFriends < Friends.Num());
                FDominoSocialWidgetTestAccessor::NextPage(*Widget);
            }
        }
    }
    for (auto& Reward : Rewards) Reward.Value.bClaimed = true;
    Widget->Configure(Social.Get());
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)})
    {
        FDominoSocialWidgetTestAccessor::Resize(*Widget, Size);
        FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
        TestEqual(TEXT("claimed rewards restore ordinary page capacity"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), Size.Y > Size.X ? 4 : 2);
    }
    FlushRenderingCommands();
    return true;
}
#endif

// Catches a rotated sheet keeping landscape geometry, losing a typed exact
// display name, or moving the only close control into the scrollable body.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetResponsive,
    "Dominonline.Social.Widget.ResponsiveAndInput",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoSocialWidgetResponsive::RunTest(const FString&)
{
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget);
    TestNotNull(TEXT("Friends retains its compatibility scroll container"), FDominoSocialWidgetTestAccessor::Scroll(*Widget));
    TestEqual(TEXT("Paged friends hide the scroll rail"), FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
    auto* Back = Widget->GetWidgetFromName(TEXT("SocialBack"));
    auto* Input = FDominoSocialWidgetTestAccessor::Input(*Widget);
    if (!TestNotNull(TEXT("Sheet exposes a fixed Back action"), Back) ||
        !TestNotNull(TEXT("Exact-display-name input exists"), Input)) return false;
    Input->SetText(FText::AsCultureInvariant(TEXT("Exact Name 42")));

    FDominoSocialWidgetTestAccessor::Resize(*Widget, FIntPoint(720, 1280));
    TestTrue(TEXT("Portrait has taller design space"),
        FDominoSocialWidgetTestAccessor::Design(*Widget)->GetHeightOverride() > FDominoSocialWidgetTestAccessor::Design(*Widget)->GetWidthOverride());
    Widget->Act(TEXT("requests"));
    FDominoSocialWidgetTestAccessor::Resize(*Widget, FIntPoint(1280, 720));
    TestTrue(TEXT("Landscape has wider design space"),
        FDominoSocialWidgetTestAccessor::Design(*Widget)->GetWidthOverride() > FDominoSocialWidgetTestAccessor::Design(*Widget)->GetHeightOverride());
    TestEqual(TEXT("Rotation and tab changes retain the exact name"), Input->GetText().ToString(), FString(TEXT("Exact Name 42")));
    TestNotNull(TEXT("Switching tabs keeps a visible body or empty state"), FDominoSocialWidgetTestAccessor::Rows(*Widget));
    for (UWidget* Parent = Back; Parent; Parent = Parent->GetParent())
        TestFalse(TEXT("Back remains outside the scrolling body"), Parent == FDominoSocialWidgetTestAccessor::Scroll(*Widget));
    return true;
}

// Catches Android Back escaping to gameplay or Escape leaving the sheet open.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetBack,
    "Dominonline.Social.Widget.BackKeys",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoSocialWidgetBack::RunTest(const FString&)
{
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget);
    TestTrue(TEXT("Escape is consumed by the friends sheet"), FDominoSocialWidgetTestAccessor::Key(*Widget, EKeys::Escape).IsEventHandled());
    TestTrue(TEXT("Android Back is consumed by the friends sheet"), FDominoSocialWidgetTestAccessor::Key(*Widget, EKeys::Android_Back).IsEventHandled());
    TestFalse(TEXT("An ordinary key is not treated as Back"), FDominoSocialWidgetTestAccessor::Key(*Widget, EKeys::A).IsEventHandled());
    return true;
}

// Catches mixing pending requests into the friends tab, sending the friendship
// row id in the user-id invite field, and enabling invites while not hosting.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetRows,
    "Dominonline.Social.Widget.RowActions",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoSocialWidgetRows::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    // The subsystem is deliberately uninitialized: seed its owned read-only
    // presentation snapshot without starting timers, HTTP, or account activity.
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    Friends.Add({TEXT("friendship-id"), TEXT("friend-user-id"), TEXT("Known Friend"), TEXT("accepted"), TEXT("outgoing"), 7, true});
    Friends.Add({TEXT("incoming-id"), TEXT("incoming-user-id"), TEXT("Incoming Player"), TEXT("pending"), TEXT("incoming"), 2, false});
    Friends.Add({TEXT("outgoing-id"), TEXT("outgoing-user-id"), TEXT("Outgoing Player"), TEXT("pending"), TEXT("outgoing"), 3, false});
    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget);
    Widget->Configure(Social.Get());
    TestEqual(TEXT("Friends tab contains only accepted friendships"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 1);
    auto* Invite = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("invite"));
    if (!TestNotNull(TEXT("Accepted friend has an invite action"), Invite)) return false;
    TestFalse(TEXT("Invite is disabled without a hosted friend room"), Invite->GetIsEnabled());
    TestEqual(TEXT("Disabled invite explains how to enable it"), Invite->GetToolTipText().ToString(),
        DominoText::String(TEXT("Open a room first to invite")));
    TestEqual(TEXT("Invite carries the friend user id"), FDominoSocialWidgetTestAccessor::Payload(*Invite), FString(TEXT("friend-user-id")));
    auto* FriendMore = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("more"));
    if (!TestNotNull(TEXT("Accepted friend has a compact safety action"), FriendMore)) return false;
    TestEqual(TEXT("Friend safety action carries the friend user id"), FDominoSocialWidgetTestAccessor::Payload(*FriendMore), FString(TEXT("friend-user-id")));
    Widget->Act(TEXT("requests"));
    TestEqual(TEXT("Requests tab includes incoming and outgoing requests"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 2);
    TestNull(TEXT("Pending requests have no invite action"), FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("invite")));
    auto* Accept = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("accept"));
    auto* Decline = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("decline"));
    auto* Cancel = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("remove"));
    auto RequestMoreButtons = FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("more"));
    if (!TestNotNull(TEXT("Incoming request has Accept"), Accept) ||
        !TestNotNull(TEXT("Incoming request has Decline"), Decline) ||
        !TestNotNull(TEXT("Outgoing request has Cancel"), Cancel)) return false;
    TestEqual(TEXT("Only incoming requests get the compact safety action"), RequestMoreButtons.Num(), 1);
    if (RequestMoreButtons.Num() == 1)
        TestEqual(TEXT("Incoming safety action carries sender user id"), FDominoSocialWidgetTestAccessor::Payload(*RequestMoreButtons[0]), FString(TEXT("incoming-user-id")));
    TestEqual(TEXT("Accept addresses the pending friendship"), FDominoSocialWidgetTestAccessor::Payload(*Accept), FString(TEXT("incoming-id")));
    TestEqual(TEXT("Decline addresses the pending friendship"), FDominoSocialWidgetTestAccessor::Payload(*Decline), FString(TEXT("incoming-id")));
    TestEqual(TEXT("Cancel addresses the outgoing friendship"), FDominoSocialWidgetTestAccessor::Payload(*Cancel), FString(TEXT("outgoing-id")));
    return true;
}

// Verifies the Blocked tab, unblock action, compact safety overlay, 5-reason report picker, and Back dismissal.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetSafety,
    "Dominonline.Social.Widget.BlockReportAndBlockedTab",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoSocialWidgetSafety::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    Friends.Add({TEXT("f1"), TEXT("11111111-1111-4111-8111-111111111111"), TEXT("Known Friend"), TEXT("accepted"), TEXT("accepted"), 5, true, 48213907});
    auto& Blocked = const_cast<TArray<FDominonlineBlockedPlayer>&>(Social->GetBlockedPlayers());
    Blocked.Add({TEXT("22222222-2222-4222-8222-222222222222"), TEXT("Blocked Player"), 87654321});

    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget);
    Widget->Configure(Social.Get());

    TestNotNull(TEXT("Blocked tab exists"), Widget->GetWidgetFromName(TEXT("SocialBlockedTab")));
    auto* Overlay = FDominoSocialWidgetTestAccessor::SafetyOverlay(*Widget);
    if (!TestNotNull(TEXT("Safety overlay exists"), Overlay)) return false;
    TestEqual(TEXT("Safety overlay starts collapsed"), Overlay->GetVisibility(), ESlateVisibility::Collapsed);

    // Open safety actions for a friend -> Block + Report choices appear.
    Widget->Act(TEXT("more"), TEXT("11111111-1111-4111-8111-111111111111"));
    TestEqual(TEXT("More opens the safety overlay"), Overlay->GetVisibility(), ESlateVisibility::Visible);
    auto* BlockBtn = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("confirm_block"));
    auto* ReportBtn = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("open_report"));
    if (!TestNotNull(TEXT("Safety overlay offers Block"), BlockBtn) ||
        !TestNotNull(TEXT("Safety overlay offers Report"), ReportBtn)) return false;
    TestEqual(TEXT("Block button targets the selected user"), FDominoSocialWidgetTestAccessor::Payload(*BlockBtn), FString(TEXT("11111111-1111-4111-8111-111111111111")));

    // Proceed to report reason step -> all 5 reasons rendered without free text.
    Widget->Act(TEXT("open_report"), TEXT("11111111-1111-4111-8111-111111111111"));
    const auto ReasonButtons = FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("report_reason"));
    TestEqual(TEXT("Report flow offers all five reasons"), ReasonButtons.Num(), 5);
    TSet<FString> Reasons;
    for (auto* Button : ReasonButtons) Reasons.Add(FDominoSocialWidgetTestAccessor::Payload(*Button));
    for (const TCHAR* Expected : {TEXT("abuse"), TEXT("cheating"), TEXT("name"), TEXT("spam"), TEXT("other")})
        TestTrue(*FString::Printf(TEXT("Report flow includes reason %s"), Expected), Reasons.Contains(Expected));

    // Escape closes the safety overlay rather than leaving it stuck open.
    TestTrue(TEXT("Escape closes the safety overlay"), FDominoSocialWidgetTestAccessor::Key(*Widget, EKeys::Escape).IsEventHandled());
    TestEqual(TEXT("Safety overlay collapsed after Escape"), Overlay->GetVisibility(), ESlateVisibility::Collapsed);

    // Blocked tab renders blocked players with an Unblock action.
    Widget->Act(TEXT("blocked"));
    TestEqual(TEXT("Blocked tab shows blocked player row"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 1);
    auto* UnblockBtn = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("unblock"));
    if (!TestNotNull(TEXT("Blocked row has an Unblock action"), UnblockBtn)) return false;
    TestEqual(TEXT("Unblock addresses the blocked user id"), FDominoSocialWidgetTestAccessor::Payload(*UnblockBtn), FString(TEXT("22222222-2222-4222-8222-222222222222")));
    return true;
}

// Catches FvB invitations being presented as an ordinary table invitation,
// changing existing banner/action names, or leaving an expired invite visible.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialFvbInviteBanner,
    "Dominonline.Social.Widget.FriendsVsBotsInviteBanner",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoSocialFvbInviteBanner::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    auto& Invites = const_cast<TArray<FDominonlineSocialInvite>&>(Social->GetInvites());
    FDominonlineSocialInvite Invite;
    Invite.Id = TEXT("invite-id");
    Invite.FromUser = TEXT("friend-user-id");
    Invite.FromDisplayName = TEXT("Dost Əli");
    Invite.MatchId = TEXT("0123456789abcdef0123456789abcdef");
    Invite.bFriendsVsBots = true;
    Invite.Expires = FDateTime::UtcNow() + FTimespan::FromMinutes(5);
    Invites.Add(Invite);
    TStrongObjectPtr<UDominonlineSocialInviteWidget> Widget(NewObject<UDominonlineSocialInviteWidget>());
    Widget->Initialize();
    Widget->Configure(Social.Get());
    const TSharedRef<SWidget> SlateWidget = Widget->TakeWidget();
    auto* Banner = Cast<UBorder>(Widget->GetWidgetFromName(TEXT("SocialInviteBanner")));
    auto* Join = Cast<UButton>(Widget->GetWidgetFromName(TEXT("SocialInviteJoin")));
    if (!TestNotNull(TEXT("Invite banner keeps its compatibility name"), Banner) ||
        !TestNotNull(TEXT("Invite join keeps its compatibility name"), Join)) return false;
    auto* Row = Cast<UHorizontalBox>(Banner->GetContent());
    auto* Caption = Row ? Cast<UTextBlock>(Row->GetChildAt(0)) : nullptr;
    if (!TestNotNull(TEXT("Invite banner has a caption"), Caption)) return false;
    TestEqual(TEXT("FvB invitation is visible"), Banner->GetVisibility(), ESlateVisibility::Visible);
    // No main menu in this fixture: the FvB invite is shown but cannot be taken from here.
    TestFalse(TEXT("FvB invitation outside the main menu cannot be joined"), Join->GetIsEnabled());
    TestTrue(TEXT("FvB caption identifies inviter and cooperative bots mode"), Caption->GetText().ToString().StartsWith(
        DominoText::Format(TEXT("%s invites you to play vs bots"), TEXT("Dost Əli"))));
    TestTrue(TEXT("FvB caption explains why Join is disabled"), Caption->GetText().ToString().Contains(
        DominoText::String(TEXT("Leave this room first to accept."))));
    Invites[0].bFriendsVsBots = false;
    Social->OnChanged.Broadcast();
    TestTrue(TEXT("Ordinary invite retains inviter"), Caption->GetText().ToString().Contains(TEXT("Dost Əli")));
    TestEqual(TEXT("Ordinary invite keeps its original mode caption"), Caption->GetText().ToString(),
        DominoText::Format(TEXT("%s invites you to the table"), TEXT("Dost Əli")));
    TestTrue(TEXT("Ordinary invite offers one-tap join"), Join->GetIsEnabled());
    // Clock skew: wall-clock Expires in the past, but monotonic deadline still live -> stays visible.
    Invites[0].Expires = FDateTime::UtcNow() - FTimespan::FromHours(1);
    Invites[0].ExpiresAtMonotonic = FPlatformTime::Seconds() + 120.0;
    Social->OnChanged.Broadcast();
    TestEqual(TEXT("Clock-skewed invite stays visible while monotonic deadline is live"), Banner->GetVisibility(), ESlateVisibility::Visible);
    Invites[0].ExpiresAtMonotonic = FPlatformTime::Seconds() - 1.0;
    Social->OnChanged.Broadcast();
    TestEqual(TEXT("Invite hides once monotonic deadline elapses"), Banner->GetVisibility(), ESlateVisibility::Collapsed);
    Invites[0].ExpiresAtMonotonic = 0.0;
    Invites[0].Expires = FDateTime::UtcNow() - FTimespan::FromSeconds(1);
    Social->OnChanged.Broadcast();
    TestEqual(TEXT("Legacy expired invite is hidden"), Banner->GetVisibility(), ESlateVisibility::Collapsed);
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
// "Bizim stol" and the weekly newspaper: worst-case cards fit both orientations without scrolling.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialWidgetTablesAndNewspaper,
    "Dominonline.Social.Widget.TablesAndNewspaper",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialWidgetTablesAndNewspaper::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(Instance.Get()));
    auto& Friends = const_cast<TArray<FDominonlineSocialFriend>&>(Social->GetFriends());
    TArray<FString> Ids;
    for (int32 I = 0; I < 6; ++I)
    {
        Ids.Add(FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower());
        Friends.Add({Ids.Last(), Ids.Last(), FString::Printf(TEXT("Əhməd Şükürov Məmmədoğlu %d"), I), TEXT("accepted"), TEXT("accepted"), 5, true, 48213907});
    }
    TArray<FDominonlineFriendTable> Tables;
    for (int32 T = 0; T < 3; ++T)
    {
        FDominonlineFriendTable Table; Table.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower();
        Table.Name = TEXT("Şüvəlan Çayçıları Ocağı"); Table.bOwner = T == 0; Table.Matches = 1234; Table.LastPlayedMs = 1796400000000;
        Table.Members.Add({TEXT("me"), TEXT("Rəşad Qəhrəmanlı"), T == 0, true, 600, 1234});
        for (int32 M = 0; M < (T == 2 ? 3 : 1); ++M)
            Table.Members.Add({Ids[M], Friends[M].DisplayName, false, false, 500 - M, 1200});
        Tables.Add(Table);
    }
    Social->SetTablesForTest(Tables);
    const FString Me = TEXT("11111111-1111-4111-8111-111111111111"), Friend = TEXT("22222222-2222-4222-8222-222222222222");
    TArray<FDominonlineNewsItem> News;
    for (const TCHAR* Kind : {TEXT("master_of_week"), TEXT("best_pair"), TEXT("revenge"), TEXT("streak"), TEXT("my_rivalry"), TEXT("most_active")})
        News.Add({Kind, Friend, TEXT("Əhməd Şükürov Məmmədoğlu"), Me, TEXT("Rəşad Qəhrəmanlı Bəşiroğlu"), 1234, 999});
    Social->SetNewspaperForTest(News);

    TStrongObjectPtr<UDominonlineSocialWidget> Widget(NewObject<UDominonlineSocialWidget>());
    FDominoSocialWidgetTestAccessor::Build(*Widget); Widget->Configure(Social.Get());
    const auto Slate = Widget->TakeWidget();
    FWidgetRenderer Renderer(true);
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)})
    {
        FDominoSocialWidgetTestAccessor::Resize(*Widget, Size);
        TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
        auto Fits = [&](const TCHAR* What)
        {
            for (int32 Frame = 0; Frame < 4; ++Frame) { Renderer.DrawWidget(Target.Get(), Slate, FVector2D(Size), .1f); FlushRenderingCommands(); }
            TestTrue(*FString::Printf(TEXT("%s %dx%d fits (%.2f)"), What, Size.X, Size.Y, FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollOffsetOfEnd()),
                FDominoSocialWidgetTestAccessor::Scroll(*Widget)->GetScrollOffsetOfEnd() < 1.f);
        };
        Widget->Act(TEXT("tables"));
        Social->SetTablesForTest(Tables); FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
        Fits(TEXT("Tables page 1"));
        TestNull(TEXT("no new table at the three-table limit"), FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("create_table")));
        Social->SetTablesForTest({Tables[0], Tables[1]}); FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
        TestNotNull(TEXT("open-a-table field shown below the limit"), FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("create_table")));
        Fits(TEXT("Tables with the open-a-table row"));
        Social->SetTablesForTest(Tables); FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
        TestNotNull(TEXT("call action"), FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("call_table")));
        auto SeatFor = [&](const FString& TableId) -> FString
        {
            for (auto* Button : FDominoSocialWidgetTestAccessor::Actions(*Widget, TEXT("seat")))
                if (FDominoSocialWidgetTestAccessor::Payload(*Button).StartsWith(TableId + TEXT("|"))) return FDominoSocialWidgetTestAccessor::Payload(*Button);
            return FString();
        };
        TestTrue(TEXT("seat offers a friend not at the table"), SeatFor(Tables[0].Id).EndsWith(Ids[1]));
        Widget->Act(TEXT("seat_next"), Tables[0].Id);
        TestTrue(TEXT("› offers the next friend"), SeatFor(Tables[0].Id).EndsWith(Ids[2]));
        Widget->Act(TEXT("seat_next"), Tables[0].Id); Widget->Act(TEXT("seat_next"), Tables[0].Id);
        Widget->Act(TEXT("seat_next"), Tables[0].Id); Widget->Act(TEXT("seat_next"), Tables[0].Id);
        TestTrue(TEXT("› wraps around"), SeatFor(Tables[0].Id).EndsWith(Ids[1]));
        TestTrue(TEXT("a full table offers no seat"), Size.Y > Size.X ? SeatFor(Tables[2].Id).IsEmpty() : true);
        Widget->Act(TEXT("leave_table"), Tables[0].Id);
        TestTrue(TEXT("first tap only asks"), Social->GetTables().Num() == 3);
        Fits(TEXT("Tables leave confirm"));
        while (FDominoSocialWidgetTestAccessor::HasNextPage(*Widget)) { FDominoSocialWidgetTestAccessor::NextPage(*Widget); Fits(TEXT("Tables next page")); }
        Widget->Act(TEXT("newspaper"));
        Social->SetNewspaperForTest(News); FDominoSocialWidgetTestAccessor::FirstPage(*Widget);
        Fits(TEXT("Newspaper page 1"));
        while (FDominoSocialWidgetTestAccessor::HasNextPage(*Widget)) { FDominoSocialWidgetTestAccessor::NextPage(*Widget); Fits(TEXT("Newspaper next page")); }
        Widget->Act(TEXT("friends"));
    }
    FlushRenderingCommands();
    return true;
}
#endif
