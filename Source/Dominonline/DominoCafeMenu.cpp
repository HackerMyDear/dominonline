#include "DominoMainMenuWidget.h"
#include "DominoNewsCardWidget.h"
#include "DominoBranding.h"
#include "DominonlineAccountWidget.h"
#include "DominoText.h"
#include "DominoStitchBackdrop.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/BackgroundBlur.h"
#include "Components/ButtonSlot.h"
#include "Components/BorderSlot.h"
#include "Engine/Texture2D.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "DominoGlass.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "DominoMobilePresentation.h"
#include "DominoComputerLevels.h"
#include "DominoSeasonalEvents.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Components/ScaleBox.h"

namespace
{
    // Pass 2: the lounge names stay for readability but resolve to the shared glass tokens.
    const FLinearColor LoungeWalnut = DominoPresentationStyle::SurfaceRaised;
    const FLinearColor LoungeEmerald = DominoPresentationStyle::Felt;
    const FLinearColor LoungeBronze = DominoPresentationStyle::GoldDeep;
    const FLinearColor LoungeGold = DominoPresentationStyle::Gold;
    const FLinearColor LoungeIvory = DominoPresentationStyle::TextMain;
    void LoungeButton(UButton* Widget, bool bPrimary = false, bool bUtility = false)
    {
        // Settings rows and utility buttons read as glass tiles; the primary stays solid gold.
        if (bPrimary) DominoPresentationStyle::Button(Widget, true);
        else DominoUi::StyleTile(Widget, false);
        if (!bPrimary)
        {
            FButtonStyle Style = Widget->GetStyle();
            Style.SetNormalPadding(FMargin(14.f, 10.f)); Style.SetPressedPadding(FMargin(14.f, 11.f, 14.f, 9.f));
            Widget->SetStyle(Style);
        }
        DominoUiMotion::AttachPress(Widget);
    }
}

void UDominoMainMenuWidget::BuildCafeWidgetTree()
{
    using namespace DominoPresentationStyle;
    bCafeLayout = true;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
    CafeCanvas = Canvas;
    CafeDesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto Place = [&](UWidget* Widget, FVector2D Position, FVector2D Size)
    {
        UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
        Slot->SetPosition(Position); Slot->SetSize(Size);
    };
    auto* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CafeBackdropTint"));
    Backdrop->SetBrushColor(MenuTint);
    Backdrop->SetPadding(FMargin(0));
    {
        // Pass 2: a very slow warm glow drifts under the scrim so the menu never looks frozen.
        auto* BackdropLayers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CafeBackdropLayers"));
        auto* Glow = WidgetTree->ConstructWidget<UDominoAmbientGlow>(UDominoAmbientGlow::StaticClass(), TEXT("CafeAmbientGlow"));
        auto* GlowSlot = BackdropLayers->AddChildToOverlay(Glow);
        GlowSlot->SetHorizontalAlignment(HAlign_Fill); GlowSlot->SetVerticalAlignment(VAlign_Fill);
        auto* Scrim = BackdropLayers->AddChildToOverlay(WidgetTree->ConstructWidget<UDominoStitchBackdrop>());
        Scrim->SetHorizontalAlignment(HAlign_Fill); Scrim->SetVerticalAlignment(VAlign_Fill);
        Backdrop->SetContent(BackdropLayers);
    }
    Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(Backdrop, FVector2D::ZeroVector, FVector2D(1280,720));
    auto Label = [&](const TCHAR* Caption, int32 Size, FLinearColor Tint)
    {
        auto* Result = WidgetTree->ConstructWidget<UTextBlock>();
        Text(Result, Size, Tint); Result->SetText(DominoText::Text(Caption));
        Result->SetAutoWrapText(true); return Result;
    };
    auto Icon = [&](EDominoPresentationGlyph Glyph, float Size=40.f)
    {
        auto* Result = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Result->Configure(Glyph,Size); Result->SetVisibility(ESlateVisibility::HitTestInvisible); return Result;
    };
    CafeLogoBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("CafeLogo"));
    CafeLogoBorder->SetBrushColor(FLinearColor::Transparent);
    CafeLogoBorder->SetPadding(FMargin(12.f,6.f));
    Place(CafeLogoBorder,{24,8},{1232,104});
    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>(); CafeLogoBorder->SetContent(Header);
    auto* LogoSize = WidgetTree->ConstructWidget<USizeBox>(); LogoSize->SetWidthOverride(88); LogoSize->SetHeightOverride(88);
    auto* Logo = WidgetTree->ConstructWidget<UImage>();
    BrandLogoImage = Logo;
    RefreshBrandLogo();
    LogoSize->SetContent(Logo); Header->AddChildToHorizontalBox(LogoSize)->SetVerticalAlignment(VAlign_Center);
    auto* Brand = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* BrandSlot=Header->AddChildToHorizontalBox(Brand); BrandSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    BrandSlot->SetVerticalAlignment(VAlign_Center); BrandSlot->SetPadding(FMargin(12,0));
    CafeWordmark=Label(TEXT("DOMINONLINE"),32,LoungeGold); BrandText(CafeWordmark,32);
    Brand->AddChildToVerticalBox(CafeWordmark);
    // Bright text with a soft shadow keeps the subtitle readable over the lit cafe photo.
    auto* BrandSubtitle=Label(TEXT("AZƏRBAYCAN DOMİNOSU"),20,TextMain.CopyWithNewOpacity(.92f));
    BrandSubtitle->SetShadowOffset(FVector2D(1.f,1.5f)); BrandSubtitle->SetShadowColorAndOpacity(FLinearColor(0.f,0.f,0.f,.75f));
    Brand->AddChildToVerticalBox(BrandSubtitle);
    SeasonalGreeting=Label(TEXT(""),16,LoungeGold);
    SeasonalGreeting->SetAutoWrapText(false);
    SeasonRibbonButton=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("SeasonRibbon"));
    {
        FButtonStyle Style; Style.SetNormal(FSlateNoResource());
        Style.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f,1.f,1.f,.06f),10.f));
        Style.SetPressed(FSlateRoundedBoxBrush(FLinearColor(1.f,1.f,1.f,.10f),10.f));
        Style.SetNormalPadding(FMargin(0)); Style.SetPressedPadding(FMargin(0));
        SeasonRibbonButton->SetStyle(Style);
    }
    SeasonRibbonButton->SetContent(SeasonalGreeting);
    if(auto* RibbonSlot=Cast<UButtonSlot>(SeasonalGreeting->Slot)){RibbonSlot->SetPadding(FMargin(0));RibbonSlot->SetHorizontalAlignment(HAlign_Left);}
    SeasonRibbonButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleSeasonRibbonClicked);
    Brand->AddChildToVerticalBox(SeasonRibbonButton)->SetHorizontalAlignment(HAlign_Left);
    NextSeasonRibbonRefresh=0.;
    RefreshSeasonRibbon();
    auto* GuestSettings = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HeaderSettings"));
    LoungeButton(GuestSettings);
    {
        FButtonStyle Style = GuestSettings->GetStyle();
        Style.SetNormal(FSlateRoundedBoxBrush(GlassRaised, 48.f, HairlineStrong, 1.f));
        Style.SetHovered(FSlateRoundedBoxBrush(GlassHover, 48.f, Mint.CopyWithNewOpacity(.6f), 1.5f));
        Style.SetPressed(FSlateRoundedBoxBrush(GlassPressed, 48.f, Mint.CopyWithNewOpacity(.8f), 1.5f));
        GuestSettings->SetStyle(Style);
    }
    GuestSettings->SetContent(Icon(EDominoPresentationGlyph::Settings, 32));
    GuestSettings->SetToolTipText(DominoText::Text(TEXT("AYARLAR")));
    GuestSettings->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSettingsClicked);
    auto* GuestSettingsSize = WidgetTree->ConstructWidget<USizeBox>();
    GuestSettingsSize->SetWidthOverride(96);
    GuestSettingsSize->SetHeightOverride(96);
    GuestSettingsSize->SetContent(GuestSettings);
    Header->AddChildToHorizontalBox(GuestSettingsSize)->SetPadding(FMargin(3, 0, 240, 0));

    // Admin announcement + inbox card. It collapses with no content, leaving the layout unchanged.
    CafeNewsCard=CreateWidget<UDominoNewsCardWidget>(this,UDominoNewsCardWidget::StaticClass());
    if(CafeNewsCard){CafeNewsCard->SetVisibility(ESlateVisibility::Collapsed);Place(CafeNewsCard,{24,340},{386,190});}

    CafeActionsBorder=WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("CafeActions"));
    CafeActionsBorder->SetBrushColor(FLinearColor::Transparent); CafeActionsBorder->SetPadding(FMargin(0));
    Place(CafeActionsBorder,{430,266},{826,330});
    ActionList=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("ActionList")); CafeActionsBorder->SetContent(ActionList);
    auto* HomeScroll=WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("StitchHomeScroll"));
    ScrollContent(HomeScroll); HomeScroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
    ActionList->AddChildToVerticalBox(HomeScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CafeActionWrap=WidgetTree->ConstructWidget<UWrapBox>(); CafeActionWrap->SetExplicitWrapSize(true); CafeActionWrap->SetWrapSize(816);
    HomeScroll->AddChild(CafeActionWrap);
    CafeActionLeadSpacer=WidgetTree->ConstructWidget<USizeBox>(); CafeActionLeadSpacer->SetVisibility(ESlateVisibility::Collapsed);
    CafePrimaryBorder=WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("PrimaryPlayCard"));
    CafePrimaryBorder->SetBrushColor(FLinearColor::Transparent); CafePrimaryBorder->SetPadding(FMargin(0));
    Place(CafePrimaryBorder,{430,122},{826,232});
    auto Action=[&](FName Name,const TCHAR* Caption,const TCHAR* Hint,EDominoPresentationGlyph Glyph,bool Primary=false)
    {
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);
        if (Primary) RaisedGlassButton(B, LoungeGold, true); else DominoUi::StyleTile(B, false);
        DominoUiMotion::AttachPress(B);
        auto* Copy=WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Title=Label(Caption,Primary?30:22,Primary?OnGold:Ivory);
        BrandText(Title,Primary?30:22);
        Title->SetColorAndOpacity(Primary?OnGold:Ivory);
        if (Primary) Title->SetWrapTextAt(220.f);
        auto* SymbolSize=WidgetTree->ConstructWidget<USizeBox>();SymbolSize->SetWidthOverride(Primary?40:52);SymbolSize->SetHeightOverride(Primary?40:52);
        auto* Symbol=Icon(Glyph,Primary?40.f:28.f);if(Primary)Symbol->Configure(Glyph,40,OnGold);
        if (Primary) SymbolSize->SetContent(Symbol);
        else
        {
            // Icons sit in a small glass disc, the same treatment as list rows.
            auto* Disc=WidgetTree->ConstructWidget<UBorder>();
            Disc->SetBrush(FSlateRoundedBoxBrush(FLinearColor(1.f,1.f,1.f,.07f),26.f,Hairline,1.f)); Disc->SetBrushColor(FLinearColor::White);
            Disc->SetHorizontalAlignment(HAlign_Center); Disc->SetVerticalAlignment(VAlign_Center); Disc->SetPadding(FMargin(0));
            Disc->SetVisibility(ESlateVisibility::HitTestInvisible); Disc->SetContent(Symbol); SymbolSize->SetContent(Disc);
        }
        auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();B->SetContent(Row);
        auto* SymbolSlot=Row->AddChildToHorizontalBox(SymbolSize);SymbolSlot->SetVerticalAlignment(VAlign_Center);SymbolSlot->SetPadding(FMargin(0,0,12,0));
        auto* TextSlot = Row->AddChildToHorizontalBox(Copy);
        TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        TextSlot->SetVerticalAlignment(VAlign_Center);
        Copy->AddChildToVerticalBox(Title);
        if (Hint)
        {
            auto* Subtitle = Label(Hint, 15, OnGold.CopyWithNewOpacity(.74f));
            Subtitle->SetWrapTextAt(220.f);
            Copy->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(0,4,0,0));
        }
        if(auto* ContentSlot=Cast<UButtonSlot>(B->GetContent()->Slot)){ContentSlot->SetHorizontalAlignment(HAlign_Fill);ContentSlot->SetVerticalAlignment(VAlign_Center);}
        if (Primary)
        {
            UWidget* CopyContent = B->GetContent();
            B->ClearChildren();
            auto* Layers = WidgetTree->ConstructWidget<UOverlay>();
            auto* Gradient = WidgetTree->ConstructWidget<UDominoStitchBackdrop>(UDominoStitchBackdrop::StaticClass(), TEXT("PlayAmberGradient"));
            Gradient->UseGoldGradient(); Gradient->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* GradientSlot = Layers->AddChildToOverlay(Gradient);
            GradientSlot->SetHorizontalAlignment(HAlign_Fill); GradientSlot->SetVerticalAlignment(VAlign_Fill);
            // A light band sweeps across the gold every few seconds: the one moving thing on the home screen.
            auto* Shine = WidgetTree->ConstructWidget<UDominoGlassShine>(UDominoGlassShine::StaticClass(), TEXT("PlayShine"));
            auto* ShineSlot = Layers->AddChildToOverlay(Shine);
            ShineSlot->SetHorizontalAlignment(HAlign_Fill); ShineSlot->SetVerticalAlignment(VAlign_Fill);
            auto* CopySlot = Layers->AddChildToOverlay(CopyContent);
            CopySlot->SetHorizontalAlignment(HAlign_Fill); CopySlot->SetVerticalAlignment(VAlign_Center); CopySlot->SetPadding(FMargin(24,12));
            B->SetContent(Layers);
            auto Style=B->GetStyle();
            Style.SetNormal(FSlateRoundedBoxBrush(LoungeGold,RadiusButton));
            Style.SetHovered(FSlateRoundedBoxBrush(GoldGlow,RadiusButton));
            Style.SetPressed(FSlateRoundedBoxBrush(LoungeBronze,RadiusButton));
            Style.SetNormalPadding(FMargin(0)); Style.SetPressedPadding(FMargin(0,2,0,0)); B->SetStyle(Style);
            auto* ContentSlot=Cast<UButtonSlot>(Layers->Slot);
            ContentSlot->SetPadding(FMargin(0.f));
            ContentSlot->SetHorizontalAlignment(HAlign_Fill); ContentSlot->SetVerticalAlignment(VAlign_Fill);
        }
        auto* Size=WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(Primary?826:270); Size->SetHeightOverride(Primary?128:112); Size->SetContent(B);
        if(Primary){CafePrimaryButton=B;CafePrimaryActionSize=Size;CafePrimaryBorder->SetContent(Size);Size->SetRenderTransformPivot({.5f,.5f});}
        else{CafeActionSizes.Add(Size);CafeActionWrap->AddChildToWrapBox(Size)->SetPadding(FMargin(4,6));}
        return B;
    };
    ComputerActionButton=Action(TEXT("Play"),TEXT("OYNA"),TEXT("Kompüter, onlayn, LAN"),EDominoPresentationGlyph::Domino,true);
    ComputerActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandlePlayClicked);
    {
        // Wave 4 (G14): Large "Quick Play" button alongside primary Play card without altering CafeActionSizes count.
        auto* PrimaryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PrimaryActionRow"));
        CafePrimaryBorder->ClearChildren();
        CafePrimaryModesSize = WidgetTree->ConstructWidget<USizeBox>();
        // Two rows of two: wide enough on a phone that every caption fits inside its button.
        auto* PrimaryGrid = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PrimaryModesGrid"));
        auto* SecondRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SecondaryActionRow"));
        PrimaryGrid->AddChildToVerticalBox(PrimaryRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
        PrimaryGrid->AddChildToVerticalBox(SecondRow);
        CafePrimaryModesSize->SetContent(PrimaryGrid);
        CafePrimaryBorder->SetContent(CafePrimaryModesSize);
        CafePrimaryActionSize->SetWidthOverride(270.f);
        auto* PlaySlot = PrimaryRow->AddChildToHorizontalBox(CafePrimaryActionSize);
        PlaySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        PlaySlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));

        // Mode cards share one shape: an icon, a title and one quiet line underneath.
        auto ModeCard = [&](UButton* Button, EDominoPresentationGlyph Glyph, const TCHAR* Caption, const TCHAR* Hint, UTextBlock*& OutTitle)
        {
            DominoUi::StyleTile(Button, false);
            DominoUiMotion::AttachPress(Button);
            auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
            auto* GlyphSize = WidgetTree->ConstructWidget<USizeBox>(); GlyphSize->SetWidthOverride(40); GlyphSize->SetHeightOverride(40);
            GlyphSize->SetContent(Icon(Glyph, 36.f));
            Row->AddChildToHorizontalBox(GlyphSize)->SetVerticalAlignment(VAlign_Center);
            auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
            auto* CopySlot = Row->AddChildToHorizontalBox(Copy);
            CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CopySlot->SetVerticalAlignment(VAlign_Center); CopySlot->SetPadding(FMargin(12, 0, 0, 0));
            OutTitle = Label(Caption, 20, TextMain); BrandText(OutTitle, 20); OutTitle->SetColorAndOpacity(FSlateColor(TextMain));
            // An explicit wrap width keeps "· Tezliklə" inside the narrowest (portrait) card too.
            OutTitle->SetWrapTextAt(220.f);
            Copy->AddChildToVerticalBox(OutTitle);
            if (Hint)
            {
                auto* HintText = Label(Hint, 13, TextDim); HintText->SetWrapTextAt(220.f);
                Copy->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0, 2, 0, 0));
            }
            Button->SetContent(Row);
            if (auto* RowSlot = Cast<UButtonSlot>(Row->Slot)) { RowSlot->SetHorizontalAlignment(HAlign_Fill); RowSlot->SetVerticalAlignment(VAlign_Center); RowSlot->SetPadding(FMargin(10, 0)); }
        };
        QuickPlayActionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("QuickPlay"));
        UTextBlock* QpTitle = nullptr;
        ModeCard(QuickPlayActionButton, EDominoPresentationGlyph::Globe, TEXT("Sürətli oyun"), TEXT("2×2 onlayn"), QpTitle);
        QuickPlayActionCaption = QpTitle;
        QuickPlayActionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleQuickPlayClicked);
        QuickPlayActionSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QuickPlaySize"));
        QuickPlayActionSize->SetWidthOverride(172.f);
        QuickPlayActionSize->SetHeightOverride(112.f);
        QuickPlayActionSize->SetContent(QuickPlayActionButton);
        PrimaryRow->AddChildToHorizontalBox(QuickPlayActionSize)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto ModeAction = [&](FName Name, const TCHAR* Caption, const TCHAR* Hint, EDominoPresentationGlyph Glyph, float Width, UTextBlock*& OutLabel, TObjectPtr<USizeBox>& ActionSize)
        {
            auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
            ModeCard(Button, Glyph, Caption, Hint, OutLabel);
            auto* Size = WidgetTree->ConstructWidget<USizeBox>();
            ActionSize = Size;
            Size->SetWidthOverride(Width);
            Size->SetHeightOverride(112.f);
            Size->SetContent(Button);
            auto* SizeSlot = SecondRow->AddChildToHorizontalBox(Size);
            SizeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            if (Name == TEXT("FriendsVsBots")) SizeSlot->SetPadding(FMargin(0, 0, 8.f, 0));
            return Button;
        };
        UTextBlock* FriendsCaption = nullptr;
        FriendsVsBotsActionButton = ModeAction(TEXT("FriendsVsBots"), TEXT("Dostla botlara qarşı"), TEXT("Dostunla bir komanda"), EDominoPresentationGlyph::Computer, 210.f, FriendsCaption, FriendsVsBotsActionSize);
        FriendsVsBotsActionCaption = FriendsCaption;
        FriendsVsBotsActionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleFriendsVsBotsClicked);
        UTextBlock* TutorialCaption = nullptr;
        ModeAction(TEXT("PrimaryTutorial"), TEXT("Təlim"), TEXT("Qaydaları oynayaraq öyrən"), EDominoPresentationGlyph::Book, 145.f, TutorialCaption, PrimaryTutorialSize)->OnClicked.AddDynamic(
            this, &UDominoMainMenuWidget::HandleStartTutorialClicked);
    }
    CosmeticsActionButton=Action(TEXT("Cosmetics"),TEXT("Mağaza"),nullptr,EDominoPresentationGlyph::Bag);
    CosmeticsActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleCosmeticsClicked);
    Action(TEXT("Friends"),TEXT("Dostlar"),nullptr,EDominoPresentationGlyph::People)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleFriendsClicked);
    TournamentActionButton=Action(TEXT("Tournaments"),TEXT("Turnirlər"),nullptr,EDominoPresentationGlyph::Trophy);
    TournamentActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleTournamentsClicked);
    Action(TEXT("Daily"),TEXT("Gündəlik"),nullptr,EDominoPresentationGlyph::Tea)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleDailyClicked);
    Action(TEXT("Achievements"),TEXT("Nailiyyətlər"),nullptr,EDominoPresentationGlyph::Ornament)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleAchievementsClicked);
    Action(TEXT("HowToPlay"),TEXT("Qaydalar"),nullptr,EDominoPresentationGlyph::Clipboard)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleHowToPlayClicked);

    CafeModalDimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CafeModalDimmer"));
    // Pass 2: a deeper ink scrim so the glass modal reads clearly over the lit cafe.
    CafeModalDimmer->SetBrushColor(Color(TEXT("080C0A"), .55f));
    Place(CafeModalDimmer, FVector2D(-1200.f, -1200.f), FVector2D(1280.f + 2400.f, 720.f + 2400.f));
    Cast<UCanvasPanelSlot>(CafeModalDimmer->Slot)->SetZOrder(10);
    CafeModalDimmer->SetVisibility(ESlateVisibility::Collapsed);
    auto* ModalGlass = FrostedGlass(WidgetTree, TEXT("CafeModalGlass"));
    Place(ModalGlass, FVector2D(304, 76), FVector2D(672, 568));
    Cast<UCanvasPanelSlot>(ModalGlass->Slot)->SetZOrder(19);
    UDominoGlassBorder* InfoGlass = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("InfoPanel"));
    PanelBorder = InfoGlass; PanelBorder->SetPadding(FMargin(24.f));
    Place(PanelBorder, FVector2D(304, 76), FVector2D(672, 568));
    Cast<UCanvasPanelSlot>(PanelBorder->Slot)->SetZOrder(20);
    UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(); PanelBorder->SetContent(Info);
    PanelTitleText = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(PanelTitleText, 30);
    PanelTitleText->SetColorAndOpacity(TextMain);
    auto* PageHeader=WidgetTree->ConstructWidget<UHorizontalBox>();Info->AddChildToVerticalBox(PageHeader)->SetPadding(FMargin(0,0,0,12));
    auto* HeadingSlot=PageHeader->AddChildToHorizontalBox(PanelTitleText);HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));HeadingSlot->SetVerticalAlignment(VAlign_Center);
    UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("MainMenuPanelScroll"));
    PanelScroll = Scroll;
    ScrollContent(Scroll);
    Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
    Info->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    PanelBodyText = WidgetTree->ConstructWidget<UTextBlock>(); Text(PanelBodyText, 24, LoungeIvory);
    PanelBodyText->SetAutoWrapText(true);
    UVerticalBox* ScrollContent = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(ScrollContent);
    ScrollContent->AddChildToVerticalBox(PanelBodyText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    PlayModeControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlayModeControls"));
    ScrollContent->AddChildToVerticalBox(PlayModeControls)->SetPadding(FMargin(0.f, 8.f, 0.f, 12.f));
    UWrapBox* ModeCards = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("PremiumModeCards"));
    StitchModeWrap = ModeCards;
    ModeCards->SetExplicitWrapSize(true); ModeCards->SetWrapSize(620.f);
    AddVariantModeEntry(PlayModeControls);
    PlayModeControls->AddChildToVerticalBox(ModeCards);
    auto PlayMode = [&](FName Name, const TCHAR* Caption, const TCHAR* Description,
        EDominoPresentationGlyph Glyph, const FLinearColor& Accent)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        DominoUi::StyleTile(Control, false);
        DominoUiMotion::AttachPress(Control);
        UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>(); Control->SetContent(Card);
        if(auto* ContentSlot=Cast<UButtonSlot>(Card->Slot))ContentSlot->SetHorizontalAlignment(HAlign_Fill);
        UBorder* Visual = WidgetTree->ConstructWidget<UBorder>();
        Visual->SetBrush(FSlateNoResource());
        Visual->SetPadding(FMargin(8.f));
        USizeBox* VisualSize = WidgetTree->ConstructWidget<USizeBox>(); VisualSize->SetHeightOverride(72.f); VisualSize->SetContent(Visual);
        Card->AddChildToVerticalBox(VisualSize)->SetPadding(FMargin(0.f,0.f,0.f,9.f));
        UHorizontalBox* Motif = WidgetTree->ConstructWidget<UHorizontalBox>(); Visual->SetContent(Motif);
        if(auto* VisualSlot=Cast<UBorderSlot>(Motif->Slot))VisualSlot->SetHorizontalAlignment(HAlign_Center);
        UDominoPresentationGlyphWidget* Symbol = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Symbol->Configure(Glyph, 50.f); Symbol->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* GlyphSize=WidgetTree->ConstructWidget<USizeBox>();GlyphSize->SetWidthOverride(64);GlyphSize->SetHeightOverride(50);GlyphSize->SetContent(Symbol);
        Motif->AddChildToHorizontalBox(GlyphSize);
        UDominoTileFaceWidget* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>();
        Face->Configure(Name == TEXT("PlayComputerMode") ? 6 : 3, Name == TEXT("PlayLanMode") ? 5 : 4, false);
        Face->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* FaceSize=WidgetTree->ConstructWidget<USizeBox>();FaceSize->SetWidthOverride(36);FaceSize->SetHeightOverride(64);FaceSize->SetContent(Face);
        FaceSize->SetRenderTransformPivot(FVector2D(.5f, .5f));
        FaceSize->SetRenderTransformAngle(-14.f);
        Motif->AddChildToHorizontalBox(FaceSize)->SetPadding(FMargin(5.f, 0.f));
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(Label, 20);
        Label->SetColorAndOpacity(TextMain); Label->SetText(DominoText::Text(Caption));
        Label->SetAutoWrapText(true); Label->SetJustification(ETextJustify::Center);
        // Fixed two-line text blocks keep the three cards aligned whatever their caption length.
        auto* LabelSize=WidgetTree->ConstructWidget<USizeBox>();LabelSize->SetHeightOverride(56.f);LabelSize->SetContent(Label);
        if(auto* LabelSlot=Cast<USizeBoxSlot>(Label->Slot))LabelSlot->SetVerticalAlignment(VAlign_Center);
        Card->AddChildToVerticalBox(LabelSize)->SetPadding(FMargin(0.f,0.f,0.f,5.f));
        UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(); Text(Hint, 16, TextDim);
        Hint->SetText(DominoText::Text(Description)); Hint->SetAutoWrapText(true);
        Hint->SetJustification(ETextJustify::Center);
        auto* HintSize=WidgetTree->ConstructWidget<USizeBox>();HintSize->SetHeightOverride(50.f);HintSize->SetContent(Hint);
        if(auto* HintSlot=Cast<USizeBoxSlot>(Hint->Slot))HintSlot->SetVerticalAlignment(VAlign_Top);
        Card->AddChildToVerticalBox(HintSize);
        USizeBox* TouchSize = WidgetTree->ConstructWidget<USizeBox>();
        TouchSize->SetWidthOverride(195.f); TouchSize->SetHeightOverride(240.f); TouchSize->SetContent(Control);
        StitchModeSizes.Add(TouchSize);
        ModeCards->AddChildToWrapBox(TouchSize)->SetPadding(FMargin(5.f,0.f));
        return Control;
    };
    PlayMode(TEXT("PlayComputerMode"), TEXT("KOMPÜTERLƏ OYNA"), TEXT("İnternetsiz oyun"),
        EDominoPresentationGlyph::Computer, LoungeEmerald)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePlayVsComputerClicked);
    HostModeButton = PlayMode(TEXT("PlayLanMode"), TEXT("YERLİ ŞƏBƏKƏ"), TEXT("Wi-Fi (LAN) ilə dostlarınla"),
        EDominoPresentationGlyph::People, LoungeWalnut);
    HostModeButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleLanClicked);
    OnlineModeButton = PlayMode(TEXT("PlayOnlineMode"),TEXT("ONLAYN OYUN"),TEXT("İnternetlə dostlarınla oyna"),
        EDominoPresentationGlyph::Globe,LoungeEmerald);
    OnlineModeButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleOnlineClicked);
    OnlineActionButton = OnlineModeButton;
    PlayModeControls->SetVisibility(ESlateVisibility::Collapsed);

    // Computer ladder: one row per level; RefreshComputerLevels paints locks and progress.
    ComputerLevelControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ComputerLevelControls"));
    ScrollContent->AddChildToVerticalBox(ComputerLevelControls)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    ComputerLevelControls->AddChildToVerticalBox(Label(TEXT("Every level is open: harder tables pay more coins and XP. Your partner plays at level 4 or higher."), 14, Muted))
        ->SetPadding(FMargin(4.f, 0.f, 4.f, 6.f));
    // Match options apply to the next computer match; RefreshComputerLevels paints the captions.
    UHorizontalBox* MatchOptionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ComputerMatchOptions"));
    ComputerLevelControls->AddChildToVerticalBox(MatchOptionRow)->SetPadding(FMargin(4.f, 0.f, 4.f, 6.f));
    auto MatchOption = [&](FName Name, TObjectPtr<UTextBlock>& Caption)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        Caption = WidgetTree->ConstructWidget<UTextBlock>(); Text(Caption, 17, LoungeIvory);
        Caption->SetJustification(ETextJustify::Center); Control->SetContent(Caption);
        USizeBox* TouchSize = WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(56.f); TouchSize->SetContent(Control);
        UHorizontalBoxSlot* OptionSlot = MatchOptionRow->AddChildToHorizontalBox(TouchSize);
        OptionSlot->SetPadding(FMargin(3.f, 0.f)); OptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        return Control;
    };
    MatchOption(TEXT("MatchLengthOption"), MatchLengthLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleMatchLengthClicked);
    MatchOption(TEXT("BlitzOption"), BlitzLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleBlitzClicked);
    ComputerLevelWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("ComputerLevelCards"));
    ComputerLevelWrap->SetExplicitWrapSize(true); ComputerLevelWrap->SetWrapSize(720.f);
    ComputerLevelControls->AddChildToVerticalBox(ComputerLevelWrap);
    for (int32 Level = 1; Level <= DominoComputerLevels::Count; ++Level)
    {
        auto* Row = WidgetTree->ConstructWidget<UDominoFriendRoomButton>(UDominoFriendRoomButton::StaticClass(), *FString::Printf(TEXT("ComputerLevel%d"), Level));
        LoungeButton(Row); Row->InitializeRoom(FString::FromInt(Level));
        Row->OnRoomChosen.AddDynamic(this, &UDominoMainMenuWidget::HandleComputerLevelChosen);
        UHorizontalBox* Face = WidgetTree->ConstructWidget<UHorizontalBox>(); Row->SetContent(Face);
        if (auto* FaceSlot = Cast<UButtonSlot>(Face->Slot)) { FaceSlot->SetHorizontalAlignment(HAlign_Fill); FaceSlot->SetPadding(FMargin(8.f, 2.f)); }
        auto RowText = [&](const TCHAR* Part, int32 Size)
        {
            auto* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("ComputerLevel%s%d"), Part, Level));
            Text(T, Size, LoungeIvory); return T;
        };
        auto* Number = RowText(TEXT("Number"), 28); BrandText(Number, 28); Number->SetText(FText::AsNumber(Level));
        Number->SetJustification(ETextJustify::Center);
        auto* NumberSize = WidgetTree->ConstructWidget<USizeBox>(); NumberSize->SetWidthOverride(52.f); NumberSize->SetContent(Number);
        Face->AddChildToHorizontalBox(NumberSize)->SetVerticalAlignment(VAlign_Center);
        UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* WordsSlot = Face->AddChildToHorizontalBox(Words);
        WordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); WordsSlot->SetVerticalAlignment(VAlign_Center); WordsSlot->SetPadding(FMargin(6.f, 0.f));
        auto* Name = RowText(TEXT("Name"), 17); Name->SetText(DominoText::Text(DominoComputerLevels::Venue(Level)));
        auto* Hint = RowText(TEXT("Hint"), 12);
        Words->AddChildToVerticalBox(Name); Words->AddChildToVerticalBox(Hint);
        UHorizontalBox* StatusRow = WidgetTree->ConstructWidget<UHorizontalBox>();
        Face->AddChildToHorizontalBox(StatusRow)->SetVerticalAlignment(VAlign_Center);
        auto* LockGlyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>(UDominoPresentationGlyphWidget::StaticClass(), *FString::Printf(TEXT("ComputerLevelLock%d"), Level));
        LockGlyph->Configure(EDominoPresentationGlyph::Lock, 16.f, Muted); LockGlyph->SetVisibility(ESlateVisibility::Collapsed);
        StatusRow->AddChildToHorizontalBox(LockGlyph)->SetVerticalAlignment(VAlign_Center);
        StatusRow->AddChildToHorizontalBox(RowText(TEXT("Status"), 13))->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
        auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(712.f); Size->SetHeightOverride(58.f); Size->SetContent(Row);
        ComputerLevelWrap->AddChildToWrapBox(Size)->SetPadding(FMargin(4.f, 2.f));
        ComputerLevelButtons.Add(Row); ComputerLevelSizes.Add(Size);
    }
    ComputerLevelControls->SetVisibility(ESlateVisibility::Collapsed);
    Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    Scroll->SetNavigationDestination(EDescendantScrollDestination::Center);
    BuildVariantModeCards(ScrollContent);
    BuildFriendRoomControls(ScrollContent);
    BuildFriendsVsBotsControls(ScrollContent);

    StitchFriendsControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StitchFriendsControls"));
    ScrollContent->AddChildToVerticalBox(StitchFriendsControls);
    // No-scroll pass: a compact header row (icon + heading + hint) leaves room for all three actions.
    auto* FriendsHeader=WidgetTree->ConstructWidget<UHorizontalBox>();
    StitchFriendsControls->AddChildToVerticalBox(FriendsHeader)->SetPadding(FMargin(0,0,0,8));
    auto* SocialArt=Icon(EDominoPresentationGlyph::People,44);
    FriendsHeader->AddChildToHorizontalBox(SocialArt)->SetVerticalAlignment(VAlign_Center);
    auto* FriendsWords=WidgetTree->ConstructWidget<UVerticalBox>();
    auto* FriendsWordsSlot=FriendsHeader->AddChildToHorizontalBox(FriendsWords);
    FriendsWordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));FriendsWordsSlot->SetPadding(FMargin(14,0,0,0));FriendsWordsSlot->SetVerticalAlignment(VAlign_Center);
    auto* FriendsHeading=Label(TEXT("Bir masa, dörd dost"),22,TextMain);BrandText(FriendsHeading,22);FriendsHeading->SetColorAndOpacity(TextMain);
    FriendsWords->AddChildToVerticalBox(FriendsHeading);
    FriendsWords->AddChildToVerticalBox(Label(TEXT("Onlayn otaq aç və ya eyni Wi-Fi şəbəkəsində dostlarının masasına qoşul."),17,TextDim))->SetPadding(FMargin(0,2,0,0));
    auto SocialAction=[&](FName Name,const TCHAR* Caption)
    {
        const bool bPrimary=Name==TEXT("SocialOnline");
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);LoungeButton(B,bPrimary);
        auto* CaptionLabel=Label(Caption,22,Ivory);BrandText(CaptionLabel,22);CaptionLabel->SetJustification(ETextJustify::Center);CaptionLabel->SetColorAndOpacity(FSlateColor::UseForeground());
        B->SetContent(CaptionLabel);
        auto* S=WidgetTree->ConstructWidget<USizeBox>();S->SetMinDesiredHeight(68);S->SetContent(B);
        StitchFriendsControls->AddChildToVerticalBox(S)->SetPadding(FMargin(0,5));return B;
    };
    SocialAction(TEXT("SocialOnline"),TEXT("Onlayn otaqlara bax"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleOnlineClicked);
    SocialAction(TEXT("SocialLan"),TEXT("Dostlarla yerli şəbəkədə oyna"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanClicked);
    SocialAction(TEXT("SocialFriendsList"),TEXT("Dostlarım"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleMyFriendsClicked);
    StitchFriendsControls->SetVisibility(ESlateVisibility::Collapsed);
    BuildClubControls(ScrollContent);

    SoundControls = WidgetTree->ConstructWidget<UHorizontalBox>();
    ScrollContent->AddChildToVerticalBox(SoundControls)->SetPadding(FMargin(0.f, 8.f));
    auto SoundButton = [&](FName Name, const TCHAR* Caption)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 20, LoungeIvory);
        Label->SetText(DominoText::Text(Caption)); Label->SetJustification(ETextJustify::Center); Control->SetContent(Label);
        USizeBox* TouchSize=WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(64.f);
        if (Name == TEXT("VolumeDown") || Name == TEXT("VolumeUp")) TouchSize->SetWidthOverride(72.f);
        TouchSize->SetContent(Control);
        UHorizontalBoxSlot* Slot = SoundControls->AddChildToHorizontalBox(TouchSize);
        Slot->SetPadding(FMargin(3.f, 0.f)); Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        if (Name == TEXT("VolumeDown") || Name == TEXT("VolumeUp")) Slot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
        return Control;
    };
    auto* SoundHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(SoundHeading, 16, Mint);
    SoundHeading->SetText(DominoText::Text(TEXT("SƏS")));
    auto* SoundHeadingSlot=SoundControls->AddChildToHorizontalBox(SoundHeading);
    SoundHeadingSlot->SetVerticalAlignment(VAlign_Center); SoundHeadingSlot->SetPadding(FMargin(0,0,10,0));
    UButton* Sound = SoundButton(TEXT("SoundToggle"), TEXT("Sound on"));
    SoundToggleLabel = Cast<UTextBlock>(Sound->GetContent());
    Sound->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSoundToggleClicked);
    UButton* Down = SoundButton(TEXT("VolumeDown"), TEXT("-")); Down->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVolumeDownClicked);
    MasterVolumeLabel = WidgetTree->ConstructWidget<UTextBlock>(); Text(MasterVolumeLabel, 18, LoungeIvory);
    MasterVolumeLabel->SetJustification(ETextJustify::Center);
    SoundControls->AddChildToHorizontalBox(MasterVolumeLabel)->SetVerticalAlignment(VAlign_Center);
    UButton* Up = SoundButton(TEXT("VolumeUp"), TEXT("+")); Up->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVolumeUpClicked);
    SoundControls->SetVisibility(ESlateVisibility::Collapsed);
    // No-scroll pass: the rest of the settings sit in columns (three in landscape, one in
    // portrait) so the whole screen is visible at once. UpdateResponsiveLayout sizes them.
    SettingsColumns = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("SettingsColumns"));
    SettingsColumns->SetExplicitWrapSize(true); SettingsColumns->SetWrapSize(1104.f);
    ScrollContent->AddChildToVerticalBox(SettingsColumns)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    auto SettingsColumn = [&](UVerticalBox* Column)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(360.f); Size->SetContent(Column);
        SettingsColumns->AddChildToWrapBox(Size)->SetPadding(FMargin(0.f, 0.f, 8.f, 6.f));
        SettingsColumnSizes.Add(Size);
    };
    SettingsColumns->SetVisibility(ESlateVisibility::Collapsed);
    // Ambience and vibration mirror the in-game menu so both settings screens offer the same choices.
    SoundExtraControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SoundExtraControls"));
    SettingsColumn(SoundExtraControls);
    PushSettingsControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PushSettingsControls"));
    SettingsColumn(PushSettingsControls);
    UVerticalBox* GeneralColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsGeneralColumn"));
    SettingsColumn(GeneralColumn);
    UVerticalBox* ExtraTarget = SoundExtraControls;
    auto ExtraButton = [&](FName Name, TObjectPtr<UTextBlock>& Label)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 19, LoungeIvory);
        // Settings read as rows: the label starts at the left like a list, not centred like a button.
        Label->SetJustification(ETextJustify::Left); Label->SetAutoWrapText(true); Control->SetContent(Label);
        if (auto* RowSlot = Cast<UButtonSlot>(Label->Slot)) { RowSlot->SetHorizontalAlignment(HAlign_Fill); RowSlot->SetPadding(FMargin(12.f, 0.f)); }
        USizeBox* TouchSize = WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(60.f); TouchSize->SetContent(Control);
        ExtraTarget->AddChildToVerticalBox(TouchSize)->SetPadding(FMargin(0.f, 3.f));
        return Control;
    };
    auto* LookHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(LookHeading, 16, Mint);
    LookHeading->SetText(DominoText::Text(TEXT("LOOK AND SOUND")));
    SoundExtraControls->AddChildToVerticalBox(LookHeading)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
    ExtraButton(TEXT("AmbienceToggle"), AmbienceLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleAmbienceClicked);
    UButton* Haptics = ExtraButton(TEXT("HapticsToggle"), HapticsLabel);
    Haptics->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHapticsClicked);
#if !PLATFORM_ANDROID
    Haptics->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
#endif
    ExtraButton(TEXT("TableClothToggle"), TableClothLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleTableClothClicked);
    ExtraButton(TEXT("VenueToggle"), VenueLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVenueClicked);
    VenueActionButton = ExtraButton(TEXT("VenueAction"), VenueActionLabel);
    VenueActionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVenueActionClicked);

    // Wave 4 (G15): Push notification preferences (3 toggles + Android OS permission shortcut).
    auto* PushHeading = WidgetTree->ConstructWidget<UTextBlock>();
    Text(PushHeading, 16, Mint);
    PushHeading->SetText(DominoText::Text(TEXT("NOTIFICATIONS")));
    PushSettingsControls->AddChildToVerticalBox(PushHeading)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
    ExtraTarget = PushSettingsControls;
    ExtraButton(TEXT("PushFriendsToggle"), PushFriendsLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushFriendsToggle);
    ExtraButton(TEXT("PushTournamentsToggle"), PushTournamentsLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushTournamentsToggle);
    ExtraButton(TEXT("PushDailyToggle"), PushDailyLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushDailyToggle);
    PushPermissionButton = ExtraButton(TEXT("PushPermissionToggle"), PushPermissionLabel);
    PushPermissionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushPermissionSettingsClicked);
    SoundExtraControls->SetVisibility(ESlateVisibility::Collapsed);
    PushSettingsControls->SetVisibility(ESlateVisibility::Collapsed);

    // Wave 4 (G13): Replay interactive tutorial button inside How To Play panel.
    HowToPlayTutorialControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HowToPlayTutorialControls"));
    ScrollContent->AddChildToVerticalBox(HowToPlayTutorialControls)->SetPadding(FMargin(0.f, 12.f, 0.f, 8.f));
    HowToPlayTutorialButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("StartTutorialButton"));
    LoungeButton(HowToPlayTutorialButton, true);
    auto* TutBtnLabel = WidgetTree->ConstructWidget<UTextBlock>();
    Text(TutBtnLabel, 22, OnGold);
    TutBtnLabel->SetText(DominoText::Text(TEXT("Start interactive tutorial")));
    TutBtnLabel->SetJustification(ETextJustify::Center);
    HowToPlayTutorialButton->SetContent(TutBtnLabel);
    HowToPlayTutorialButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleStartTutorialClicked);
    auto* TutBtnSize = WidgetTree->ConstructWidget<USizeBox>();
    TutBtnSize->SetMinDesiredHeight(84.f);
    TutBtnSize->SetContent(HowToPlayTutorialButton);
    HowToPlayTutorialControls->AddChildToVerticalBox(TutBtnSize);
    HowToPlayTutorialControls->SetVisibility(ESlateVisibility::Collapsed);

    // Wave 4 (G14): Quick Play searching & cancel panel.
    QuickPlayControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuickPlayControls"));
    ScrollContent->AddChildToVerticalBox(QuickPlayControls)->SetPadding(FMargin(0.f, 10.f, 0.f, 8.f));
    QuickPlayStatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("QuickPlayStatusText"));
    Text(QuickPlayStatusText, 22, LoungeGold);
    QuickPlayStatusText->SetAutoWrapText(true);
    QuickPlayStatusText->SetJustification(ETextJustify::Center);
    QuickPlayControls->AddChildToVerticalBox(QuickPlayStatusText)->SetPadding(FMargin(0.f, 8.f, 0.f, 16.f));
    QuickPlayCancelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("QuickPlayCancelButton"));
    LoungeButton(QuickPlayCancelButton, false, true);
    auto* QpCancelLabel = WidgetTree->ConstructWidget<UTextBlock>();
    Text(QpCancelLabel, 22, LoungeIvory);
    QpCancelLabel->SetText(DominoText::Text(TEXT("Cancel")));
    QpCancelLabel->SetJustification(ETextJustify::Center);
    QuickPlayCancelButton->SetContent(QpCancelLabel);
    QuickPlayCancelButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleQuickPlayCancelClicked);
    auto* QpCancelSize = WidgetTree->ConstructWidget<USizeBox>();
    QpCancelSize->SetMinDesiredHeight(84.f);
    QpCancelSize->SetContent(QuickPlayCancelButton);
    QuickPlayControls->AddChildToVerticalBox(QpCancelSize);
    QuickPlayControls->SetVisibility(ESlateVisibility::Collapsed);

    // Wave 4 (G15): Post-first-match push notification permission explanation controls.
    PushPrimerControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PushPrimerControls"));
    ScrollContent->AddChildToVerticalBox(PushPrimerControls)->SetPadding(FMargin(0.f, 10.f, 0.f, 8.f));
    auto* PushAllowBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PushPrimerAllowButton"));
    LoungeButton(PushAllowBtn, true);
    auto* PushAllowLbl = WidgetTree->ConstructWidget<UTextBlock>();
    Text(PushAllowLbl, 22, OnGold);
    PushAllowLbl->SetText(DominoText::Text(TEXT("Allow notifications")));
    PushAllowLbl->SetJustification(ETextJustify::Center);
    PushAllowBtn->SetContent(PushAllowLbl);
    PushAllowBtn->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushPrimerAllowClicked);
    auto* PushAllowSize = WidgetTree->ConstructWidget<USizeBox>();
    PushAllowSize->SetMinDesiredHeight(84.f);
    PushAllowSize->SetContent(PushAllowBtn);
    PushPrimerControls->AddChildToVerticalBox(PushAllowSize)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
    auto* PushLaterBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PushPrimerLaterButton"));
    LoungeButton(PushLaterBtn);
    auto* PushLaterLbl = WidgetTree->ConstructWidget<UTextBlock>();
    Text(PushLaterLbl, 20, LoungeIvory);
    PushLaterLbl->SetText(DominoText::Text(TEXT("Not now")));
    PushLaterLbl->SetJustification(ETextJustify::Center);
    PushLaterBtn->SetContent(PushLaterLbl);
    PushLaterBtn->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePushPrimerLaterClicked);
    auto* PushLaterSize = WidgetTree->ConstructWidget<USizeBox>();
    PushLaterSize->SetMinDesiredHeight(76.f);
    PushLaterSize->SetContent(PushLaterBtn);
    PushPrimerControls->AddChildToVerticalBox(PushLaterSize);
    PushPrimerControls->SetVisibility(ESlateVisibility::Collapsed);

    LanguageControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuLanguageChoices"));
    GeneralColumn->AddChildToVerticalBox(LanguageControls);
    auto* LanguageRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MenuLanguageRow"));
    auto LanguageButton = [&](FName Name, const TCHAR* Caption)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 19, LoungeIvory);
        Label->SetText(DominoText::Text(Caption)); Label->SetJustification(ETextJustify::Center);
        Control->SetContent(Label);
        USizeBox* TouchSize=WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(60.f); TouchSize->SetContent(Control);
        UHorizontalBoxSlot* LanguageSlot = LanguageRow->AddChildToHorizontalBox(TouchSize);
        LanguageSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); LanguageSlot->SetPadding(FMargin(0.f, 3.f, 6.f, 3.f));
        return Control;
    };
    auto* LanguageHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(LanguageHeading, 16, Mint);
    LanguageHeading->SetText(DominoText::Text(TEXT("DİL"))); LanguageControls->AddChildToVerticalBox(LanguageHeading)->SetPadding(FMargin(0,0,0,2));
    LanguageControls->AddChildToVerticalBox(LanguageRow);
    LanguageButton(TEXT("LanguageAz"),TEXT("Azərbaycanca"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanguageAz);
    LanguageButton(TEXT("LanguageEn"),TEXT("English"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanguageEn);
    LanguageControls->SetVisibility(ESlateVisibility::Collapsed);

    AboutControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AboutControls"));
    GeneralColumn->AddChildToVerticalBox(AboutControls)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    auto* AboutHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(AboutHeading, 16, Mint);
    AboutHeading->SetText(DominoText::Text(TEXT("ABOUT"))); AboutControls->AddChildToVerticalBox(AboutHeading)->SetPadding(FMargin(0, 0, 0, 4));
    AboutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AboutCredits")); Text(AboutText, 15, TextDim);
    AboutText->SetAutoWrapText(true);
    AboutControls->AddChildToVerticalBox(AboutText);
    auto* Exit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Exit"));
    LoungeButton(Exit);
    Exit->SetContent(Label(TEXT("Çıxış"), 20, Ivory));
    auto* ExitSize = WidgetTree->ConstructWidget<USizeBox>(); ExitSize->SetMinDesiredHeight(60.f); ExitSize->SetContent(Exit);
    AboutControls->AddChildToVerticalBox(ExitSize)->SetPadding(FMargin(0, 8, 0, 0));
    Exit->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleExitClicked);
    AboutControls->SetVisibility(ESlateVisibility::Collapsed);

    UButton* Back = DominoUi::MakeIconButton(*WidgetTree, EDominoPresentationGlyph::Back, 72.f, DominoText::Text(TEXT("GERİ")), TEXT("MenuModalBack"));
    PanelBackButton = Back;
    USizeBox* BackSize=WidgetTree->ConstructWidget<USizeBox>(); BackSize->SetMinDesiredHeight(72.f); BackSize->SetMinDesiredWidth(72.f); BackSize->SetContent(Back);
    PageHeader->InsertChildAt(0, BackSize);
    if (auto* BackSlot = Cast<UHorizontalBoxSlot>(BackSize->Slot)) { BackSlot->SetVerticalAlignment(VAlign_Center); BackSlot->SetPadding(FMargin(0, 0, 16, 0)); }
    Back->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleBackClicked);
    PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
    RefreshAudioControls();
    if (OwningDominoController) UpdateResponsiveLayout(OwningDominoController->GetPresentationViewport());
}

void UDominoMainMenuWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!bCafeLayout || Viewport.X <= 0 || Viewport.Y <= 0) return;
    const FVector2D ProfileDesign = DominoMobilePresentation::DesignSize(Viewport);
    const float ProfileBottom = AccountWidget ? AccountWidget->GetProfileBottomInDesign(ProfileDesign) : 0.f;
    const bool bAccountModalOpen = IsAccountModalBlocking();
    const bool bNewsContent = CafeNewsCard && CafeNewsCard->HasContent(DominoMobilePresentation::IsPortrait(Viewport));
    if (Viewport == LastLayoutViewport && FMath::IsNearlyEqual(ProfileBottom, LastProfileBottom, 2.f)
        && bAccountModalOpen == bLastAccountModalOpen && bNewsContent == bLastNewsVisible) return;
    bLastNewsVisible = bNewsContent;
    LastLayoutViewport = Viewport;
    LastProfileBottom = ProfileBottom;
    bLastAccountModalOpen = bAccountModalOpen;
    if (bAwaitingKeyboardViewportRestore)
    {
        const bool bRestored = Viewport.Y >= KeyboardLayoutViewport.Y * 0.9f && Viewport.X >= KeyboardLayoutViewport.X * 0.9f;
        const bool bWidthChanged = FMath::Abs(Viewport.X - KeyboardLayoutViewport.X) > KeyboardLayoutViewport.X * 0.15f;
        if (bRestored || bWidthChanged)
        {
            bAwaitingKeyboardViewportRestore = false;
            KeyboardLayoutViewport = FIntPoint::ZeroValue;
        }
    }
    // A resized viewport while typing is not a rotation of the phone.
    const FIntPoint LayoutViewport = (bMenuKeyboardVisible || bAwaitingKeyboardViewportRestore) && KeyboardLayoutViewport.X > 0 && KeyboardLayoutViewport.Y > 0
        ? KeyboardLayoutViewport : Viewport;
    const bool bPortrait = DominoMobilePresentation::IsPortrait(LayoutViewport);
    const FVector2D Design = DominoMobilePresentation::DesignSize(LayoutViewport);
    if (CafeDesignSize) { CafeDesignSize->SetWidthOverride(Design.X); CafeDesignSize->SetHeightOverride(Design.Y); }
    auto Place = [](UWidget* Widget, FVector2D Position, FVector2D Size)
    {
        if (Widget) if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
        { Slot->SetPosition(Position); Slot->SetSize(Size); }
    };
    Place(CafeLogoBorder,{24,8},{Design.X-48,104});
    // Landscape: the 2x2 mode grid (232 high) sits above the six destinations.
    Place(CafePrimaryBorder,{430,122},{826,232});
    // Portrait: the news card takes a slim strip above the destinations only while it has content.
    constexpr float PortraitNewsHeight=124.f;
    const float NewsTop=bPortrait?FMath::Max(338.f,ProfileBottom+12.f):FMath::Max(340.f,ProfileBottom+16.f);
    const float HomeTop=bPortrait?FMath::Max(350.f,ProfileBottom+20.f)+(bNewsContent?PortraitNewsHeight+8.f:0.f):370.f;
    Place(CafeNewsCard,bPortrait?FVector2D(24,NewsTop):FVector2D(24,NewsTop),
        bPortrait?FVector2D(672,PortraitNewsHeight):FVector2D(386,FMath::Max(150.f,FMath::Min(230.f,static_cast<float>(Design.Y)-NewsTop-24.f))));
    if(CafeNewsCard)CafeNewsCard->SetCompact(bPortrait);
    Place(CafeActionsBorder,bPortrait?FVector2D(24,HomeTop):FVector2D(426,HomeTop),
        bPortrait?FVector2D(672,FMath::Max(220.f,static_cast<float>(Design.Y)-HomeTop-24.f))
            :FVector2D(834,FMath::Max(250.f,static_cast<float>(Design.Y)-HomeTop-16.f)));
    if(CafeWordmark){auto Font=CafeWordmark->GetFont();Font.Size=bPortrait?26:32;CafeWordmark->SetFont(Font);}
    const bool bRoomPanel = LastPanelName == TEXT("CREATE ROOM") || LastPanelName == TEXT("FRIEND ROOMS");
    const bool bInputPanel = bRoomPanel || LastPanelName == TEXT("ONLAYN OYUN") || LastPanelName == TEXT("Dostla botlara qarşı");
    const bool bRoomKeyboard = bInputPanel && bMenuKeyboardVisible;
    // No-scroll pass: the landscape modal uses the whole width so panels fit without scrolling.
    const FVector2D PanelPosition=bPortrait?FVector2D(24,bRoomKeyboard?112:24):FVector2D(64,36);
    FVector2D PanelSize=bPortrait?FVector2D(672,Design.Y-PanelPosition.Y-24):FVector2D(Design.X-128.f,Design.Y-72.f);
    if (bRoomKeyboard && MenuKeyboardRight > MenuKeyboardLeft && MenuKeyboardBottom > MenuKeyboardTop && MenuKeyboardTop > 0)
    {
        // The keyboard rectangle uses Android decor-view pixels. Map its top
        // into the centered design canvas; adjustResize requires no extra inset.
        const FVector2D Pixels = UWidgetLayoutLibrary::GetViewportSize(this);
        if (Pixels.X > 0 && Pixels.Y > 0)
        {
            const float CoordinateScale = static_cast<float>(Pixels.X) / FMath::Max(1, MenuKeyboardRight - MenuKeyboardLeft);
            const float KeyboardTop = MenuKeyboardTop * CoordinateScale;
            if (KeyboardTop < Pixels.Y)
            {
                const float CanvasScale = FMath::Max(0.01f, FMath::Min(static_cast<float>(Pixels.X) / static_cast<float>(Design.X), static_cast<float>(Pixels.Y) / static_cast<float>(Design.Y)));
                const float CanvasTop = (static_cast<float>(Pixels.Y) - static_cast<float>(Design.Y) * CanvasScale) * 0.5f;
                const float AvailableBottom = (KeyboardTop - CanvasTop) / CanvasScale - 16.f;
                PanelSize.Y = FMath::Clamp(AvailableBottom - static_cast<float>(PanelPosition.Y), 140.f, static_cast<float>(PanelSize.Y));
            }
        }
    }
    Place(PanelBorder, PanelPosition, PanelSize);
    if (auto* ModalGlass = GetWidgetFromName(TEXT("CafeModalGlass")))
    {
        Place(ModalGlass, PanelPosition, PanelSize);
        // One real blur at most, and only where dom.UiGlassBlur allows it (off on phones).
        ModalGlass->SetVisibility(bShowingSubPanel && DominoPresentationStyle::IsGlassBlurEnabled() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    const bool bMenuModalOpen = bShowingSubPanel || IsAccountModalBlocking();
    // Like the backdrop, the scrim overhangs the design canvas so wide screens are dimmed edge to edge.
    Place(CafeModalDimmer, FVector2D(-1200.f, -1200.f), Design + FVector2D(2400.f, 2400.f));
    if (CafeModalDimmer) CafeModalDimmer->SetVisibility(bShowingSubPanel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (CafeLogoBorder) CafeLogoBorder->SetVisibility(bRoomKeyboard || bMenuModalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (CafeNewsCard) CafeNewsCard->SetVisibility(bNewsContent && !bRoomKeyboard && !bMenuModalOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    if (CafePrimaryBorder) CafePrimaryBorder->SetVisibility(!bPortrait && !bRoomKeyboard && !bMenuModalOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (PanelTitleText) PanelTitleText->SetVisibility(bRoomKeyboard ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (PanelBackButton) PanelBackButton->SetVisibility(bRoomKeyboard ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    // The backdrop overhangs the design canvas so wide phones show no darker rectangle around the menu.
    if (CafeCanvas && CafeCanvas->GetChildrenCount() > 0)
        Place(CafeCanvas->GetChildAt(0), FVector2D(-1200.f, -1200.f), Design + FVector2D(2400.f, 2400.f));
    // CafeActionsBorder is child 2 of the canvas and contains portrait navigation.
    // Keep its visibility tied to panel state rather than canvas child order.
    if (CafeActionsBorder)
        CafeActionsBorder->SetVisibility(bMenuModalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (CafeActionWrap) CafeActionWrap->SetWrapSize(bPortrait ? 672.f : 834.f);
    if (CafeActionLeadSpacer) CafeActionLeadSpacer->SetVisibility(ESlateVisibility::Collapsed);
    if (CafePrimaryModesSize && CafeActionWrap && CafePrimaryBorder)
    {
        if (!bActionLayoutInitialized || bPortrait != bActionLayoutPortrait)
        {
            CafeActionWrap->ClearChildren();
            CafePrimaryModesSize->RemoveFromParent();
            if (bPortrait)
            {
                UWrapBoxSlot* PrimarySlot = CafeActionWrap->AddChildToWrapBox(CafePrimaryModesSize);
                PrimarySlot->SetPadding(FMargin(4.f, 4.f));
                for (USizeBox* ActionSize : CafeActionSizes)
                {
                    UWrapBoxSlot* WrapSlot = CafeActionWrap->AddChildToWrapBox(ActionSize);
                    WrapSlot->SetPadding(FMargin(4.f, 4.f));
                }
                CafePrimaryBorder->SetVisibility(ESlateVisibility::Collapsed);
            }
            else
            {
                CafePrimaryBorder->SetContent(CafePrimaryModesSize);
                CafeActionWrap->AddChildToWrapBox(CafeActionLeadSpacer);
                for (USizeBox* ActionSize : CafeActionSizes)
                {
                    UWrapBoxSlot* WrapSlot = CafeActionWrap->AddChildToWrapBox(ActionSize);
                    WrapSlot->SetPadding(FMargin(4.f, 4.f));
                }
            }
            bActionLayoutPortrait = bPortrait;
            bActionLayoutInitialized = true;
            ForceLayoutPrepass();
        }
        CafePrimaryModesSize->SetWidthOverride(bPortrait ? 664.f : 826.f);
        CafePrimaryModesSize->SetHeightOverride(232.f);
        const float HalfWidth = ((bPortrait ? 664.f : 826.f) - 8.f) * .5f;
        CafePrimaryActionSize->SetWidthOverride(HalfWidth);
        QuickPlayActionSize->SetWidthOverride(HalfWidth);
        FriendsVsBotsActionSize->SetWidthOverride(HalfWidth);
        PrimaryTutorialSize->SetWidthOverride(HalfWidth);
        CafePrimaryActionSize->SetHeightOverride(112.f);
    }
    for (USizeBox* ActionSize : CafeActionSizes)
    {
        ActionSize->SetWidthOverride(bPortrait ? 328.f : 270.f);
        // Two landscape rows of 144 fill the area under the mode cards instead of leaving an empty band.
        ActionSize->SetHeightOverride(bPortrait ? 112.f : 144.f);
    }
    // Landscape mode cards are twice as wide as on a phone, so titles such as "Dostla botlara qarşı" stay on one line.
    if (QuickPlayActionCaption) QuickPlayActionCaption->SetWrapTextAt(bPortrait ? 220.f : 320.f);
    if (FriendsVsBotsActionCaption) FriendsVsBotsActionCaption->SetWrapTextAt(bPortrait ? 220.f : 320.f);
    const float ModalContent = PanelSize.X - 48.f;
    if(StitchModeWrap)StitchModeWrap->SetWrapSize(bPortrait?614.f:ModalContent);
    const float ModeWidth = bPortrait ? 604.f : FMath::FloorToFloat((ModalContent - 30.f) / 3.f);
    for(USizeBox* Mode:StitchModeSizes){Mode->SetWidthOverride(ModeWidth);Mode->SetHeightOverride(bPortrait?240.f:300.f);}
    // Computer levels: two columns in landscape keep the whole ladder on screen.
    if(ComputerLevelWrap)ComputerLevelWrap->SetWrapSize(bPortrait?614.f:ModalContent);
    for(USizeBox* Card:ComputerLevelSizes)Card->SetWidthOverride(bPortrait?606.f:FMath::FloorToFloat(ModalContent*.5f-8.f));
    if(SettingsColumns)SettingsColumns->SetWrapSize(bPortrait?624.f:ModalContent);
    // Landscape: the general column (language, about and credits) gets the extra width so the credits fit without scrolling.
    for(int32 Column=0;Column<SettingsColumnSizes.Num();++Column)
        SettingsColumnSizes[Column]->SetWidthOverride(bPortrait?616.f:FMath::FloorToFloat(ModalContent*(Column==SettingsColumnSizes.Num()-1?.46f:.27f)-8.f));
    if (bRoomKeyboard) { ForceLayoutPrepass(); ScrollFocusedRoomInputIntoView(); }
}
