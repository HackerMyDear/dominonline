#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineSocialWidget.h"
#include "DominonlineSocialSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "InputCoreTypes.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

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
    static FString Payload(UDominonlineSocialActionButton& Button) { return Button.Payload; }
    static FReply Key(UDominonlineSocialWidget& Widget, const FKey& Key)
    {
        return Widget.NativeOnPreviewKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
    }
};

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
    TestEqual(TEXT("Invite carries the friend user id"), FDominoSocialWidgetTestAccessor::Payload(*Invite), FString(TEXT("friend-user-id")));
    Widget->Act(TEXT("requests"));
    TestEqual(TEXT("Requests tab includes incoming and outgoing requests"), FDominoSocialWidgetTestAccessor::Rows(*Widget)->GetChildrenCount(), 2);
    TestNull(TEXT("Pending requests have no invite action"), FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("invite")));
    auto* Accept = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("accept"));
    auto* Decline = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("decline"));
    auto* Cancel = FDominoSocialWidgetTestAccessor::Action(*Widget, TEXT("remove"));
    if (!TestNotNull(TEXT("Incoming request has Accept"), Accept) ||
        !TestNotNull(TEXT("Incoming request has Decline"), Decline) ||
        !TestNotNull(TEXT("Outgoing request has Cancel"), Cancel)) return false;
    TestEqual(TEXT("Accept addresses the pending friendship"), FDominoSocialWidgetTestAccessor::Payload(*Accept), FString(TEXT("incoming-id")));
    TestEqual(TEXT("Decline addresses the pending friendship"), FDominoSocialWidgetTestAccessor::Payload(*Decline), FString(TEXT("incoming-id")));
    TestEqual(TEXT("Cancel addresses the outgoing friendship"), FDominoSocialWidgetTestAccessor::Payload(*Cancel), FString(TEXT("outgoing-id")));
    return true;
}
#endif
