#include "DominonlineSocialWidget.h"

#include "DominonlineSocialSubsystem.h"
#include "DominoPresentationStyle.h"
#include "DominoUiKit.h"
#include "DominoGlass.h"
#include "DominoUiMotion.h"
#include "Components/ScrollBoxSlot.h"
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
        DominoUi::StyleButton(Result,bPrimary?DominoUi::EButtonKind::Primary:DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(Result);
        auto Style = Result->GetStyle();
        Style.SetNormalPadding(FMargin(12.f, 16.f)).SetPressedPadding(FMargin(12.f, 16.f));
        Result->SetStyle(Style);
        Result->SetTouchMethod(EButtonTouchMethod::PreciseTap);
        auto* Caption = Label(Tree, LabelText, 18);
        Caption->SetJustification(ETextJustify::Center);
        Caption->SetColorAndOpacity(FSlateColor::UseForeground());
        Result->SetContent(Caption);
        return Result;
    }

    USizeBox* TouchBox(UWidgetTree* Tree, UWidget* Content, float MinWidth = 0.f)
    {
        auto* Result = Tree->ConstructWidget<USizeBox>();
        Result->SetMinDesiredHeight(56.f);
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

    LayoutPanel = DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong);
    DominoUiMotion::EnterPanel(LayoutPanel);
    LayoutPanel->SetPadding(FMargin(24.f));
    auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
    PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    PanelSlot->SetOffsets(FMargin(24.f));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    LayoutPanel->SetContent(Content);

    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
    auto* Back = Button(WidgetTree, this, TEXT("Back"), TEXT("back"), FString(), false, TEXT("SocialBack"));
    auto* Arrow=WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();Arrow->Configure(EDominoPresentationGlyph::Back,28.f,DominoPresentationStyle::TextMain);Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);Back->SetContent(Arrow);Back->SetToolTipText(DominoText::Text(TEXT("Back")));
    Header->AddChildToHorizontalBox(TouchBox(WidgetTree,Back,68.f));
    Header->AddChildToHorizontalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Dostlar")),false,false))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    // The form lives in the scroll area so the software keyboard and a short
    // landscape viewport never make a request control unreachable.
    Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SocialScroll"));
    DominoPresentationStyle::ScrollContent(Scroll);Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);Scroll->SetAllowOverscroll(false);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
    Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
    Cast<UScrollBoxSlot>(Scroll->AddChild(Body))->SetPadding(FMargin(8));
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
    auto* SearchRow=WidgetTree->ConstructWidget<UHorizontalBox>();Body->AddChildToVerticalBox(SearchRow)->SetPadding(FMargin(0,0,0,8));
    SearchRow->AddChildToHorizontalBox(TouchBox(WidgetTree,NameInput))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    AddButton = Button(WidgetTree, this, TEXT("Send friend request"), TEXT("add"), FString(), true, TEXT("SocialAdd"));
    SearchRow->AddChildToHorizontalBox(TouchBox(WidgetTree,AddButton))->SetPadding(FMargin(8,0,0,0));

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
    UButton* Prev=nullptr;UButton* Next=nullptr;UTextBlock* PageText=nullptr;
    Pager=DominoUi::MakePager(*WidgetTree,TEXT("Social"),Prev,PageText,Next);PagePrev=Prev;PageNext=Next;PageLabel=PageText;
    Prev->OnClicked.AddDynamic(this,&UDominonlineSocialWidget::PreviousPage);Next->OnClicked.AddDynamic(this,&UDominonlineSocialWidget::NextPage);
    Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);
    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
    Refresh();
}

void UDominonlineSocialWidget::Refresh()
{
    using namespace DominonlineSocialUI;
    if (!Rows) return;
    PageItems=0;if(Social)for(const auto& Friend:Social->GetFriends())if(bRequests!=(Friend.Status==TEXT("accepted")))++PageItems;
    const int32 PerPage=bPortrait?4:2;
    DominoUi::UpdatePager(Pager,PagePrev,PageLabel,PageNext,PageIndex,PageItems,PerPage);
    Rows->ClearChildren();
    const bool bBusy = Social && Social->IsBusy();
    bLastCanInvite = Social && Social->CanInvite();
    DominoUi::StyleTile(FriendsTab, !bRequests);
    DominoUi::StyleTile(RequestsTab, bRequests);
    NameChanged(NameInput->GetText());
    Status->SetText(Social ? DominoText::Text(Social->GetMessage()) : FText::GetEmpty());
    Status->SetVisibility(Status->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    int32 Count = 0;
    if (Social) for (const auto& Friend : Social->GetFriends())
    {
        const bool bAccepted = Friend.Status == TEXT("accepted");
        if (bRequests == bAccepted) continue;
        const int32 ItemIndex=Count++;if(ItemIndex<PageIndex*PerPage||ItemIndex>=(PageIndex+1)*PerPage)continue;
        auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);
        Card->SetPadding(FMargin(8.f));
        Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,0,0,12));
        auto* Stack=WidgetTree->ConstructWidget<UVerticalBox>();Card->SetContent(Stack);
        const FString Detail=DominoText::Format(TEXT("Level %d"),FMath::Max(1,Friend.Level))+TEXT("  ·  ")+DominoText::String(bAccepted?(Friend.bOnline?TEXT("Online"):TEXT("Offline")):(Friend.Direction==TEXT("incoming")?TEXT("Incoming request"):TEXT("Request sent")));
        auto Row=DominoUi::MakeListRow(*WidgetTree,EDominoPresentationGlyph::Mature,FText::AsCultureInvariant(Friend.DisplayName),FText::AsCultureInvariant(Detail),false,false);
        // Use the row's content as a passive layout: action buttons stay separate touch targets.
        auto* RowContent=Row.Button->GetContent();RowContent->RemoveFromParent();Stack->AddChildToVerticalBox(RowContent);
        DominoUi::SingleLine(Row.Title);
        DominoUi::SingleLine(Row.Detail);
        DominoPresentationStyle::Text(Row.Title,20);DominoPresentationStyle::Text(Row.Detail,15);
        Row.Detail->SetColorAndOpacity(DominoPresentationStyle::TextDim);
        auto* Actions=Row.Trailing;
        if(bPortrait){Actions->RemoveFromParent();Stack->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,12,0,0));}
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
    if(Count>0&&AnimatedTab!=int32(bRequests)){DominoUiMotion::Stagger(Rows->GetAllChildren());AnimatedTab=int32(bRequests);}
    if (Scroll) Scroll->SetScrollOffset(0.f);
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
        PageIndex=0;bRequests = Action == TEXT("requests");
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
    if (bChanged) {PageIndex=0;Refresh();}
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
    Banner = DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Raised,TEXT("SocialInviteBanner"));
    Cast<UDominoGlassBorder>(Banner)->SetAccentRim(DominoPresentationStyle::Mint);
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
    if(AnimatedInvite!=CurrentInvite){DominoUiMotion::EnterPanel(Banner);AnimatedInvite=CurrentInvite;}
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

void UDominonlineSocialWidget::PreviousPage(){PageIndex=FMath::Max(0,PageIndex-1);Refresh();}
void UDominonlineSocialWidget::NextPage(){PageIndex=FMath::Min(DominoUi::PageCount(PageItems,bPortrait?4:2)-1,PageIndex+1);Refresh();}
