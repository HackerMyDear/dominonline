#include "DominonlineSocialWidget.h"

#include "DominonlineSocialSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformTime.h"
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
        bool bPrimary = false, FName Name = NAME_None, bool bDanger = false)
    {
        auto* Result = Tree->ConstructWidget<UDominonlineSocialActionButton>(UDominonlineSocialActionButton::StaticClass(), Name);
        Result->Configure(Owner, Action, Payload);
        const auto Kind = bDanger ? DominoUi::EButtonKind::Danger : (bPrimary ? DominoUi::EButtonKind::Primary : DominoUi::EButtonKind::Secondary);
        DominoUi::StyleButton(Result, Kind); DominoUiMotion::AttachPress(Result);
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

    /** "12345678" -> "1234 5678" (easier to read aloud and type). */
    FString GroupedId(int64 Number)
    {
        const FString Digits = FString::Printf(TEXT("%lld"), Number);
        return Digits.Len() == 8 ? Digits.Left(4) + TEXT(" ") + Digits.Right(4) : Digits;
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

int64 UDominonlineSocialWidget::MyPlayerNumber() const
{
    const auto* Instance = GetGameInstance();
    const auto* Account = Instance ? Instance->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
    return Account && Account->IsReady() ? Account->GetProfile().PlayerNumber : 0;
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
    Header->AddChildToHorizontalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Friends")),false,false))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    BringFriendHint = Label(WidgetTree, TEXT("Bring a new friend: after 3 games you both get 100 coins."), 14);
    DominoUi::SingleLine(BringFriendHint);
    BringFriendHint->SetColorAndOpacity(DominoPresentationStyle::TextDim);
    Content->AddChildToVerticalBox(BringFriendHint)->SetPadding(FMargin(8.f, 0.f, 8.f, 6.f));

    // The form lives in the scroll area so the software keyboard and a short
    // landscape viewport never make a request control unreachable.
    Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SocialScroll"));
    DominoPresentationStyle::ScrollContent(Scroll);Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);Scroll->SetAllowOverscroll(false);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
    Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Body = WidgetTree->ConstructWidget<UVerticalBox>();
    Cast<UScrollBoxSlot>(Scroll->AddChild(Body))->SetPadding(FMargin(8));
    // Own player ID first: friends add each other by this number, not by name.
    auto* IdRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SocialMyIdRow"));
    MyIdRow = IdRow;
    // In the header, beside the title: the friends list keeps its full height.
    auto* IdHeaderSlot = Header->AddChildToHorizontalBox(IdRow);
    IdHeaderSlot->SetVerticalAlignment(VAlign_Center);
    IdHeaderSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
    MyIdText = Label(WidgetTree, FString(), 20, true);
    MyIdText->SetAutoWrapText(false);
    MyIdText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    IdRow->AddChildToHorizontalBox(MyIdText)->SetVerticalAlignment(VAlign_Center);
    IdRow->AddChildToHorizontalBox(TouchBox(WidgetTree, Button(WidgetTree, this, TEXT("Copy ID"), TEXT("copyid"),
        FString(), false, TEXT("SocialCopyId")), 190.f))->SetPadding(FMargin(12, 0, 0, 0));
    Body->AddChildToVerticalBox(Label(WidgetTree, TEXT("Add a friend by player ID"), 22))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
    NameInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SocialDisplayName"));
    // Phones open the small number pad instead of the full keyboard.
    NameInput->KeyboardType = EVirtualKeyboardType::Number;
    DominoPresentationStyle::Input(NameInput);
    auto InputStyle = NameInput->GetWidgetStyle();
    InputStyle.SetFont(Label(WidgetTree, FString(), 22)->GetFont());
    NameInput->SetWidgetStyle(InputStyle);
    NameInput->SetHintText(DominoText::Text(TEXT("Friend's player ID")));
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
    BlockedTab = Button(WidgetTree, this, TEXT("Blocked"), TEXT("blocked"), FString(), false, TEXT("SocialBlockedTab"));
    ActionSlot(Tabs, TouchBox(WidgetTree, FriendsTab), true);
    ActionSlot(Tabs, TouchBox(WidgetTree, RequestsTab), true);
    ActionSlot(Tabs, TouchBox(WidgetTree, BlockedTab), true);
    NewspaperTab = Button(WidgetTree, this, TEXT("Newspaper"), TEXT("newspaper"), FString(), false, TEXT("SocialNewspaperTab"));
    ActionSlot(Tabs, TouchBox(WidgetTree, NewspaperTab), true);
    TablesTab = Button(WidgetTree, this, TEXT("Tables"), TEXT("tables"), FString(), false, TEXT("SocialTablesTab"));
    ActionSlot(Tabs, TouchBox(WidgetTree, TablesTab), true);
    TableNameInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SocialTableName"));
    DominoPresentationStyle::Input(TableNameInput);
    TableNameInput->SetWidgetStyle(InputStyle);
    TableNameInput->SetHintText(DominoText::Text(TEXT("Name your table, e.g. Corner table")));
    TableNameInput->SetClearKeyboardFocusOnCommit(false);
    Status = Label(WidgetTree, FString(), 20);
    Body->AddChildToVerticalBox(Status)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SocialRows"));
    Body->AddChildToVerticalBox(Rows);
    UButton* Prev=nullptr;UButton* Next=nullptr;UTextBlock* PageText=nullptr;
    Pager=DominoUi::MakePager(*WidgetTree,TEXT("Social"),Prev,PageText,Next);PagePrev=Prev;PageNext=Next;PageLabel=PageText;
    Prev->OnClicked.AddDynamic(this,&UDominonlineSocialWidget::PreviousPage);Next->OnClicked.AddDynamic(this,&UDominonlineSocialWidget::NextPage);
    Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);

    SafetyOverlay = DominoUi::MakeModalScrim(*WidgetTree, TEXT("SocialSafetyOverlay"));
    SafetyOverlay->SetHorizontalAlignment(HAlign_Center);
    SafetyOverlay->SetVerticalAlignment(VAlign_Center);
    SafetyOverlay->SetPadding(FMargin(24.f));
    SafetyOverlay->SetVisibility(ESlateVisibility::Collapsed);
    auto* SafetyOverlaySlot = Canvas->AddChildToCanvas(SafetyOverlay);
    SafetyOverlaySlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    SafetyOverlaySlot->SetOffsets(FMargin(0.f));
    auto* SafetySize = WidgetTree->ConstructWidget<USizeBox>();
    SafetySize->SetMinDesiredWidth(520.f);
    SafetySize->SetMaxDesiredWidth(640.f);
    SafetyOverlay->SetContent(SafetySize);
    auto* SafetyCard = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("SocialSafetyCard"));
    SafetyCard->SetPadding(FMargin(24.f));
    SafetySize->SetContent(SafetyCard);
    SafetyBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SocialSafetyBody"));
    SafetyCard->SetContent(SafetyBody);

    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
    Refresh();
}

int32 UDominonlineSocialWidget::ItemsPerPage() const
{
    // Reward progress adds a text line; leave room for it and full-size touch targets.
    // Use one capacity across all pages so changing pages never skips a friend.
    if (bTables) return bPortrait ? 3 : 1;
    if (!bRequests && !bBlocked && !bNewspaper && !bTables && Social)
        for (const auto& Friend : Social->GetFriends())
            if (Friend.Status == TEXT("accepted"))
                if (const auto* Reward = Social->GetBringFriendRewards().Find(Friend.FriendId.ToLower()); Reward && !Reward->bClaimed)
                    return bPortrait ? 3 : 1;
    return bPortrait ? 4 : 2;
}

void UDominonlineSocialWidget::Refresh()
{
    using namespace DominonlineSocialUI;
    if (!Rows) return;
    PageItems = 0;
    if (Social)
    {
        if (bTables) PageItems = Social->GetTables().Num();
        else if (bNewspaper) PageItems = Social->GetNewspaper().Num();
        else if (bBlocked) PageItems = Social->GetBlockedPlayers().Num();
        else for (const auto& Friend : Social->GetFriends()) if (bRequests != (Friend.Status == TEXT("accepted"))) ++PageItems;
    }
    const int32 PerPage=ItemsPerPage();
    DominoUi::UpdatePager(Pager,PagePrev,PageLabel,PageNext,PageIndex,PageItems,PerPage);
    if (TableNameInput) TableNameInput->RemoveFromParent();
    Rows->ClearChildren();
    const bool bBusy = Social && Social->IsBusy();
    if (BringFriendHint) BringFriendHint->SetVisibility(!bRequests && !bBlocked && !bNewspaper && !bTables ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    bLastCanInvite = Social && Social->CanInvite();
    DominoUi::StyleTile(FriendsTab, !bRequests && !bBlocked && !bNewspaper && !bTables);
    DominoUi::StyleTile(RequestsTab, bRequests && !bBlocked && !bNewspaper && !bTables);
    if (BlockedTab) DominoUi::StyleTile(BlockedTab, bBlocked && !bNewspaper && !bTables);
    if (NewspaperTab) DominoUi::StyleTile(NewspaperTab, bNewspaper);
    if (TablesTab) DominoUi::StyleTile(TablesTab, bTables);
    NameChanged(NameInput->GetText());
    const int64 MyNumber = MyPlayerNumber();
    if (MyIdText) MyIdText->SetText(FText::AsCultureInvariant(DominoText::String(TEXT("Your player ID")) + TEXT(": ") + GroupedId(MyNumber)));
    if (MyIdRow) MyIdRow->SetVisibility(MyNumber > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Status->SetText(Social ? DominoText::Text(Social->GetMessage()) : FText::GetEmpty());
    Status->SetVisibility(Status->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    int32 Count = 0;
    if (Social && bTables) BuildTables(PerPage, Count, bBusy);
    else if (Social && bNewspaper)
    {
        const bool bAz = DominoText::GetLanguage() == TEXT("az");
        for (const auto& Item : Social->GetNewspaper())
        {
            FString Body;
            const FString Headline = DominoFriendNewspaperHeadline(Item, Social->GetSocialOwner(), bAz, Body);
            if (Headline.IsEmpty()) continue;
            const int32 ItemIndex = Count++;
            if (ItemIndex < PageIndex * PerPage || ItemIndex >= (PageIndex + 1) * PerPage) continue;
            auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
            Card->SetPadding(FMargin(16.f, 10.f));
            Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, 12));
            auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
            auto* Title = Label(WidgetTree, Headline, 21, true);
            Title->SetColorAndOpacity(DominoPresentationStyle::AntiqueGold);
            Stack->AddChildToVerticalBox(Title);
            auto* BodyText = Label(WidgetTree, Body, 16, true);
            BodyText->SetColorAndOpacity(DominoPresentationStyle::TextDim);
            Stack->AddChildToVerticalBox(BodyText)->SetPadding(FMargin(0, 4, 0, 0));
        }
    }
    else if (Social && bBlocked)
    {
        for (const auto& Blocked : Social->GetBlockedPlayers())
        {
            const int32 ItemIndex = Count++;
            if (ItemIndex < PageIndex * PerPage || ItemIndex >= (PageIndex + 1) * PerPage) continue;
            auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
            Card->SetPadding(FMargin(8.f));
            Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, 12));
            auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
            const FString Detail = Blocked.PlayerNumber > 0
                ? FString(TEXT("ID ")) + GroupedId(Blocked.PlayerNumber)
                : DominoText::String(TEXT("Blocked"));
            auto Row = DominoUi::MakeListRow(*WidgetTree, EDominoPresentationGlyph::Mature,
                FText::AsCultureInvariant(Blocked.DisplayName), FText::AsCultureInvariant(Detail), false, false);
            auto* RowContent = Row.Button->GetContent(); RowContent->RemoveFromParent(); Stack->AddChildToVerticalBox(RowContent);
            DominoUi::SingleLine(Row.Title);
            DominoUi::SingleLine(Row.Detail);
            DominoPresentationStyle::Text(Row.Title, 20); DominoPresentationStyle::Text(Row.Detail, 15);
            Row.Detail->SetColorAndOpacity(DominoPresentationStyle::TextDim);
            auto* Actions = Row.Trailing;
            if (bPortrait) { Actions->RemoveFromParent(); Stack->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0, 12, 0, 0)); }
            auto* Unblock = Button(WidgetTree, this, TEXT("Unblock"), TEXT("unblock"), Blocked.UserId);
            Unblock->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Unblock, 148.f), bPortrait);
        }
    }
    else if (Social) for (const auto& Friend : Social->GetFriends())
    {
        const bool bAccepted = Friend.Status == TEXT("accepted");
        if (bRequests == bAccepted) continue;
        const int32 ItemIndex=Count++;if(ItemIndex<PageIndex*PerPage||ItemIndex>=(PageIndex+1)*PerPage)continue;
        auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);
        Card->SetPadding(FMargin(8.f));
        Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,0,0,12));
        auto* Stack=WidgetTree->ConstructWidget<UVerticalBox>();Card->SetContent(Stack);
        FString Detail=DominoText::Format(TEXT("Level %d"),FMath::Max(1,Friend.Level))+TEXT("  ·  ")+DominoText::String(bAccepted?(Friend.bOnline?TEXT("Online"):TEXT("Offline")):(Friend.Direction==TEXT("incoming")?TEXT("Incoming request"):TEXT("Request sent")));
        if(Friend.PlayerNumber>0)Detail+=TEXT("  ·  ID ")+GroupedId(Friend.PlayerNumber);
        auto Row=DominoUi::MakeListRow(*WidgetTree,EDominoPresentationGlyph::Mature,FText::AsCultureInvariant(Friend.DisplayName),FText::AsCultureInvariant(Detail),false,false);
        // Use the row's content as a passive layout: action buttons stay separate touch targets.
        auto* RowContent=Row.Button->GetContent();RowContent->RemoveFromParent();Stack->AddChildToVerticalBox(RowContent);
        DominoUi::SingleLine(Row.Title);
        DominoUi::SingleLine(Row.Detail);
        DominoPresentationStyle::Text(Row.Title,20);DominoPresentationStyle::Text(Row.Detail,15);
        Row.Detail->SetColorAndOpacity(DominoPresentationStyle::TextDim);
        auto* Actions=Row.Trailing;
        if (bAccepted)
            if (const auto* R = Social->GetFriendRivalries().Find(Friend.FriendId.ToLower()))
            {
                FString Score = DominoText::Format(TEXT("You %d – %d"), R->MyWins, R->TheirWins);
                if (R->TogetherGames > 0) Score += DominoText::Format(TEXT(" · Together %d/%d"), R->TogetherWins, R->TogetherGames);
                auto* Ledger = Label(WidgetTree, Score, 14, true);
                DominoUi::SingleLine(Ledger);
                Ledger->SetColorAndOpacity(DominoPresentationStyle::TextDim);
                if (auto* Copy = Cast<UVerticalBox>(Row.Detail->GetParent())) Copy->AddChildToVerticalBox(Ledger);
            }
        if(bPortrait){Actions->RemoveFromParent();Stack->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,12,0,0));}
        if (bAccepted)
        {
            if (const auto* Reward = Social->GetBringFriendRewards().Find(Friend.FriendId.ToLower()); Reward && !Reward->bClaimed)
            {
                if (auto* Copy = Cast<UVerticalBox>(Row.Detail->GetParent()))
                {
                    if (Reward->bClaimable)
                    {
                        auto* Claim = Button(WidgetTree, this, TEXT("Claim gift (100)"), TEXT("bring_friend_claim"), Friend.FriendId, true);
                        auto Style = Claim->GetStyle();
                        Style.SetNormalPadding(FMargin(8.f, 4.f)).SetPressedPadding(FMargin(8.f, 4.f)); Claim->SetStyle(Style);
                        if (auto* Caption = Cast<UTextBlock>(Claim->GetContent())) DominoPresentationStyle::Text(Caption, 14);
                        Claim->SetIsEnabled(!bBusy);
                        // Share the existing row height with the identity and rivalry text.
                        // A separate vertical button would make a full page need scrolling.
                        if (auto* Line = Cast<UHorizontalBox>(RowContent)) ActionSlot(Line, TouchBox(WidgetTree, Claim));
                    }
                    else
                    {
                        auto* Progress = Label(WidgetTree, DominoText::Format(TEXT("Together %d/3 games — for a gift"), FMath::Min(Reward->SharedMatches, 3)), 14, true);
                        DominoUi::SingleLine(Progress); Progress->SetColorAndOpacity(DominoPresentationStyle::TextDim);
                        Copy->AddChildToVerticalBox(Progress);
                    }
                }
            }
            auto* Invite = Button(WidgetTree, this, TEXT("Invite"), TEXT("invite"), Friend.FriendId, true);
            Invite->SetIsEnabled(bLastCanInvite && !bBusy);
            if (!bLastCanInvite) Invite->SetToolTipText(DominoText::Text(TEXT("Open a room first to invite")));
            ActionSlot(Actions, TouchBox(WidgetTree, Invite, 112.f), bPortrait);
            auto* Remove = Button(WidgetTree, this, TEXT("Remove"), TEXT("remove"), Friend.Id);
            Remove->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Remove, 112.f), bPortrait);
            auto* More = Button(WidgetTree, this, TEXT("..."), TEXT("more"), Friend.FriendId);
            More->SetIsEnabled(!bBusy);
            More->SetToolTipText(DominoText::Text(TEXT("Block or report")));
            ActionSlot(Actions, TouchBox(WidgetTree, More, 60.f), false);
        }
        else if (Friend.Direction == TEXT("incoming"))
        {
            auto* Accept = Button(WidgetTree, this, TEXT("Accept"), TEXT("accept"), Friend.Id, true);
            auto* Decline = Button(WidgetTree, this, TEXT("Decline"), TEXT("decline"), Friend.Id);
            auto* More = Button(WidgetTree, this, TEXT("..."), TEXT("more"), Friend.FriendId);
            Accept->SetIsEnabled(!bBusy);
            Decline->SetIsEnabled(!bBusy);
            More->SetIsEnabled(!bBusy);
            More->SetToolTipText(DominoText::Text(TEXT("Block or report")));
            ActionSlot(Actions, TouchBox(WidgetTree, Accept, 112.f), bPortrait);
            ActionSlot(Actions, TouchBox(WidgetTree, Decline, 112.f), bPortrait);
            ActionSlot(Actions, TouchBox(WidgetTree, More, 60.f), false);
        }
        else
        {
            auto* Cancel = Button(WidgetTree, this, TEXT("Cancel request"), TEXT("remove"), Friend.Id);
            Cancel->SetIsEnabled(!bBusy);
            ActionSlot(Actions, TouchBox(WidgetTree, Cancel, 156.f), bPortrait);
        }
    }
    if (!Count) Rows->AddChildToVerticalBox(Label(WidgetTree,
        bTables ? ((bBusy || !(Social && Social->HasTables())) ? TEXT("Setting the tables...") : TEXT("Open your own table: give it a name and seat up to three friends.")) :
        bNewspaper ? ((bBusy || !(Social && Social->HasNewspaper())) ? TEXT("Loading the newspaper...") : TEXT("A quiet week. Play with friends and make the news!")) :
        bBlocked ? (bBusy ? TEXT("Loading blocked players...") : TEXT("No blocked players"))
                 : (bBusy ? TEXT("Loading friends...") : (bRequests ? TEXT("No pending friend requests") : TEXT("Your friends will appear here"))), 22))->SetPadding(FMargin(8.f, 20.f));
    const int32 TabKey = bTables ? 4 : (bNewspaper ? 3 : (bBlocked ? 2 : (bRequests ? 1 : 0)));
    if(Count>0&&AnimatedTab!=TabKey){DominoUiMotion::Stagger(Rows->GetAllChildren());AnimatedTab=TabKey;}
    if (Scroll) Scroll->SetScrollOffset(0.f);
    RefreshSafetyOverlay();
}

void UDominonlineSocialWidget::BuildTables(int32 PerPage, int32& Count, bool bBusy)
{
    using namespace DominonlineSocialUI;
    const auto& Tables = Social->GetTables();
    // Open a new table: name field + button (three tables at most).
    if (Social->HasTables() && Tables.Num() < 3 && PageIndex == 0 && TableNameInput)
    {
        auto* CreateRow = WidgetTree->ConstructWidget<UHorizontalBox>();
        Rows->AddChildToVerticalBox(CreateRow)->SetPadding(FMargin(0, 0, 0, 8));
        CreateRow->AddChildToHorizontalBox(TouchBox(WidgetTree, TableNameInput))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Open = Button(WidgetTree, this, TEXT("Open a table"), TEXT("create_table"), FString(), true);
        Open->SetIsEnabled(!bBusy);
        CreateRow->AddChildToHorizontalBox(TouchBox(WidgetTree, Open))->SetPadding(FMargin(8, 0, 0, 0));
    }
    for (const FDominonlineFriendTable& Table : Tables)
    {
        const int32 ItemIndex = Count++;
        if (ItemIndex < PageIndex * PerPage || ItemIndex >= (PageIndex + 1) * PerPage) continue;
        auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
        Card->SetPadding(FMargin(14.f, 8.f));
        Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, 10));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
        auto* Title = Label(WidgetTree, Table.Name, 22, true);
        Title->SetColorAndOpacity(DominoPresentationStyle::AntiqueGold);
        DominoUi::SingleLine(Title);
        // Name and "N games together · date" share one line to keep the card short.
        auto* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>();
        Stack->AddChildToVerticalBox(TitleRow);
        TitleRow->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        FString Detail = DominoText::Format(TEXT("%d games together"), Table.Matches);
        if (Table.LastPlayedMs > 0) Detail += TEXT("  ·  ") + FDateTime::FromUnixTimestamp(Table.LastPlayedMs / 1000).ToString(TEXT("%d.%m.%Y"));
        auto* DetailText = Label(WidgetTree, Detail, 15, true);
        DetailText->SetColorAndOpacity(DominoPresentationStyle::TextDim);
        DominoUi::SingleLine(DetailText);
        auto* DetailSlot = TitleRow->AddChildToHorizontalBox(DetailText);
        DetailSlot->SetVerticalAlignment(VAlign_Center); DetailSlot->SetPadding(FMargin(12, 0, 0, 0));
        // The table's own score: wins / games per seated friend, leader first in gold.
        TArray<FDominonlineFriendTableMember> Ranked = Table.Members;
        Ranked.StableSort([](const auto& A, const auto& B) { return A.Wins != B.Wins ? A.Wins > B.Wins : A.Games < B.Games; });
        TArray<FString> Parts;
        for (const auto& Member : Ranked) Parts.Add(FString::Printf(TEXT("%s %d/%d"), *Member.Name, Member.Wins, Member.Games));
        auto* Score = Label(WidgetTree, FString::Join(Parts, TEXT("  ·  ")), 17, true);
        Stack->AddChildToVerticalBox(Score)->SetPadding(FMargin(0, 6, 0, 0));

        auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
        Stack->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0, 8, 0, 0));
        auto* Call = Button(WidgetTree, this, TEXT("Call to the table"), TEXT("call_table"), Table.Id, true);
        Call->SetIsEnabled(bLastCanInvite && !bBusy && Table.Members.Num() > 1);
        if (!bLastCanInvite) Call->SetToolTipText(DominoText::Text(TEXT("Open a room first to invite")));
        ActionSlot(Actions, TouchBox(WidgetTree, Call, 150.f));
        // Seat a friend: accepted friends who are not at this table yet; "›" offers the next one.
        if (Table.Members.Num() < 4)
        {
            TArray<const FDominonlineSocialFriend*> Candidates;
            for (const auto& Friend : Social->GetFriends())
                if (Friend.Status == TEXT("accepted") && !Table.Members.ContainsByPredicate([&Friend](const auto& M) { return M.UserId == Friend.FriendId.ToLower(); }))
                    Candidates.Add(&Friend);
            if (!Candidates.IsEmpty())
            {
                const FDominonlineSocialFriend& Pick = *Candidates[SeatPick.FindRef(Table.Id) % Candidates.Num()];
                auto* Seat = Button(WidgetTree, this, TEXT("Seat"), TEXT("seat"), Table.Id + TEXT("|") + Pick.FriendId.ToLower());
                if (auto* Caption = Cast<UTextBlock>(Seat->GetContent()))
                    Caption->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("Seat %s"), *Pick.DisplayName.Left(14))));
                Seat->SetIsEnabled(!bBusy);
                ActionSlot(Actions, TouchBox(WidgetTree, Seat, 150.f));
                if (Candidates.Num() > 1)
                {
                    auto* NextFriend = Button(WidgetTree, this, TEXT("›"), TEXT("seat_next"), Table.Id);
                    NextFriend->SetToolTipText(DominoText::Text(TEXT("Next friend")));
                    ActionSlot(Actions, TouchBox(WidgetTree, NextFriend, 56.f));
                }
            }
        }
        const bool bConfirm = PendingLeaveTable == Table.Id;
        auto* Leave = Button(WidgetTree, this, bConfirm ? TEXT("Sure?") : TEXT("Leave"), TEXT("leave_table"), Table.Id, false, NAME_None, bConfirm);
        Leave->SetIsEnabled(!bBusy);
        ActionSlot(Actions, TouchBox(WidgetTree, Leave, 100.f));
    }
}

void UDominonlineSocialWidget::RefreshSafetyOverlay()
{
    using namespace DominonlineSocialUI;
    if (!SafetyOverlay || !SafetyBody) return;
    SafetyBody->ClearChildren();
    if (SafetyTargetUserId.IsEmpty())
    {
        SafetyOverlay->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    SafetyOverlay->SetVisibility(ESlateVisibility::Visible);
    const bool bBusy = Social && Social->IsBusy();
    if (!bReportReasonStep)
    {
        auto* Title = Label(WidgetTree, SafetyTargetName.IsEmpty() ? FString(TEXT("Block or report")) : SafetyTargetName, 22, !SafetyTargetName.IsEmpty());
        Title->SetJustification(ETextJustify::Center);
        SafetyBody->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
        auto* ChoiceRow = WidgetTree->ConstructWidget<UHorizontalBox>();
        SafetyBody->AddChildToVerticalBox(ChoiceRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
        auto* BlockBtn = Button(WidgetTree, this, TEXT("Block"), TEXT("confirm_block"), SafetyTargetUserId, false, NAME_None, true);
        auto* ReportBtn = Button(WidgetTree, this, TEXT("Report"), TEXT("open_report"), SafetyTargetUserId);
        BlockBtn->SetIsEnabled(!bBusy);
        ReportBtn->SetIsEnabled(!bBusy);
        ActionSlot(ChoiceRow, TouchBox(WidgetTree, BlockBtn, 140.f), true);
        ActionSlot(ChoiceRow, TouchBox(WidgetTree, ReportBtn, 140.f), true);
        auto* CancelBtn = Button(WidgetTree, this, TEXT("Cancel"), TEXT("close_safety"));
        SafetyBody->AddChildToVerticalBox(TouchBox(WidgetTree, CancelBtn))->SetPadding(FMargin(6.f, 0.f));
        return;
    }
    auto* Title = Label(WidgetTree, TEXT("Report player"), 22);
    Title->SetJustification(ETextJustify::Center);
    SafetyBody->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
    auto* Sub = Label(WidgetTree, SafetyTargetName.IsEmpty() ? FString(TEXT("Choose a reason")) : SafetyTargetName, 17, !SafetyTargetName.IsEmpty());
    Sub->SetJustification(ETextJustify::Center);
    Sub->SetColorAndOpacity(DominoPresentationStyle::TextDim);
    SafetyBody->AddChildToVerticalBox(Sub)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
    struct FReportChoice { const TCHAR* Label; const TCHAR* Reason; };
    const FReportChoice Choices[] = {
        {TEXT("Abuse / Harassment"), TEXT("abuse")},
        {TEXT("Cheating"), TEXT("cheating")},
        {TEXT("Inappropriate name"), TEXT("name")},
        {TEXT("Spam"), TEXT("spam")},
        {TEXT("Other"), TEXT("other")}
    };
    auto AddPairRow = [&](int32 First, int32 Second)
    {
        auto* Pair = WidgetTree->ConstructWidget<UHorizontalBox>();
        SafetyBody->AddChildToVerticalBox(Pair)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
        auto* Left = Button(WidgetTree, this, Choices[First].Label, TEXT("report_reason"), Choices[First].Reason);
        Left->SetIsEnabled(!bBusy);
        ActionSlot(Pair, TouchBox(WidgetTree, Left), true);
        if (Second >= 0)
        {
            auto* Right = Button(WidgetTree, this, Choices[Second].Label, TEXT("report_reason"), Choices[Second].Reason);
            Right->SetIsEnabled(!bBusy);
            ActionSlot(Pair, TouchBox(WidgetTree, Right), true);
        }
        else
        {
            auto* CancelBtn = Button(WidgetTree, this, TEXT("Cancel"), TEXT("close_safety"));
            ActionSlot(Pair, TouchBox(WidgetTree, CancelBtn), true);
        }
    };
    AddPairRow(0, 1);
    AddPairRow(2, 3);
    AddPairRow(4, -1);
}

void UDominonlineSocialWidget::CloseSafetyOverlay()
{
    SafetyTargetUserId.Empty();
    SafetyTargetName.Empty();
    bReportReasonStep = false;
    RefreshSafetyOverlay();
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
    if (Action == TEXT("back")) { if (!SafetyTargetUserId.IsEmpty()) CloseSafetyOverlay(); else Close(); return; }
    if (Action == TEXT("close_safety")) { CloseSafetyOverlay(); return; }
    if (Action != TEXT("leave_table")) PendingLeaveTable.Empty();
    if (Action == TEXT("friends") || Action == TEXT("requests") || Action == TEXT("blocked") || Action == TEXT("newspaper") || Action == TEXT("tables"))
    {
        CloseSafetyOverlay();
        PageIndex = 0;
        bRequests = Action == TEXT("requests");
        bBlocked = Action == TEXT("blocked");
        bNewspaper = Action == TEXT("newspaper");
        bTables = Action == TEXT("tables");
        if (Scroll) Scroll->SetScrollOffset(0.f);
        if (bBlocked && Social && !Social->IsBusy()) Social->FetchBlocked();
        if (bNewspaper && Social && !Social->IsBusy()) Social->FetchNewspaper();
        if (bTables && Social && !Social->IsBusy()) Social->FetchTables();
        Refresh();
        return;
    }
    if (Action == TEXT("create_table"))
    {
        if (Social && TableNameInput) { Social->CreateTable(TableNameInput->GetText().ToString()); TableNameInput->SetText(FText::GetEmpty()); }
        return;
    }
    if (Action == TEXT("call_table")) { if (Social) Social->CallTable(Payload); return; }
    if (Action == TEXT("seat_next")) { ++SeatPick.FindOrAdd(Payload); Refresh(); return; }
    if (Action == TEXT("seat"))
    {
        FString TableId, FriendId;
        if (Social && Payload.Split(TEXT("|"), &TableId, &FriendId)) Social->AddToTable(TableId, FriendId);
        return;
    }
    if (Action == TEXT("leave_table"))
    {
        if (PendingLeaveTable == Payload) { PendingLeaveTable.Empty(); if (Social) Social->LeaveTable(Payload); }
        else { PendingLeaveTable = Payload; Refresh(); }
        return;
    }
    if (Action == TEXT("more"))
    {
        if (Payload.IsEmpty()) return;
        SafetyTargetUserId = Payload;
        SafetyTargetName.Empty();
        if (Social)
            if (const auto* Found = Social->GetFriends().FindByPredicate([&Payload](const auto& F) { return F.FriendId == Payload; }))
                SafetyTargetName = Found->DisplayName;
        bReportReasonStep = false;
        RefreshSafetyOverlay();
        return;
    }
    if (Action == TEXT("open_report"))
    {
        if (!Payload.IsEmpty()) SafetyTargetUserId = Payload;
        if (SafetyTargetUserId.IsEmpty()) return;
        bReportReasonStep = true;
        RefreshSafetyOverlay();
        return;
    }
    if (Action == TEXT("copyid"))
    {
        if (const int64 Number = MyPlayerNumber(); Number > 0 && Social)
        {
            FPlatformApplicationMisc::ClipboardCopy(*FString::Printf(TEXT("%lld"), Number));
            Social->ShowMessage(TEXT("ID copied. Send it to your friend."));
        }
        return;
    }
    if (!Social || Social->IsBusy()) return;
    if (Action == TEXT("add") && NameInput && !NameInput->GetText().ToString().TrimStartAndEnd().IsEmpty())
        Social->AddFriend(NameInput->GetText().ToString());
    else if (Action == TEXT("invite") && Social->CanInvite()) Social->InviteFriend(Payload);
    else if (Action == TEXT("remove")) Social->RemoveFriend(Payload);
    else if (Action == TEXT("bring_friend_claim")) Social->ClaimBringFriendReward(Payload);
    else if (Action == TEXT("accept")) Social->RespondFriend(Payload, true);
    else if (Action == TEXT("decline")) Social->RespondFriend(Payload, false);
    else if (Action == TEXT("confirm_block"))
    {
        const FString Target = Payload.IsEmpty() ? SafetyTargetUserId : Payload;
        CloseSafetyOverlay();
        Social->BlockPlayer(Target);
    }
    else if (Action == TEXT("unblock")) Social->UnblockPlayer(Payload);
    else if (Action == TEXT("report_reason"))
    {
        const FString Target = SafetyTargetUserId;
        CloseSafetyOverlay();
        Social->ReportPlayer(Target, Payload);
    }
}

void UDominonlineSocialWidget::Close()
{
    CloseSafetyOverlay();
    if (Social) Social->HideFriends();
    else RemoveFromParent();
}

FReply UDominonlineSocialWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
    {
        if (!SafetyTargetUserId.IsEmpty()) CloseSafetyOverlay();
        else Close();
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
    // Prefer an invite the player can take right now (friends-vs-bots needs the main menu);
    // otherwise show the newest one with Join disabled and a short reason.
    const double NowMonotonic = FPlatformTime::Seconds();
    const auto Live = [NowMonotonic](const auto& Item) { return !Item.IsExpired(NowMonotonic); };
    const auto* Invite = Social ? Social->GetInvites().FindByPredicate([this, &Live](const auto& Item)
        { return Live(Item) && Social->CanJoinInviteNow(Item); }) : nullptr;
    if (!Invite && Social) Invite = Social->GetInvites().FindByPredicate(Live);
    const bool bJoinable = Invite && Social->CanJoinInviteNow(*Invite);
    const FString Status = Social ? Social->GetInviteStatus() : FString();
    Banner->SetVisibility(Invite || !Status.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    JoinButton->SetVisibility(Invite ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!Invite)
    {
        if (!Status.IsEmpty()) Caption->SetText(DominoText::Text(Status));
        return;
    }
    CurrentInvite = Invite->Id;
    if(AnimatedInvite!=CurrentInvite){DominoUiMotion::EnterPanel(Banner);AnimatedInvite=CurrentInvite;}
    FString Text = DominoText::Format(Invite->bFriendsVsBots
        ? TEXT("%s invites you to play vs bots") : TEXT("%s invites you to the table"), *Invite->FromDisplayName);
    if (!Status.IsEmpty()) Text += TEXT("\n") + DominoText::String(Status);
    else if (!bJoinable) Text += TEXT("\n") + DominoText::String(TEXT("Leave this room first to accept."));
    Caption->SetText(FText::AsCultureInvariant(Text));
    JoinButton->SetIsEnabled(bJoinable && !Social->IsBusy());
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
void UDominonlineSocialWidget::NextPage(){PageIndex=FMath::Min(DominoUi::PageCount(PageItems,ItemsPerPage())-1,PageIndex+1);Refresh();}
