#include "DominonlineSocialWidget.h"

#include "DominonlineSocialSubsystem.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SafeZone.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

namespace DominonlineSocialUI
{
    UTextBlock* Label(UWidgetTree* Tree, const FString& Text, int32 Size = 21, bool bPlayerText = false)
    {
        auto* Result = Tree->ConstructWidget<UTextBlock>();
        DominoPresentationStyle::Text(Result, Size);
        Result->SetText(bPlayerText ? FText::AsCultureInvariant(Text) : DominoText::Text(Text));
        Result->SetAutoWrapText(true);
        Result->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Result;
    }

    UDominonlineSocialActionButton* Button(UWidgetTree* Tree, UUserWidget* Owner,
        const TCHAR* LabelText, const TCHAR* Action, const FString& Payload = FString(),
        bool bPrimary = false, FName Name = NAME_None)
    {
        auto* Result = Tree->ConstructWidget<UDominonlineSocialActionButton>(UDominonlineSocialActionButton::StaticClass(), Name);
        Result->Configure(Owner, Action, Payload);
        DominoPresentationStyle::Button(Result, bPrimary);
        auto Style = Result->GetStyle();
        Style.SetNormalPadding(FMargin(20.f, 18.f)).SetPressedPadding(FMargin(20.f, 19.f, 20.f, 17.f));
        Result->SetStyle(Style);
        Result->SetTouchMethod(EButtonTouchMethod::PreciseTap);
        auto* Caption = Label(Tree, LabelText);
        Caption->SetJustification(ETextJustify::Center);
        Caption->SetColorAndOpacity(FSlateColor::UseForeground());
        Result->SetContent(Caption);
        return Result;
    }

    USizeBox* TouchBox(UWidgetTree* Tree, UWidget* Content, float MinWidth = 0.f)
    {
        auto* Result = Tree->ConstructWidget<USizeBox>();
        Result->SetMinDesiredHeight(68.f);
        if (MinWidth > 0.f) Result->SetMinDesiredWidth(MinWidth);
        Result->SetContent(Content);
        return Result;
    }

    void ActionSlot(UHorizontalBox* Row, UWidget* Widget, bool bFill = false)
    {
        auto* Slot = Row->AddChildToHorizontalBox(Widget);
        Slot->SetPadding(FMargin(6.f, 0.f));
        Slot->SetVerticalAlignment(VAlign_Center);
        if (bFill) Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
}

void UDominonlineSocialActionButton::Configure(UUserWidget* InOwner, const FString& InAction, const FString& InPayload)
{
    ActionOwner = InOwner;
    Action = InAction;
    Payload = InPayload;
    OnClicked.AddUniqueDynamic(this, &UDominonlineSocialActionButton::Click);
}

void UDominonlineSocialActionButton::Click()
{
    if (auto* Sheet = Cast<UDominonlineSocialWidget>(ActionOwner)) Sheet->Act(Action, Payload);
    else if (auto* Invite = Cast<UDominonlineSocialInviteWidget>(ActionOwner)) Invite->Act(Action, Payload);
}

void UDominonlineSocialWidget::Configure(UDominonlineSocialSubsystem* InSocial)
{
    if (Social) Social->OnChanged.RemoveDynamic(this, &UDominonlineSocialWidget::Refresh);
    Social = InSocial;
    if (Social) Social->OnChanged.AddUniqueDynamic(this, &UDominonlineSocialWidget::Refresh);
    Refresh();
}

TSharedRef<SWidget> UDominonlineSocialWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominonlineSocialWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (FSlateApplication::IsInitialized()) PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
    MenuLayerGuard.Acquire(this);
    if (!Social && GetGameInstance()) Configure(GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>());
    else Configure(Social);
    SetKeyboardFocus();
    if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}

void UDominonlineSocialWidget::NativeDestruct()
{
    if (Social) Social->OnChanged.RemoveDynamic(this, &UDominonlineSocialWidget::Refresh);
    MenuLayerGuard.Release();
    if (FSlateApplication::IsInitialized())
        if (auto Focus = PreviousFocus.Pin()) FSlateApplication::Get().SetKeyboardFocus(Focus, EFocusCause::SetDirectly);
    PreviousFocus.Reset();
    Super::NativeDestruct();
}

void UDominonlineSocialWidget::Build()
{
    using namespace DominonlineSocialUI;
    SetIsFocusable(true);
    auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
    WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Visible);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(DominoPresentationStyle::MenuTint);
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    ShadeSlot->SetOffsets(FMargin(0.f));

    LayoutPanel = WidgetTree->ConstructWidget<UBorder>();
    DominoPresentationStyle::GlassPanel(LayoutPanel);
    LayoutPanel->SetPadding(FMargin(24.f));
    auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
    PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    PanelSlot->SetOffsets(FMargin(24.f));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    LayoutPanel->SetContent(Content);

    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
    auto* Heading = Label(WidgetTree, TEXT("Friends"), 32);
    DominoPresentationStyle::BrandText(Heading, 32);
    auto* HeadingSlot = Header->AddChildToHorizontalBox(Heading);
    HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    HeadingSlot->SetVerticalAlignment(VAlign_Center);
    auto* Back = Button(WidgetTree, this, TEXT("Back"), TEXT("back"), FString(), false, TEXT("SocialBack"));
    Header->AddChildToHorizontalBox(TouchBox(WidgetTree, Back, 112.f));

    // The form lives in the scroll area so the software keyboard and a short
    // landscape viewport never make a request control unreachable.
    Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SocialScroll"));
    DominoPresentationStyle::ScrollContent(Scroll);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
    Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(Body);
    Body->AddChildToVerticalBox(Label(WidgetTree, TEXT("Add a friend by exact display name"), 22))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
    NameInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SocialDisplayName"));
    DominoPresentationStyle::Input(NameInput);
    auto InputStyle = NameInput->GetWidgetStyle();
    InputStyle.SetFont(Label(WidgetTree, FString(), 22)->GetFont());
    NameInput->SetWidgetStyle(InputStyle);
    NameInput->SetHintText(DominoText::Text(TEXT("Exact display name")));
    NameInput->SetClearKeyboardFocusOnCommit(false);
    NameInput->OnTextChanged.AddUniqueDynamic(this, &UDominonlineSocialWidget::NameChanged);
    NameInput->OnTextCommitted.AddUniqueDynamic(this, &UDominonlineSocialWidget::NameCommitted);
    Body->AddChildToVerticalBox(TouchBox(WidgetTree, NameInput))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
    AddButton = Button(WidgetTree, this, TEXT("Send friend request"), TEXT("add"), FString(), true, TEXT("SocialAdd"));
    Body->AddChildToVerticalBox(TouchBox(WidgetTree, AddButton))->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));

    auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    Body->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
    FriendsTab = Button(WidgetTree, this, TEXT("Friends"), TEXT("friends"), FString(), true, TEXT("SocialFriendsTab"));
    RequestsTab = Button(WidgetTree, this, TEXT("Requests"), TEXT("requests"), FString(), false, TEXT("SocialRequestsTab"));
    ActionSlot(Tabs, TouchBox(WidgetTree, FriendsTab), true);
    ActionSlot(Tabs, TouchBox(WidgetTree, RequestsTab), true);
    Status = Label(WidgetTree, FString(), 20);
    Body->AddChildToVerticalBox(Status)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SocialRows"));
    Body->AddChildToVerticalBox(Rows);
    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
    Refresh();
}

void UDominonlineSocialWidget::Refresh()
{
    using namespace DominonlineSocialUI;
    if (!Rows) return;
    const float Offset = Scroll ? Scroll->GetScrollOffset() : 0.f;
    Rows->ClearChildren();
    const bool bBusy = Social && Social->IsBusy();
    bLastCanInvite = Social && Social->CanInvite();
    DominoPresentationStyle::Button(FriendsTab, !bRequests);
    DominoPresentationStyle::Button(RequestsTab, bRequests);
    NameChanged(NameInput->GetText());
    Status->SetText(Social ? DominoText::Text(Social->GetMessage()) : FText::GetEmpty());
    Status->SetVisibility(Status->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    int32 Count = 0;
    if (Social) for (const auto& Friend : Social->GetFriends())
    {
        const bool bAccepted = Friend.Status == TEXT("accepted");
        if (bRequests == bAccepted) continue;
        ++Count;
        auto* Card = WidgetTree->ConstructWidget<UBorder>();
        DominoPresentationStyle::GlassPanel(Card, true);
        Card->SetPadding(FMargin(16.f));
        Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->SetContent(Stack);
        auto* Main = WidgetTree->ConstructWidget<UHorizontalBox>();
        Stack->AddChildToVerticalBox(Main);
        auto* DotBox = WidgetTree->ConstructWidget<USizeBox>();
        DotBox->SetWidthOverride(14.f);
        DotBox->SetHeightOverride(14.f);
        auto* Dot = WidgetTree->ConstructWidget<UBorder>();
        const FLinearColor DotColor = Friend.bOnline ? DominoPresentationStyle::Color(TEXT("7DDEA6")) : DominoPresentationStyle::Color(TEXT("819087"));
        Dot->SetBrush(FSlateRoundedBoxBrush(DotColor, 7.f));
        Dot->SetBrushColor(FLinearColor::White);
        Dot->SetToolTipText(DominoText::Text(Friend.bOnline ? TEXT("Online") : TEXT("Offline")));
        DotBox->SetContent(Dot);
        auto* DotSlot = Main->AddChildToHorizontalBox(DotBox);
        DotSlot->SetVerticalAlignment(VAlign_Center);
        DotSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
        auto* Identity = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* IdentitySlot = Main->AddChildToHorizontalBox(Identity);
        IdentitySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        IdentitySlot->SetVerticalAlignment(VAlign_Center);
        Identity->AddChildToVerticalBox(Label(WidgetTree, Friend.DisplayName, 24, true));
        auto* Detail = Label(WidgetTree, FString(), 19);
        Detail->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("Level %d"), FMath::Max(1, Friend.Level)) + TEXT("  ·  ") +
            DominoText::String(bAccepted ? (Friend.bOnline ? TEXT("Online") : TEXT("Offline")) :
                (Friend.Direction == TEXT("incoming") ? TEXT("Incoming request") : TEXT("Request sent")))));
        Detail->SetColorAndOpacity(DominoPresentationStyle::Color(TEXT("BFD2C5")));
        Identity->AddChildToVerticalBox(Detail)->SetPadding(FMargin(0.f, 4.f, 8.f, 0.f));
        auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
        if (bPortrait) Stack->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
        else Main->AddChildToHorizontalBox(Actions)->SetVerticalAlignment(VAlign_Center);
        if (bAccepted)
        {
            auto* Invite = Button(WidgetTree, this, TEXT("Invite"), TEXT("invite"), Friend.FriendId, true);
            Invite->SetIsEnabled(bLastCanInvite && !bBusy);
            if (!bLastCanInvite) Invite->SetToolTipText(DominoText::Text(TEXT("Host a friend room to invite friends")));
            ActionSlot(Actions, TouchBox(WidgetTree, Invite, 112.f), bPortrait);
            auto* Remove = Button(WidgetTree, this, TEXT("Remove"), TEXT("remove"), Friend.Id);
            Remove->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Remove, 112.f), bPortrait);
        }
        else if (Friend.Direction == TEXT("incoming"))
        {
            auto* Accept = Button(WidgetTree, this, TEXT("Accept"), TEXT("accept"), Friend.Id, true);
            auto* Decline = Button(WidgetTree, this, TEXT("Decline"), TEXT("decline"), Friend.Id);
            Accept->SetIsEnabled(!bBusy);
            Decline->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Accept, 112.f), bPortrait);
            ActionSlot(Actions, TouchBox(WidgetTree, Decline, 112.f), bPortrait);
        }
        else
        {
            auto* Cancel = Button(WidgetTree, this, TEXT("Cancel request"), TEXT("remove"), Friend.Id);
            Cancel->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Cancel, 156.f), bPortrait);
        }
    }
    if (!Count) Rows->AddChildToVerticalBox(Label(WidgetTree,
        bBusy ? TEXT("Loading friends...") : (bRequests ? TEXT("No pending friend requests") : TEXT("Your friends will appear here")), 22))->SetPadding(FMargin(8.f, 20.f));
    if (Scroll) Scroll->SetScrollOffset(Offset);
}

void UDominonlineSocialWidget::NameChanged(const FText& Text)
{
    if (AddButton) AddButton->SetIsEnabled(Social && !Social->IsBusy() && !Text.ToString().TrimStartAndEnd().IsEmpty());
}

void UDominonlineSocialWidget::NameCommitted(const FText&, ETextCommit::Type Commit)
{
    if (Commit == ETextCommit::OnEnter) Act(TEXT("add"));
}

void UDominonlineSocialWidget::Act(const FString& Action, const FString& Payload)
{
    if (Action == TEXT("back")) { Close(); return; }
    if (Action == TEXT("friends") || Action == TEXT("requests"))
    {
        bRequests = Action == TEXT("requests");
        if (Scroll) Scroll->SetScrollOffset(0.f);
        Refresh();
        return;
    }
    if (!Social || Social->IsBusy()) return;
    if (Action == TEXT("add") && NameInput && !NameInput->GetText().ToString().TrimStartAndEnd().IsEmpty())
        Social->AddFriend(NameInput->GetText().ToString());
    else if (Action == TEXT("invite") && Social->CanInvite()) Social->InviteFriend(Payload);
    else if (Action == TEXT("remove")) Social->RemoveFriend(Payload);
    else if (Action == TEXT("accept")) Social->RespondFriend(Payload, true);
    else if (Action == TEXT("decline")) Social->RespondFriend(Payload, false);
}

void UDominonlineSocialWidget::Close()
{
    if (Social) Social->HideFriends();
    else RemoveFromParent();
}

FReply UDominonlineSocialWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
    {
        Close();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominonlineSocialWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const FVector2D Size = Geometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
    if (bLastCanInvite != bool(Social && Social->CanInvite())) Refresh();
}

void UDominonlineSocialWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || LastViewport == Viewport) return;
    LastViewport = Viewport;
    const bool bNewPortrait = Viewport.Y > Viewport.X;
    const bool bChanged = bPortrait != bNewPortrait;
    bPortrait = bNewPortrait;
    DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f);
    DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
    LayoutPanel->SetPadding(FMargin(bPortrait ? 20.f : 24.f));
    if (bChanged) Refresh();
}

void UDominonlineSocialInviteWidget::Configure(UDominonlineSocialSubsystem* InSocial)
{
    if (Social) Social->OnChanged.RemoveDynamic(this, &UDominonlineSocialInviteWidget::Refresh);
    Social = InSocial;
    if (Social) Social->OnChanged.AddUniqueDynamic(this, &UDominonlineSocialInviteWidget::Refresh);
    Refresh();
}

TSharedRef<SWidget> UDominonlineSocialInviteWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominonlineSocialInviteWidget::Build()
{
    using namespace DominonlineSocialUI;
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = Root;
    auto* Safe = WidgetTree->ConstructWidget<USafeZone>();
    Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* SafeSlot = Root->AddChildToCanvas(Safe);
    SafeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    SafeSlot->SetOffsets(FMargin(16.f, 16.f, 16.f, 0.f));
    auto* Top = WidgetTree->ConstructWidget<UVerticalBox>();
    Top->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Safe->SetContent(Top);
    Banner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SocialInviteBanner"));
    DominoPresentationStyle::GlassPanel(Banner);
    Banner->SetPadding(FMargin(18.f, 12.f));
    Top->AddChildToVerticalBox(Banner);
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    Banner->SetContent(Row);
    Caption = Label(WidgetTree, FString(), 22);
    auto* CaptionSlot = Row->AddChildToHorizontalBox(Caption);
    CaptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CaptionSlot->SetVerticalAlignment(VAlign_Center);
    CaptionSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
    JoinButton = Button(WidgetTree, this, TEXT("Join"), TEXT("join"), FString(), true, TEXT("SocialInviteJoin"));
    Row->AddChildToHorizontalBox(TouchBox(WidgetTree, JoinButton, 112.f))->SetVerticalAlignment(VAlign_Center);
    Refresh();
}

void UDominonlineSocialInviteWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (!Social && GetGameInstance()) Configure(GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>());
    else Configure(Social);
}

void UDominonlineSocialInviteWidget::NativeDestruct()
{
    if (Social) Social->OnChanged.RemoveDynamic(this, &UDominonlineSocialInviteWidget::Refresh);
    Super::NativeDestruct();
}

void UDominonlineSocialInviteWidget::Refresh()
{
    if (!Banner) return;
    CurrentInvite.Empty();
    const auto* Invite = Social ? Social->GetInvites().FindByPredicate([](const auto& Item) { return Item.Expires > FDateTime::UtcNow(); }) : nullptr;
    Banner->SetVisibility(Invite ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!Invite) return;
    CurrentInvite = Invite->Id;
    Caption->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("%s invites you to the table"), *Invite->FromDisplayName)));
    JoinButton->SetIsEnabled(!Social->IsBusy());
}

void UDominonlineSocialInviteWidget::Act(const FString& Action, const FString&)
{
    if (Action != TEXT("join") || !Social || Social->IsBusy()) return;
    Refresh(); // Never accept a banner that expired between the last tick and tap.
    if (!CurrentInvite.IsEmpty()) Social->AcceptInvite(CurrentInvite);
}

void UDominonlineSocialInviteWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    ExpirySeconds += DeltaSeconds;
    if (ExpirySeconds >= 1.f) { ExpirySeconds = 0.f; Refresh(); }
}
