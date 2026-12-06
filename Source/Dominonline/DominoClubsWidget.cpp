#include "DominoClubsWidget.h"

#include "DominoClubsSubsystem.h"
#include "DominoClubsTypes.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Misc/DateTime.h"

namespace DominoClubsUI
{
    const EDominoPresentationGlyph Emblems[DominoClubsProtocol::EmblemCount] = {
        EDominoPresentationGlyph::Tea, EDominoPresentationGlyph::Domino, EDominoPresentationGlyph::Trophy,
        EDominoPresentationGlyph::Ornament, EDominoPresentationGlyph::Home, EDominoPresentationGlyph::Globe,
        EDominoPresentationGlyph::People, EDominoPresentationGlyph::Elder };
    const TCHAR* ColorNames[DominoClubsProtocol::ColorCount] = {
        TEXT("Pomegranate"), TEXT("Strong tea"), TEXT("Olive"), TEXT("Caspian blue"),
        TEXT("Saffron"), TEXT("Plum"), TEXT("Turquoise"), TEXT("Silver") };
    /** Translated city name without the "City: " catalogue prefix. */
    FString CityName(const FString& Key)
    {
        const FString Translated = DominoText::String(DominoClubsProtocol::CityLabel(Key));
        const int32 Colon = Translated.Find(TEXT(": "));
        return Colon >= 0 ? Translated.RightChop(Colon + 2) : Translated;
    }
    int32 Wrap(int32 Value, int32 Count) { return (Value % Count + Count) % Count; }
    void AddSlot(UHorizontalBox* Row, UWidget* Widget, bool bFill = false, float Left = 8.f)
    {
        UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Widget);
        S->SetVerticalAlignment(VAlign_Center);
        S->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
        if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
}

void UDominoClubsActionButton::Configure(UDominoClubsWidget* InOwner, const FString& InAction, const FString& InPayload)
{
    ActionOwner = InOwner; Action = InAction; Payload = InPayload;
    OnClicked.AddUniqueDynamic(this, &UDominoClubsActionButton::Click);
}

void UDominoClubsActionButton::Click()
{
    if (ActionOwner) ActionOwner->Act(Action, Payload);
}

void UDominoClubsWidget::Configure(UDominoClubsSubsystem* InClubs)
{
    if (Clubs) Clubs->OnChanged.RemoveDynamic(this, &UDominoClubsWidget::Refresh);
    Clubs = InClubs;
    if (Clubs) Clubs->OnChanged.AddUniqueDynamic(this, &UDominoClubsWidget::Refresh);
    Refresh();
}

TSharedRef<SWidget> UDominoClubsWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominoClubsWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (FSlateApplication::IsInitialized()) PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
    MenuLayerGuard.Acquire(this);
    if (!Clubs && GetGameInstance()) Configure(GetGameInstance()->GetSubsystem<UDominoClubsSubsystem>());
    else Configure(Clubs);
    SetKeyboardFocus();
    if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}

void UDominoClubsWidget::NativeDestruct()
{
    if (Clubs) Clubs->OnChanged.RemoveDynamic(this, &UDominoClubsWidget::Refresh);
    MenuLayerGuard.Release();
    if (FSlateApplication::IsInitialized())
        if (auto Focus = PreviousFocus.Pin()) FSlateApplication::Get().SetKeyboardFocus(Focus, EFocusCause::SetDirectly);
    PreviousFocus.Reset();
    Super::NativeDestruct();
}

UTextBlock* UDominoClubsWidget::Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bPlayerText)
{
    auto* Result = WidgetTree->ConstructWidget<UTextBlock>();
    DominoPresentationStyle::Text(Result, Size, Color);
    Result->SetText(bPlayerText ? FText::AsCultureInvariant(Text) : DominoText::Text(Text));
    Result->SetAutoWrapText(true);
    Result->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Result;
}

UDominoClubsActionButton* UDominoClubsWidget::MakeAction(const FString& Caption, const FString& Action, const FString& Payload,
    int32 Kind, FName Name)
{
    auto* Result = WidgetTree->ConstructWidget<UDominoClubsActionButton>(UDominoClubsActionButton::StaticClass(), Name);
    Result->Configure(this, Action, Payload);
    DominoUi::StyleButton(Result, static_cast<DominoUi::EButtonKind>(FMath::Clamp(Kind, 0, 3)));
    DominoUiMotion::AttachPress(Result);
    auto Style = Result->GetStyle();
    Style.SetNormalPadding(FMargin(12.f, 10.f)).SetPressedPadding(FMargin(12.f, 10.f));
    Result->SetStyle(Style);
    Result->SetTouchMethod(EButtonTouchMethod::PreciseTap);
    auto* Caption_ = Label(Caption, 18, DominoPresentationStyle::TextMain);
    Caption_->SetJustification(ETextJustify::Center);
    Caption_->SetColorAndOpacity(FSlateColor::UseForeground());
    Result->SetContent(Caption_);
    Result->SetIsEnabled(!(Clubs && Clubs->IsBusy()) || Action == TEXT("back"));
    return Result;
}

UWidget* UDominoClubsWidget::Emblem(int32 Index, int32 Color, float Size)
{
    auto* Disc = WidgetTree->ConstructWidget<UBorder>();
    Disc->SetBrush(FSlateRoundedBoxBrush(DominoClubsProtocol::BannerColor(Color), Size * .5f,
        DominoPresentationStyle::AntiqueGold, 2.f));
    Disc->SetHorizontalAlignment(HAlign_Center); Disc->SetVerticalAlignment(VAlign_Center);
    auto* Glyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    Glyph->Configure(DominoClubsUI::Emblems[DominoClubsUI::Wrap(Index, DominoClubsProtocol::EmblemCount)], Size * .55f,
        DominoPresentationStyle::Ivory);
    Glyph->SetVisibility(ESlateVisibility::HitTestInvisible);
    Disc->SetContent(Glyph);
    auto* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size); Box->SetHeightOverride(Size);
    Box->SetContent(Disc);
    return Box;
}

UHorizontalBox* UDominoClubsWidget::Cycler(const FString& Caption, const FString& Value, const FString& Action, FName Name)
{
    using namespace DominoClubsUI;
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    auto* Heading = Label(Caption, 17, DominoPresentationStyle::TextDim);
    auto* HeadingBox = WidgetTree->ConstructWidget<USizeBox>(); HeadingBox->SetWidthOverride(bPortrait ? 150.f : 170.f);
    HeadingBox->SetContent(Heading);
    AddSlot(Row, HeadingBox, false, 0.f);
    auto Arrow = [&](EDominoPresentationGlyph Glyph, const TCHAR* Step, const TCHAR* Tip)
    {
        auto* ArrowButton = MakeAction(FString(), Action, Step, 1);
        auto* Icon = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Icon->Configure(Glyph, 24.f, DominoPresentationStyle::TextMain);
        Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
        ArrowButton->SetContent(Icon); ArrowButton->SetToolTipText(DominoText::Text(Tip));
        auto* Box = DominoUi::TouchTarget(*WidgetTree, ArrowButton); Box->SetWidthOverride(64.f);
        return Box;
    };
    AddSlot(Row, Arrow(EDominoPresentationGlyph::LeftArrow, TEXT("-1"), TEXT("Previous")));
    auto* ValueText = Label(Value, 19, DominoPresentationStyle::TextMain);
    ValueText->SetJustification(ETextJustify::Center);
    AddSlot(Row, ValueText, true);
    AddSlot(Row, Arrow(EDominoPresentationGlyph::RightArrow, TEXT("1"), TEXT("Next")));
    return Row;
}

void UDominoClubsWidget::Build()
{
    using namespace DominoClubsUI;
    SetIsFocusable(true);
    auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
    WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Visible);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(DominoPresentationStyle::MenuTint);
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ShadeSlot->SetOffsets(FMargin(0.f));

    LayoutPanel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong);
    DominoUiMotion::EnterPanel(LayoutPanel);
    LayoutPanel->SetPadding(FMargin(24.f));
    auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
    PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); PanelSlot->SetOffsets(FMargin(24.f));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    LayoutPanel->SetContent(Content);

    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    auto* Back = MakeAction(FString(), TEXT("back"), FString(), 1, TEXT("ClubsBack"));
    auto* Arrow = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    Arrow->Configure(EDominoPresentationGlyph::Back, 28.f, DominoPresentationStyle::TextMain);
    Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
    Back->SetContent(Arrow); Back->SetToolTipText(DominoText::Text(TEXT("Back")));
    auto* BackBox = DominoUi::TouchTarget(*WidgetTree, Back); BackBox->SetWidthOverride(68.f);
    AddSlot(Header, BackBox, false, 0.f);
    Title = Label(TEXT("Neighbourhood clubs"), 28, DominoPresentationStyle::AntiqueGold);
    DominoPresentationStyle::BrandText(Title, 28); DominoUi::SingleLine(Title);
    AddSlot(Header, Title, true, 16.f);
    HeaderAction = MakeAction(TEXT("Find a club"), TEXT("browse"), FString(), 1, TEXT("ClubsHeaderAction"));
    HeaderActionLabel = Cast<UTextBlock>(HeaderAction->GetContent());
    auto* ActionBox = DominoUi::TouchTarget(*WidgetTree, HeaderAction); ActionBox->SetMinDesiredWidth(200.f);
    AddSlot(Header, ActionBox);

    Status = Label(FString(), 18, DominoPresentationStyle::AntiqueGold);
    Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(4.f, 0.f, 4.f, 8.f));

    // Retained scroll container for the shared no-scroll check; every view is paged to fit.
    Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ClubsScroll"));
    DominoPresentationStyle::ScrollContent(Scroll);
    Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed); Scroll->SetAllowOverscroll(false);
    Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ClubsBody"));
    Cast<UScrollBoxSlot>(Scroll->AddChild(Body))->SetPadding(FMargin(4.f));

    NameInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("ClubsNameInput"));
    DominoPresentationStyle::Input(NameInput);
    NameInput->SetHintText(DominoText::Text(TEXT("Club name, e.g. Yasamal Masters")));
    NameInput->SetClearKeyboardFocusOnCommit(false);
    SearchInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("ClubsSearchInput"));
    DominoPresentationStyle::Input(SearchInput);
    SearchInput->SetHintText(DominoText::Text(TEXT("Search by name")));
    SearchInput->OnTextCommitted.AddUniqueDynamic(this, &UDominoClubsWidget::SearchCommitted);

    UButton* Prev = nullptr; UButton* Next = nullptr; UTextBlock* PageText = nullptr;
    Pager = DominoUi::MakePager(*WidgetTree, TEXT("Clubs"), Prev, PageText, Next);
    PagePrev = Prev; PageNext = Next; PageLabel = PageText;
    Prev->OnClicked.AddDynamic(this, &UDominoClubsWidget::PreviousPage);
    Next->OnClicked.AddDynamic(this, &UDominoClubsWidget::NextPage);
    Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);

    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
    Refresh();
}

void UDominoClubsWidget::Refresh()
{
    if (!Body) return;
    const bool bHasClub = Clubs && Clubs->GetHome().bHasClub;
    // A successful create/join lands on the new club; leaving returns to the intro.
    if (bHasClub && !bHadClub && View != EView::Home) { View = EView::Home; PageIndex = 0; }
    bHadClub = bHasClub;
    if (NameInput) NameInput->RemoveFromParent();
    if (SearchInput) SearchInput->RemoveFromParent();
    Body->ClearChildren();
    const FString Message = Clubs ? Clubs->GetMessage() : FString();
    Status->SetText(DominoText::Text(Message));
    Status->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    const bool bBusy = Clubs && Clubs->IsBusy();
    HeaderAction->SetIsEnabled(!bBusy);
    switch (View)
    {
    case EView::Home:
        Title->SetText(DominoText::Text(TEXT("Neighbourhood clubs")));
        HeaderAction->SetVisibility(ESlateVisibility::Visible);
        HeaderAction->Configure(this, bHasClub ? TEXT("browse") : TEXT("create_view"));
        HeaderActionLabel->SetText(DominoText::Text(bHasClub ? TEXT("Club table") : TEXT("Create a club")));
        if (bHasClub) BuildHome(); else BuildIntro();
        break;
    case EView::Browse:
        Title->SetText(DominoText::Text(TEXT("Weekly club war")));
        HeaderAction->SetVisibility(bHasClub ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        HeaderAction->Configure(this, TEXT("create_view"));
        HeaderActionLabel->SetText(DominoText::Text(TEXT("Create a club")));
        BuildBrowse();
        break;
    case EView::Memories:
        Title->SetText(DominoText::Text(TEXT("The cafe remembers")));
        HeaderAction->SetVisibility(ESlateVisibility::Collapsed);
        if (bHasClub) BuildMemories(); else { View = EView::Home; BuildIntro(); }
        break;
    case EView::Create:
        Title->SetText(DominoText::Text(TEXT("Create a club")));
        HeaderAction->SetVisibility(ESlateVisibility::Collapsed);
        BuildCreate();
        break;
    }
}

void UDominoClubsWidget::BuildIntro()
{
    using namespace DominoClubsUI;
    DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, 0, 1);
    auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
    Card->SetPadding(FMargin(20.f));
    Body->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
    auto* Heading = Label(TEXT("Play for your neighbourhood"), 24, DominoPresentationStyle::AntiqueGold);
    DominoPresentationStyle::BrandText(Heading, 24);
    Stack->AddChildToVerticalBox(Heading);
    Stack->AddChildToVerticalBox(Label(TEXT("Join a club from your city or open your own. Every finished online game earns points for your club. Each week the best clubs win cups and flags."),
        18, DominoPresentationStyle::TextMain))->SetPadding(FMargin(0.f, 8.f));
    Stack->AddChildToVerticalBox(Label(TEXT("Points: finished game 1 · win +2 · with a club-mate +1 · beat another club +1"),
        16, DominoPresentationStyle::TextDim));
    Stack->AddChildToVerticalBox(Label(TEXT("Small club? Fill the copper (25), silver (75) and golden (150) samovars every week."),
        16, DominoPresentationStyle::TextDim))->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
    if (Clubs && Clubs->GetHome().CooldownUntilMs > 0)
        Stack->AddChildToVerticalBox(Label(DominoText::String(TEXT("You can join a new club in")) + TEXT(" ")
            + DominoClubsProtocol::TimeLeft(Clubs->GetHome().CooldownUntilMs, FDateTime::UtcNow().ToUnixTimestamp() * 1000),
            16, DominoPresentationStyle::AntiqueGold, true))->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
    auto* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
    Body->AddChildToVerticalBox(Buttons);
    AddSlot(Buttons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Find a club"), TEXT("browse"), FString(), 0, NAME_None), 64.f), true, 0.f);
    AddSlot(Buttons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Create a club"), TEXT("create_view"), FString(), 1, NAME_None), 64.f), true, 12.f);
}

void UDominoClubsWidget::BuildHome()
{
    using namespace DominoClubsUI;
    using namespace DominoPresentationStyle;
    const FDominoClubHome& Home = Clubs->GetHome();
    const FDominoClubCard& Club = Home.Club;
    UPanelWidget* Left = nullptr; UPanelWidget* Right = nullptr;
    {
        auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NAME_None);
        auto* L = WidgetTree->ConstructWidget<UVerticalBox>(); auto* R = WidgetTree->ConstructWidget<UVerticalBox>();
        if (bPortrait) { Body->AddChildToVerticalBox(L); Body->AddChildToVerticalBox(R)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f)); }
        else
        {
            Body->AddChildToVerticalBox(Columns);
            auto* LS = Columns->AddChildToHorizontalBox(L); LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            auto* RS = Columns->AddChildToHorizontalBox(R); RS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); RS->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
        }
        Left = L; Right = R;
    }
    auto* LeftBox = Cast<UVerticalBox>(Left); auto* RightBox = Cast<UVerticalBox>(Right);

    // Banner: emblem, name, city and member count, motto.
    auto* Banner = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
    Banner->SetPadding(FMargin(14.f, 10.f));
    LeftBox->AddChildToVerticalBox(Banner)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* BannerRow = WidgetTree->ConstructWidget<UHorizontalBox>(); Banner->SetContent(BannerRow);
    AddSlot(BannerRow, Emblem(Club.Emblem, Club.Color, 64.f), false, 0.f);
    auto* Words = WidgetTree->ConstructWidget<UVerticalBox>(); AddSlot(BannerRow, Words, true, 14.f);
    auto* Name = Label(Club.Name, 24, Ivory, true); BrandText(Name, 24); DominoUi::SingleLine(Name);
    Words->AddChildToVerticalBox(Name);
    auto* Where = Label(DominoClubsUI::CityName(Club.City) + TEXT(" · ")
        + DominoText::Format(TEXT("%d/%d members"), Club.Members, Home.MaxMembers), 16, TextDim, true);
    DominoUi::SingleLine(Where); Words->AddChildToVerticalBox(Where);
    auto* Motto = Label(DominoClubsProtocol::MottoLabel(Club.Motto), 15, AntiqueGold); DominoUi::SingleLine(Motto);
    Words->AddChildToVerticalBox(Motto);

    // Standing chips.
    auto* Chips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NAME_None);
    LeftBox->AddChildToVerticalBox(Chips)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    AddSlot(Chips, DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(DominoText::Format(TEXT("#%d of %d clubs"), Home.Rank, Home.Clubs)),
        DominoUi::EChipTone::Gold, 15), false, 0.f);
    AddSlot(Chips, DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(DominoText::Format(TEXT("#%d in your city"), Home.CityRank)),
        DominoUi::EChipTone::Felt, 15));
    AddSlot(Chips, DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(DominoText::Format(TEXT("%d played this week"), Home.ActiveMembers)),
        DominoUi::EChipTone::Neutral, 15));

    // This week's war: points, samovar goals, time left.
    auto* Week = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
    Week->SetPadding(FMargin(14.f, 10.f));
    LeftBox->AddChildToVerticalBox(Week)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* WeekStack = WidgetTree->ConstructWidget<UVerticalBox>(); Week->SetContent(WeekStack);
    auto* WeekTop = WidgetTree->ConstructWidget<UHorizontalBox>(); WeekStack->AddChildToVerticalBox(WeekTop);
    auto* Points = Label(DominoText::Format(TEXT("This week: %d points"), Club.WeekPoints), 22, Ivory, true);
    BrandText(Points, 22); AddSlot(WeekTop, Points, true, 0.f);
    const int64 NowMs = FDateTime::UtcNow().ToUnixTimestamp() * 1000;
    AddSlot(WeekTop, Label(DominoClubsProtocol::TimeLeft(Home.WeekEndsAtMs, NowMs), 15, TextDim, true));
    const int32 Next = DominoClubsProtocol::NextGoal(Home.Goals, Club.WeekPoints);
    WeekStack->AddChildToVerticalBox(Label(Next > 0
        ? DominoText::Format(TEXT("Next samovar at %d points: %d to go"), Next, Next - Club.WeekPoints)
        : DominoText::String(TEXT("Every samovar is full this week!")), 16, TextMain, true))->SetPadding(FMargin(0.f, 4.f));
    auto* Samovars = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NAME_None);
    WeekStack->AddChildToVerticalBox(Samovars);
    static const TCHAR* SamovarKinds[] = { TEXT("samovar_1"), TEXT("samovar_2"), TEXT("samovar_3") };
    for (int32 Index = 0; Index < Home.Goals.Num() && Index < 3; ++Index)
    {
        const bool bReached = Club.WeekPoints >= Home.Goals[Index];
        AddSlot(Samovars, DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(
            DominoText::String(DominoClubsProtocol::TrophyLabel(SamovarKinds[Index])) + FString::Printf(TEXT(" %d"), Home.Goals[Index])),
            bReached ? DominoUi::EChipTone::Gold : DominoUi::EChipTone::Neutral, 14), false, Index ? 6.f : 0.f);
    }

    // Trophy shelf and last week.
    const FDominoClubTrophies& T = Club.Trophies;
    auto* Shelf = Label(DominoText::Format(TEXT("Cups %d/%d/%d · city flags %d · samovars %d · full tables %d"),
        T.Gold, T.Silver, T.Bronze, T.City, T.Samovar, T.FullTable), 16, TextMain, true);
    LeftBox->AddChildToVerticalBox(Shelf);
    FString Last = DominoText::Format(TEXT("Last week: %d points"), Home.LastWeekPoints);
    for (const FString& Kind : Home.LastWeekTrophies)
    {
        const FString Trophy = DominoClubsProtocol::TrophyLabel(Kind);
        if (!Trophy.IsEmpty()) Last += TEXT(" · ") + DominoText::String(Trophy);
    }
    auto* LastText = Label(Last, 15, TextDim, true); DominoUi::SingleLine(LastText);
    LeftBox->AddChildToVerticalBox(LastText)->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
    auto* Rules = Label(TEXT("Points: finished game 1 · win +2 · with a club-mate +1 · beat another club +1"), 14, TextDim);
    LeftBox->AddChildToVerticalBox(Rules)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* HomeButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
    LeftBox->AddChildToVerticalBox(HomeButtons)->SetHorizontalAlignment(HAlign_Left);
    AddSlot(HomeButtons, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("The cafe remembers"), TEXT("memories"), FString(), 1,
        NAME_None)), false, 0.f);
    auto* LeaveBox = DominoUi::TouchTarget(*WidgetTree, MakeAction(bConfirmLeave ? TEXT("Tap again to leave the club") : TEXT("Leave club"),
        TEXT("leave"), FString(), bConfirmLeave ? 3 : 2, NAME_None));
    AddSlot(HomeButtons, LeaveBox, false, 8.f);

    // Members, paged; the head can remove members with a confirming second tap.
    RightBox->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, FText::AsCultureInvariant(
        DominoText::Format(TEXT("Members %d/%d"), Club.Members, Home.MaxMembers)), bPortrait))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    const int32 PerPage = bPortrait ? 5 : 6;
    DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, Home.Members.Num(), PerPage);
    for (int32 Index = PageIndex * PerPage; Index < Home.Members.Num() && Index < (PageIndex + 1) * PerPage; ++Index)
    {
        const FDominoClubMember& Member = Home.Members[Index];
        auto* Row = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
        Row->SetPadding(FMargin(12.f, 4.f));
        RightBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Row->SetContent(Line);
        auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetMinDesiredHeight(52.f);
        AddSlot(Line, Size, false, 0.f);
        AddSlot(Line, Label(FString::Printf(TEXT("%d."), Index + 1), 17, TextDim, true), false, 0.f);
        auto* MemberName = Label(Member.Name, 19, Member.bMe ? AntiqueGold : Ivory, true); DominoUi::SingleLine(MemberName);
        AddSlot(Line, MemberName, true);
        if (Member.bOwner) AddSlot(Line, DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Club head")), DominoUi::EChipTone::Gold, 13));
        AddSlot(Line, Label(DominoText::Format(TEXT("%d pts"), Member.WeekPoints), 17, TextMain, true));
        if (Home.bOwner && !Member.bMe)
        {
            const bool bConfirm = PendingKick == Member.UserId;
            AddSlot(Line, DominoUi::TouchTarget(*WidgetTree, MakeAction(bConfirm ? TEXT("Sure?") : TEXT("Remove"), TEXT("kick"),
                Member.UserId, bConfirm ? 3 : 2, NAME_None), 48.f));
        }
    }
}

void UDominoClubsWidget::BuildMemories()
{
    using namespace DominoClubsUI;
    using namespace DominoPresentationStyle;
    const FDominoClubMemories& M = Clubs->GetMemories();
    DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, 0, 1);
    if (!M.bValid)
    {
        Body->AddChildToVerticalBox(Label(Clubs->IsBusy() ? TEXT("Dusting off the souvenirs...") : TEXT("Souvenirs could not be loaded."), 20, TextDim));
        return;
    }
    UVerticalBox* LeftBox = WidgetTree->ConstructWidget<UVerticalBox>();
    UVerticalBox* RightBox = WidgetTree->ConstructWidget<UVerticalBox>();
    if (bPortrait) { Body->AddChildToVerticalBox(LeftBox); Body->AddChildToVerticalBox(RightBox)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f)); }
    else
    {
        auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(); Body->AddChildToVerticalBox(Columns);
        Columns->AddChildToHorizontalBox(LeftBox)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* RS = Columns->AddChildToHorizontalBox(RightBox); RS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); RS->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
    }

    // Brass plaque on the chair of the member who sat at the club's tables most often.
    auto* Plaque = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
    Plaque->SetPadding(FMargin(14.f, 10.f));
    LeftBox->AddChildToVerticalBox(Plaque)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* PlaqueStack = WidgetTree->ConstructWidget<UVerticalBox>(); Plaque->SetContent(PlaqueStack);
    PlaqueStack->AddChildToVerticalBox(Label(TEXT("Plaque on the favourite chair"), 15, AntiqueGold));
    auto* PlaqueName = Label(M.bHasPlaque ? M.PlaqueName : DominoText::String(TEXT("This chair is still waiting for its regular")),
        M.bHasPlaque ? 24 : 18, Ivory, true);
    if (M.bHasPlaque) BrandText(PlaqueName, 24);
    DominoUi::SingleLine(PlaqueName);
    PlaqueStack->AddChildToVerticalBox(PlaqueName);
    if (M.bHasPlaque) PlaqueStack->AddChildToVerticalBox(Label(DominoText::Format(TEXT("%d games for the club"), M.PlaqueGames), 16, TextDim, true));
    LeftBox->AddChildToVerticalBox(Label(DominoText::Format(TEXT("Club matches: %d · wins: %d"), M.Matches, M.Wins), 17, TextMain, true))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

    // Framed scores: the latest memorable wins.
    LeftBox->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("Framed on the wall")), bPortrait))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    if (M.Frames.IsEmpty())
        LeftBox->AddChildToVerticalBox(Label(TEXT("Win with a club-mate or beat another club to hang the first frame."), 16, TextDim));
    for (const FDominoClubMemoryFrame& Frame : M.Frames)
    {
        auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
        Card->SetPadding(FMargin(12.f, 6.f));
        LeftBox->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
        FString Line = FString::Join(Frame.Winners, TEXT(", "));
        if (!Frame.Opponents.IsEmpty()) Line += TEXT("  ›  ") + FString::Join(Frame.Opponents, TEXT(", "));
        auto* Who = Label(Line, 18, Ivory, true); DominoUi::SingleLine(Who); Stack->AddChildToVerticalBox(Who);
        const FString When = Frame.AtMs > 0 ? FDateTime::FromUnixTimestamp(Frame.AtMs / 1000).ToString(TEXT("%d.%m.%Y")) : FString();
        Stack->AddChildToVerticalBox(Label(DominoText::String(TEXT("Won")) + (When.IsEmpty() ? FString() : TEXT(" · ") + When), 14, TextDim, true));
    }

    // Trophy wall: every cup, flag and samovar with its week.
    RightBox->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("Trophy wall")), bPortrait))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    if (M.Trophies.IsEmpty())
        RightBox->AddChildToVerticalBox(Label(TEXT("The shelf is empty for now. Weekly trophies land here every Monday."), 16, TextDim));
    for (const FDominoClubMemoryTrophy& Trophy : M.Trophies)
    {
        auto* Row = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
        Row->SetPadding(FMargin(12.f, 4.f));
        RightBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Row->SetContent(Line);
        const bool bCup = Trophy.Kind == TEXT("gold") || Trophy.Kind == TEXT("silver") || Trophy.Kind == TEXT("bronze") || Trophy.Kind == TEXT("city");
        FString Caption = DominoText::String(DominoClubsProtocol::TrophyLabel(Trophy.Kind));
        if (!Trophy.Name.IsEmpty()) Caption += TEXT(": ") + Trophy.Name;
        auto* What = Label(Caption, 17, bCup ? AntiqueGold : Ivory, true); DominoUi::SingleLine(What);
        AddSlot(Line, What, true, 0.f);
        AddSlot(Line, Label(DominoClubsProtocol::ShortDate(Trophy.WeekStart), 14, TextDim, true));
    }
}

void UDominoClubsWidget::BuildBrowse()
{
    using namespace DominoClubsUI;
    using namespace DominoPresentationStyle;
    const auto& Cities = DominoClubsProtocol::CityKeys();
    const FString FilterName = FilterCity < 0 ? DominoText::String(TEXT("All cities"))
        : DominoClubsUI::CityName(Cities[FilterCity]);
    auto* Filters = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NAME_None);
    Body->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    AddSlot(Filters, DominoUi::TouchTarget(*WidgetTree, SearchInput), true, 0.f);
    AddSlot(Filters, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Look up"), TEXT("search"), FString(), 1, NAME_None)));
    auto* CityRow = Cycler(TEXT("City"), FilterName, TEXT("filter_city"), NAME_None);
    Body->AddChildToVerticalBox(CityRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

    const TArray<FDominoClubCard>& List = Clubs ? Clubs->GetList() : TArray<FDominoClubCard>();
    const int32 PerPage = bPortrait ? 8 : 4;
    DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, List.Num(), PerPage);
    if (List.Num() == 0)
        Body->AddChildToVerticalBox(Label(Clubs && Clubs->IsBusy() ? TEXT("Loading clubs…")
            : TEXT("No clubs here yet. Be the first to open one!"), 18, TextDim));
    const FDominoClubHome* Home = Clubs ? &Clubs->GetHome() : nullptr;
    for (int32 Index = PageIndex * PerPage; Index < List.Num() && Index < (PageIndex + 1) * PerPage; ++Index)
    {
        const FDominoClubCard& Club = List[Index];
        auto* Row = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
        Row->SetPadding(FMargin(12.f, 6.f));
        Body->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Row->SetContent(Line);
        auto* Place = Label(FString::Printf(TEXT("#%d"), Club.Rank), 20, Club.Rank <= 3 ? AntiqueGold : TextDim, true);
        auto* PlaceBox = WidgetTree->ConstructWidget<USizeBox>(); PlaceBox->SetWidthOverride(52.f); PlaceBox->SetContent(Place);
        AddSlot(Line, PlaceBox, false, 0.f);
        AddSlot(Line, Emblem(Club.Emblem, Club.Color, 48.f));
        auto* Words = WidgetTree->ConstructWidget<UVerticalBox>(); AddSlot(Line, Words, true, 12.f);
        auto* Name = Label(Club.Name, 20, Ivory, true); DominoUi::SingleLine(Name); Words->AddChildToVerticalBox(Name);
        auto* Detail = Label(DominoClubsUI::CityName(Club.City) + TEXT(" · ")
            + DominoText::Format(TEXT("%d/%d members"), Club.Members, Home ? Home->MaxMembers : 30)
            + TEXT(" · ") + DominoText::Format(TEXT("%d pts"), Club.WeekPoints)
            + (Club.Trophies.Total() > 0 ? TEXT(" · ") + DominoText::Format(TEXT("%d trophies"), Club.Trophies.Total()) : FString()),
            15, TextDim, true);
        DominoUi::SingleLine(Detail); Words->AddChildToVerticalBox(Detail);
        const bool bMine = Home && Home->bHasClub && Home->Club.Id == Club.Id;
        if (bMine) AddSlot(Line, DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Your club")), DominoUi::EChipTone::Gold, 14));
        else if (Home && !Home->bHasClub && Club.Members < Home->MaxMembers)
            AddSlot(Line, DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Join"), TEXT("join"), Club.Id, 0,
                NAME_None), 52.f));
        else if (Home && Club.Members >= Home->MaxMembers)
            AddSlot(Line, DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Full")), DominoUi::EChipTone::Neutral, 14));
    }
}

void UDominoClubsWidget::BuildCreate()
{
    using namespace DominoClubsUI;
    using namespace DominoPresentationStyle;
    DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, 0, 1);
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NAME_None);
    Body->AddChildToVerticalBox(Columns);
    auto* Form = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* FormSlot = Columns->AddChildToHorizontalBox(Form); FormSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Form->AddChildToVerticalBox(NameRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* NameHeading = Label(TEXT("Name"), 17, TextDim);
    auto* HeadingBox = WidgetTree->ConstructWidget<USizeBox>(); HeadingBox->SetWidthOverride(bPortrait ? 150.f : 170.f);
    HeadingBox->SetContent(NameHeading);
    AddSlot(NameRow, HeadingBox, false, 0.f);
    AddSlot(NameRow, DominoUi::TouchTarget(*WidgetTree, NameInput), true);
    const auto& Cities = DominoClubsProtocol::CityKeys();
    Form->AddChildToVerticalBox(Cycler(TEXT("City"), DominoClubsUI::CityName(Cities[FormCity]),
        TEXT("form_city"), NAME_None))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    Form->AddChildToVerticalBox(Cycler(TEXT("Emblem"), FString::Printf(TEXT("%d / %d"), FormEmblem + 1, DominoClubsProtocol::EmblemCount),
        TEXT("form_emblem"), NAME_None))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    Form->AddChildToVerticalBox(Cycler(TEXT("Banner colour"), DominoText::String(ColorNames[FormColor]),
        TEXT("form_color"), NAME_None))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    Form->AddChildToVerticalBox(Cycler(TEXT("Motto"), DominoText::String(DominoClubsProtocol::MottoLabel(FormMotto)),
        TEXT("form_motto"), NAME_None))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    Form->AddChildToVerticalBox(Label(TEXT("Free to open. Clubs show only cosmetic cups and flags."), 15, TextDim))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    Form->AddChildToVerticalBox(DominoUi::TouchTarget(*WidgetTree, MakeAction(TEXT("Open the club"), TEXT("create"), FString(), 0,
        NAME_None), 64.f));

    // Live banner preview beside (landscape) or above the button (portrait).
    auto* Preview = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, NAME_None);
    Preview->SetPadding(FMargin(16.f));
    auto* PreviewStack = WidgetTree->ConstructWidget<UVerticalBox>(); Preview->SetContent(PreviewStack);
    PreviewStack->AddChildToVerticalBox(Emblem(FormEmblem, FormColor, bPortrait ? 72.f : 112.f))->SetHorizontalAlignment(HAlign_Center);
    const FString Draft = DominoClubsProtocol::NormalizeName(NameInput->GetText().ToString());
    auto* PreviewName = Label(Draft.IsEmpty() ? DominoText::String(TEXT("Your club")) : Draft, 22, Ivory, true);
    PreviewName->SetJustification(ETextJustify::Center); DominoUi::SingleLine(PreviewName);
    PreviewStack->AddChildToVerticalBox(PreviewName)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
    auto* PreviewMotto = Label(DominoClubsProtocol::MottoLabel(FormMotto), 15, AntiqueGold);
    PreviewMotto->SetJustification(ETextJustify::Center);
    PreviewStack->AddChildToVerticalBox(PreviewMotto);
    if (bPortrait) Body->InsertChildAt(0, Preview);
    else
    {
        auto* PreviewSlot = Columns->AddChildToHorizontalBox(Preview);
        PreviewSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f)); PreviewSlot->SetVerticalAlignment(VAlign_Top);
    }
    if (bPortrait) if (auto* PreviewVSlot = Cast<UVerticalBoxSlot>(Preview->Slot)) PreviewVSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
}

void UDominoClubsWidget::Act(const FString& Action, const FString& Payload)
{
    using namespace DominoClubsUI;
    const int32 Step = FCString::Atoi(*Payload);
    if (Action != TEXT("kick")) PendingKick.Empty();
    if (Action != TEXT("leave")) bConfirmLeave = false;
    if (Action == TEXT("back"))
    {
        if (View == EView::Home) { Close(); return; }
        View = EView::Home; PageIndex = 0;
        if (Clubs) Clubs->ClearMessage();
    }
    else if (Action == TEXT("browse"))
    {
        View = EView::Browse; PageIndex = 0;
        if (Clubs) { Clubs->ClearMessage(); Clubs->LoadList(FilterCity < 0 ? FString() : DominoClubsProtocol::CityKeys()[FilterCity], SearchInput->GetText().ToString()); }
    }
    else if (Action == TEXT("memories"))
    {
        View = EView::Memories; PageIndex = 0;
        if (Clubs) { Clubs->ClearMessage(); Clubs->LoadMemories(); }
    }
    else if (Action == TEXT("create_view")) { View = EView::Create; PageIndex = 0; if (Clubs) Clubs->ClearMessage(); }
    else if (Action == TEXT("filter_city") || Action == TEXT("search"))
    {
        if (Action == TEXT("filter_city")) FilterCity = Wrap(FilterCity + 1 + Step, DominoClubsProtocol::CityKeys().Num() + 1) - 1;
        PageIndex = 0;
        if (Clubs) Clubs->LoadList(FilterCity < 0 ? FString() : DominoClubsProtocol::CityKeys()[FilterCity], SearchInput->GetText().ToString());
    }
    else if (Action == TEXT("join")) { if (Clubs) Clubs->Join(Payload); }
    else if (Action == TEXT("form_city")) FormCity = Wrap(FormCity + Step, DominoClubsProtocol::CityKeys().Num());
    else if (Action == TEXT("form_emblem")) FormEmblem = Wrap(FormEmblem + Step, DominoClubsProtocol::EmblemCount);
    else if (Action == TEXT("form_color")) FormColor = Wrap(FormColor + Step, DominoClubsProtocol::ColorCount);
    else if (Action == TEXT("form_motto")) FormMotto = Wrap(FormMotto + Step, DominoClubsProtocol::MottoCount);
    else if (Action == TEXT("create"))
    {
        if (Clubs) Clubs->Create(NameInput->GetText().ToString(), DominoClubsProtocol::CityKeys()[FormCity], FormEmblem, FormColor, FormMotto);
    }
    else if (Action == TEXT("kick"))
    {
        if (PendingKick == Payload) { PendingKick.Empty(); if (Clubs) Clubs->Kick(Payload); }
        else PendingKick = Payload;
    }
    else if (Action == TEXT("leave"))
    {
        if (bConfirmLeave) { bConfirmLeave = false; if (Clubs) Clubs->Leave(); }
        else bConfirmLeave = true;
    }
    Refresh();
}

void UDominoClubsWidget::SearchCommitted(const FText&, ETextCommit::Type Commit)
{
    if (Commit == ETextCommit::OnEnter) Act(TEXT("search"));
}

void UDominoClubsWidget::PreviousPage() { PageIndex = FMath::Max(0, PageIndex - 1); Refresh(); }
void UDominoClubsWidget::NextPage() { ++PageIndex; Refresh(); }

void UDominoClubsWidget::Close()
{
    if (Clubs) Clubs->HideClubs();
    RemoveFromParent();
}

FReply UDominoClubsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
    {
        Act(TEXT("back"));
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominoClubsWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const FVector2D Size = Geometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
}

void UDominoClubsWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || LastViewport == Viewport) return;
    LastViewport = Viewport;
    const bool bNewPortrait = Viewport.Y > Viewport.X;
    const bool bChanged = bPortrait != bNewPortrait;
    bPortrait = bNewPortrait;
    DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f);
    DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
    LayoutPanel->SetPadding(FMargin(bPortrait ? 20.f : 24.f));
    if (bChanged) { PageIndex = 0; Refresh(); }
}
