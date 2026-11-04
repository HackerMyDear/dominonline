#include "DominoMainMenuWidget.h"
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
    const FLinearColor LoungeObsidian = DominoPresentationStyle::Color(TEXT("1C110A"));
    const FLinearColor LoungeWalnut = DominoPresentationStyle::Color(TEXT("291D15"));
    const FLinearColor LoungeEmerald = DominoPresentationStyle::Color(TEXT("0D3B26"));
    const FLinearColor LoungeBronze = DominoPresentationStyle::Color(TEXT("D4AF37"));
    const FLinearColor LoungeGold = DominoPresentationStyle::Color(TEXT("F2CA50"));
    const FLinearColor LoungeIvory = DominoPresentationStyle::Color(TEXT("F5DED1"));
    void LoungeButton(UButton* Widget, bool bPrimary = false, bool bUtility = false)
    {
        DominoPresentationStyle::Button(Widget, bPrimary);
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
    Backdrop->SetContent(WidgetTree->ConstructWidget<UDominoStitchBackdrop>());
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
    auto* LogoSize = WidgetTree->ConstructWidget<USizeBox>(); LogoSize->SetWidthOverride(64); LogoSize->SetHeightOverride(64);
    auto* Logo = WidgetTree->ConstructWidget<UImage>();
    Logo->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Branding/T_Official_Dominonline.T_Official_Dominonline")));
    LogoSize->SetContent(Logo); Header->AddChildToHorizontalBox(LogoSize)->SetVerticalAlignment(VAlign_Center);
    auto* Brand = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* BrandSlot=Header->AddChildToHorizontalBox(Brand); BrandSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    BrandSlot->SetVerticalAlignment(VAlign_Center); BrandSlot->SetPadding(FMargin(12,0));
    CafeWordmark=Label(TEXT("DOMİNONLİNE"),28,LoungeGold); BrandText(CafeWordmark,28);
    Brand->AddChildToVerticalBox(CafeWordmark);
    Brand->AddChildToVerticalBox(Label(TEXT("AZƏRBAYCAN DOMİNOSU"),20,Muted));
    SeasonalGreeting=Label(TEXT(""),16,LoungeGold);
    Brand->AddChildToVerticalBox(SeasonalGreeting);
    if(const FDominoSeasonalEvent* Event=DominoSeasonalEvents::ActiveToday()) SeasonalGreeting->SetText(DominoText::Text(Event->Greeting));
    else SeasonalGreeting->SetVisibility(ESlateVisibility::Collapsed);
    auto HeaderAction=[&](FName Name,EDominoPresentationGlyph Glyph)
    {
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name); LoungeButton(B);
        B->SetContent(Icon(Glyph,32)); auto* S=WidgetTree->ConstructWidget<USizeBox>();
        S->SetWidthOverride(96); S->SetHeightOverride(96); S->SetContent(B);
        Header->AddChildToHorizontalBox(S)->SetPadding(FMargin(3,0)); return B;
    };
    HeaderAction(TEXT("HeaderSettings"),EDominoPresentationGlyph::Settings)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleSettingsClicked);
    HeaderAction(TEXT("HeaderProfile"),EDominoPresentationGlyph::Young)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleProfileClicked);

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
    Place(CafePrimaryBorder,{430,122},{826,128});
    auto Action=[&](FName Name,const TCHAR* Caption,const TCHAR* Hint,EDominoPresentationGlyph Glyph,bool Primary=false)
    {
        const bool Wide=Primary||Name==TEXT("OnlineGame")||Name==TEXT("LocalNetwork");
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name); LoungeButton(B,Primary);
        if (!Primary)
        {
            const FLinearColor Glass(0.08f, 0.14f, 0.11f, 0.75f);
            const FLinearColor Rim(0.85f, 0.68f, 0.28f, 0.50f);
            auto Style=B->GetStyle();
            Style.SetNormal(FSlateRoundedBoxBrush(Glass,12.f,Rim,1.f));
            Style.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.11f,0.21f,0.15f,0.84f),12.f,LoungeGold,1.5f));
            Style.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.05f,0.10f,0.07f,0.88f),12.f,LoungeGold,1.f));
            Style.SetDisabled(FSlateRoundedBoxBrush(Glass,12.f,Rim.CopyWithNewOpacity(.30f),1.f));
            B->SetStyle(Style);
        }
        auto* Copy=WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Title=Label(Caption,Primary?30:Wide?24:22,Primary?OnGold:Ivory);
        BrandText(Title,Primary?30:Wide?24:22);
        Title->SetColorAndOpacity(Primary?OnGold:Ivory);
        auto* HintText=Label(Hint,18,Primary?Color(TEXT("554300")):Muted);
        auto* SymbolSize=WidgetTree->ConstructWidget<USizeBox>();SymbolSize->SetWidthOverride(48);SymbolSize->SetHeightOverride(48);
        auto* Symbol=Icon(Glyph,40);if(Primary)Symbol->Configure(Glyph,40,OnGold);SymbolSize->SetContent(Symbol);
        if(Wide)
        {
            auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();B->SetContent(Row);
            auto* SymbolSlot=Row->AddChildToHorizontalBox(SymbolSize);SymbolSlot->SetVerticalAlignment(VAlign_Center);SymbolSlot->SetPadding(FMargin(0,0,18,0));
            auto* CopySlot=Row->AddChildToHorizontalBox(Copy);CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));CopySlot->SetVerticalAlignment(VAlign_Center);
        }
        else
        {
            B->SetContent(Copy);auto* GlyphSlot=Copy->AddChildToVerticalBox(SymbolSize);GlyphSlot->SetHorizontalAlignment(HAlign_Left);GlyphSlot->SetPadding(FMargin(0,0,0,12));
        }
        Copy->AddChildToVerticalBox(Title);
        Copy->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0,4,0,0));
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
            auto* CopySlot = Layers->AddChildToOverlay(CopyContent);
            CopySlot->SetHorizontalAlignment(HAlign_Fill); CopySlot->SetVerticalAlignment(VAlign_Center); CopySlot->SetPadding(FMargin(24,12));
            B->SetContent(Layers);
            auto Style=B->GetStyle();
            Style.SetNormal(FSlateRoundedBoxBrush(LoungeGold,12.f));
            Style.SetHovered(FSlateRoundedBoxBrush(LoungeGold,12.f));
            Style.SetPressed(FSlateRoundedBoxBrush(LoungeBronze,12.f));
            Style.SetNormalPadding(FMargin(0)); Style.SetPressedPadding(FMargin(0,2,0,0)); B->SetStyle(Style);
            auto* ContentSlot=Cast<UButtonSlot>(Layers->Slot);
            ContentSlot->SetHorizontalAlignment(HAlign_Fill); ContentSlot->SetVerticalAlignment(VAlign_Fill);
        }
        auto* Size=WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(Primary?826:398); Size->SetHeightOverride(Primary?128:196); Size->SetContent(B);
        if(Primary){CafePrimaryButton=B;CafePrimaryActionSize=Size;CafePrimaryBorder->SetContent(Size);Size->SetRenderTransformPivot({.5f,.5f});}
        else{CafeActionSizes.Add(Size);CafeActionWrap->AddChildToWrapBox(Size)->SetPadding(FMargin(4,6));}
        return B;
    };
    ComputerActionButton=Action(TEXT("Play"),TEXT("OYNA"),TEXT("Rejimi seç · Oyuna başla"),EDominoPresentationGlyph::Domino,true);
    ComputerActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandlePlayClicked);
    OnlineActionButton=Action(TEXT("OnlineGame"),TEXT("Onlayn otaqlar"),TEXT("İnternetlə birlikdə oyna"),EDominoPresentationGlyph::Globe);
    OnlineActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleOnlineClicked);
    TournamentActionButton=Action(TEXT("Tournaments"),TEXT("Turnir liqası"),TEXT("Yarışlara qoşul"),EDominoPresentationGlyph::Trophy);
    TournamentActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleTournamentsClicked);
    Action(TEXT("SoloPractice"),TEXT("Kompüterə qarşı"),TEXT("İnternetsiz məşq"),EDominoPresentationGlyph::Computer)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandlePlayVsComputerClicked);
    LanActionButton=Action(TEXT("LocalNetwork"),TEXT("Dostlarla oyna"),TEXT("Eyni Wi-Fi ilə birlikdə oyna"),EDominoPresentationGlyph::People);
    LanActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanClicked);
    CosmeticsActionButton=Action(TEXT("Cosmetics"),TEXT("İnventar"),TEXT("Kolleksiyanı seç"),EDominoPresentationGlyph::Bag);
    CosmeticsActionButton->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleCosmeticsClicked);
    Action(TEXT("Daily"),TEXT("Gündəlik"),TEXT("Bonus və tapşırıqlar"),EDominoPresentationGlyph::Tea)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleDailyClicked);
    Action(TEXT("Achievements"),TEXT("Nailiyyətlər"),TEXT("Statistika və nişanlar"),EDominoPresentationGlyph::Ornament)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleAchievementsClicked);
    Action(TEXT("HowToPlay"),TEXT("Oyun qaydaları"),TEXT("Domino 101 qaydaları"),EDominoPresentationGlyph::Book)->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleHowToPlayClicked);
    auto* Exit=Action(TEXT("Exit"),TEXT("Çıxış"),TEXT("Oyunu bağla"),EDominoPresentationGlyph::Exit);
    Exit->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleExitClicked);

    CafeModalDimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CafeModalDimmer"));
    CafeModalDimmer->SetBrushColor(FLinearColor::Transparent);
    auto* ModalBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("CafeModalBlur"));
    ModalBlur->SetBlurStrength(2.5f);
    ModalBlur->SetVisibility(ESlateVisibility::HitTestInvisible);
    CafeModalDimmer->SetContent(ModalBlur);
    Place(CafeModalDimmer, FVector2D::ZeroVector, FVector2D(1280,720));
    Cast<UCanvasPanelSlot>(CafeModalDimmer->Slot)->SetZOrder(10);
    CafeModalDimmer->SetVisibility(ESlateVisibility::Collapsed);
    PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
    GlassPanel(PanelBorder); PanelBorder->SetPadding(FMargin(24.f));
    Place(PanelBorder, FVector2D(304, 76), FVector2D(672, 568));
    Cast<UCanvasPanelSlot>(PanelBorder->Slot)->SetZOrder(20);
    UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(); PanelBorder->SetContent(Info);
    PanelTitleText = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(PanelTitleText, 30);
    PanelTitleText->SetColorAndOpacity(LoungeGold);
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
    PlayModeControls->AddChildToVerticalBox(ModeCards);
    auto PlayMode = [&](FName Name, const TCHAR* Caption, const TCHAR* Description,
        EDominoPresentationGlyph Glyph, const FLinearColor& Accent)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        LoungeButton(Control);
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
        Motif->AddChildToHorizontalBox(FaceSize);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(Label, 20);
        Label->SetColorAndOpacity(LoungeGold); Label->SetText(DominoText::Text(Caption));
        Label->SetAutoWrapText(true); Label->SetJustification(ETextJustify::Center);
        // Fixed two-line text blocks keep the three cards aligned whatever their caption length.
        auto* LabelSize=WidgetTree->ConstructWidget<USizeBox>();LabelSize->SetHeightOverride(56.f);LabelSize->SetContent(Label);
        if(auto* LabelSlot=Cast<USizeBoxSlot>(Label->Slot))LabelSlot->SetVerticalAlignment(VAlign_Center);
        Card->AddChildToVerticalBox(LabelSize)->SetPadding(FMargin(0.f,0.f,0.f,5.f));
        UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(); Text(Hint, 18, LoungeIvory);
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
    PlayModeControls->SetVisibility(ESlateVisibility::Collapsed);

    // Computer ladder: one row per level; RefreshComputerLevels paints locks and progress.
    ComputerLevelControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ComputerLevelControls"));
    ScrollContent->AddChildToVerticalBox(ComputerLevelControls)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    ComputerLevelControls->AddChildToVerticalBox(Label(TEXT("Tea-house road: each win takes you to the next venue. Your partner plays at level 4 or higher."), 14, Muted))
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
    BuildFriendRoomControls(ScrollContent);

    StitchFriendsControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StitchFriendsControls"));
    ScrollContent->AddChildToVerticalBox(StitchFriendsControls);
    auto* SocialArt=Icon(EDominoPresentationGlyph::People,56);
    StitchFriendsControls->AddChildToVerticalBox(SocialArt)->SetHorizontalAlignment(HAlign_Center);
    auto* FriendsHeading=Label(TEXT("Bir masa, dörd dost"),30,LoungeGold);BrandText(FriendsHeading,30);FriendsHeading->SetColorAndOpacity(LoungeGold);
    StitchFriendsControls->AddChildToVerticalBox(FriendsHeading)->SetPadding(FMargin(0,8));
    StitchFriendsControls->AddChildToVerticalBox(Label(TEXT("Onlayn otaq aç və ya eyni Wi-Fi şəbəkəsində dostlarının masasına qoşul."),22,Muted))->SetPadding(FMargin(0,0,0,12));
    auto SocialAction=[&](FName Name,const TCHAR* Caption)
    {
        const bool bPrimary=Name==TEXT("SocialOnline");
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);LoungeButton(B,bPrimary);
        auto* CaptionLabel=Label(Caption,24,Ivory);BrandText(CaptionLabel,24);CaptionLabel->SetJustification(ETextJustify::Center);CaptionLabel->SetColorAndOpacity(FSlateColor::UseForeground());
        B->SetContent(CaptionLabel);
        auto* S=WidgetTree->ConstructWidget<USizeBox>();S->SetMinDesiredHeight(80);S->SetContent(B);
        StitchFriendsControls->AddChildToVerticalBox(S)->SetPadding(FMargin(0,8));return B;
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
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 22, LoungeIvory);
        Label->SetText(DominoText::Text(Caption)); Label->SetJustification(ETextJustify::Center); Control->SetContent(Label);
        USizeBox* TouchSize=WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(96.f);
        if (Name == TEXT("VolumeDown") || Name == TEXT("VolumeUp")) TouchSize->SetWidthOverride(96.f);
        TouchSize->SetContent(Control);
        UHorizontalBoxSlot* Slot = SoundControls->AddChildToHorizontalBox(TouchSize);
        Slot->SetPadding(FMargin(3.f, 0.f)); Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        if (Name == TEXT("VolumeDown") || Name == TEXT("VolumeUp")) Slot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
        return Control;
    };
    auto* SoundHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(SoundHeading, 18, LoungeGold);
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
    // Ambience and vibration mirror the in-game menu so both settings screens offer the same choices.
    SoundExtraControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SoundExtraControls"));
    ScrollContent->AddChildToVerticalBox(SoundExtraControls)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
    auto ExtraButton = [&](FName Name, TObjectPtr<UTextBlock>& Label)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 22, LoungeIvory);
        Label->SetJustification(ETextJustify::Center); Control->SetContent(Label);
        USizeBox* TouchSize = WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(96.f); TouchSize->SetContent(Control);
        SoundExtraControls->AddChildToVerticalBox(TouchSize)->SetPadding(FMargin(3.f, 4.f));
        return Control;
    };
    ExtraButton(TEXT("AmbienceToggle"), AmbienceLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleAmbienceClicked);
    UButton* Haptics = ExtraButton(TEXT("HapticsToggle"), HapticsLabel);
    Haptics->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHapticsClicked);
#if !PLATFORM_ANDROID
    Haptics->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
#endif
    ExtraButton(TEXT("TableClothToggle"), TableClothLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleTableClothClicked);
    SoundExtraControls->SetVisibility(ESlateVisibility::Collapsed);

    // Language choices share the existing settings controls and their visibility.

    OrientationControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GameplayOrientationChoices"));
    ScrollContent->AddChildToVerticalBox(OrientationControls)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
    auto OrientationButton = [&](FName Name, const TCHAR* Caption)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); LoungeButton(Control);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 24, LoungeIvory);
        Label->SetText(DominoText::Text(Caption)); Label->SetJustification(ETextJustify::Center);
        Control->SetContent(Label);
        USizeBox* TouchSize=WidgetTree->ConstructWidget<USizeBox>(); TouchSize->SetMinDesiredHeight(96.f); TouchSize->SetContent(Control);
        OrientationControls->AddChildToVerticalBox(TouchSize)->SetPadding(FMargin(0.f, 4.f));
        return Control;
    };
    // Keep the familiar aspect labels alongside Azerbaijani orientation names.
    PortraitChoice = OrientationButton(TEXT("GameplayPortrait"), TEXT("9:16  —  PORTRAIT"));
    LandscapeChoice = OrientationButton(TEXT("GameplayLandscape"), TEXT("16:9  —  LANDSCAPE"));
#if !PLATFORM_ANDROID
    PortraitChoice->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
    LandscapeChoice->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
#endif
    PortraitChoice->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePortraitClicked);
    LandscapeChoice->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleLandscapeClicked);
    auto* LanguageHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(LanguageHeading, 18, LoungeGold);
    LanguageHeading->SetText(DominoText::Text(TEXT("DİL"))); OrientationControls->AddChildToVerticalBox(LanguageHeading)->SetPadding(FMargin(0,10,0,6));
    OrientationButton(TEXT("LanguageAz"),TEXT("Azərbaycanca"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanguageAz);
    OrientationButton(TEXT("LanguageEn"),TEXT("English"))->OnClicked.AddDynamic(this,&UDominoMainMenuWidget::HandleLanguageEn);
    OrientationStart = OrientationButton(TEXT("GameplayOrientationStart"), TEXT("OYUNA BAŞLA"));
    LoungeButton(OrientationStart, true);
    if (auto* Caption = Cast<UTextBlock>(OrientationStart->GetContent())) Caption->SetColorAndOpacity(Color(TEXT("3C2F00")));
    OrientationStart->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
    OrientationStart->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOrientationStartClicked);
    OrientationControls->SetVisibility(ESlateVisibility::Collapsed);

    AboutControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AboutControls"));
    ScrollContent->AddChildToVerticalBox(AboutControls)->SetPadding(FMargin(0.f, 14.f, 0.f, 6.f));
    auto* AboutHeading = WidgetTree->ConstructWidget<UTextBlock>(); Text(AboutHeading, 18, LoungeGold);
    AboutHeading->SetText(DominoText::Text(TEXT("ABOUT"))); AboutControls->AddChildToVerticalBox(AboutHeading)->SetPadding(FMargin(0, 0, 0, 6));
    AboutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AboutCredits")); Text(AboutText, 15, LoungeIvory);
    AboutText->SetAutoWrapText(true);
    AboutControls->AddChildToVerticalBox(AboutText);
    AboutControls->SetVisibility(ESlateVisibility::Collapsed);

    UButton* Back = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("MenuModalBack")); LoungeButton(Back, false, true);
    PanelBackButton = Back;
    UTextBlock* BackLabel = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(BackLabel, 19); BackLabel->SetColorAndOpacity(LoungeIvory);
    BackLabel->SetText(DominoText::Text(TEXT("GERİ"))); Back->SetContent(BackLabel);
    USizeBox* BackSize=WidgetTree->ConstructWidget<USizeBox>(); BackSize->SetMinDesiredHeight(96.f); BackSize->SetMinDesiredWidth(120.f); BackSize->SetContent(Back);
    PageHeader->AddChildToHorizontalBox(BackSize)->SetVerticalAlignment(VAlign_Center);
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
    if (Viewport == LastLayoutViewport && FMath::IsNearlyEqual(ProfileBottom, LastProfileBottom, 2.f)
        && bAccountModalOpen == bLastAccountModalOpen) return;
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
    Place(CafePrimaryBorder,{430,122},{826,128});
    const float HomeTop=bPortrait?FMath::Max(350.f,ProfileBottom+20.f):266.f;
    Place(CafeActionsBorder,bPortrait?FVector2D(24,HomeTop):FVector2D(426,266),
        bPortrait?FVector2D(672,FMath::Max(220.f,static_cast<float>(Design.Y)-HomeTop-24.f))
            :FVector2D(834,FMath::Max(330.f,static_cast<float>(Design.Y)-266.f-16.f)));
    Place(StitchNavigation,{24,Design.Y-120},{Design.X-48,104});
    if(CafeWordmark){auto Font=CafeWordmark->GetFont();Font.Size=bPortrait?26:28;CafeWordmark->SetFont(Font);}
    const bool bRoomPanel = LastPanelName == TEXT("CREATE ROOM") || LastPanelName == TEXT("FRIEND ROOMS");
    const bool bInputPanel = bRoomPanel || LastPanelName == TEXT("ONLAYN OYUN");
    const bool bRoomKeyboard = bInputPanel && bMenuKeyboardVisible;
    const FVector2D PanelPosition=bPortrait?FVector2D(24,bRoomKeyboard?112:24):FVector2D(250,48);
    FVector2D PanelSize=bPortrait?FVector2D(672,Design.Y-PanelPosition.Y-24):FVector2D(780,624);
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
    const bool bMenuModalOpen = bShowingSubPanel || IsAccountModalBlocking();
    Place(CafeModalDimmer, FVector2D::ZeroVector, Design);
    if (CafeModalDimmer) CafeModalDimmer->SetVisibility(bShowingSubPanel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (CafeLogoBorder) CafeLogoBorder->SetVisibility(bRoomKeyboard || bMenuModalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (CafePrimaryBorder) CafePrimaryBorder->SetVisibility(!bPortrait && !bRoomKeyboard && !bMenuModalOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (PanelTitleText) PanelTitleText->SetVisibility(bRoomKeyboard ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (PanelBackButton) PanelBackButton->SetVisibility(bRoomKeyboard ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (CafeCanvas && CafeCanvas->GetChildrenCount() > 0)
        Place(CafeCanvas->GetChildAt(0), FVector2D::ZeroVector, Design);
    // CafeActionsBorder is child 2 of the canvas and contains portrait navigation.
    // Keep its visibility tied to panel state rather than canvas child order.
    if (CafeActionsBorder)
        CafeActionsBorder->SetVisibility(bMenuModalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (CafeActionWrap) CafeActionWrap->SetWrapSize(bPortrait ? 672.f : 834.f);
    if (CafeActionLeadSpacer) CafeActionLeadSpacer->SetVisibility(ESlateVisibility::Collapsed);
    if (CafePrimaryActionSize && CafeActionWrap && CafePrimaryBorder)
    {
        if (!bActionLayoutInitialized || bPortrait != bActionLayoutPortrait)
        {
            CafeActionWrap->ClearChildren();
            CafePrimaryActionSize->RemoveFromParent();
            if (bPortrait)
            {
                UWrapBoxSlot* PrimarySlot = CafeActionWrap->AddChildToWrapBox(CafePrimaryActionSize);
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
                CafePrimaryBorder->SetContent(CafePrimaryActionSize);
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
        CafePrimaryActionSize->SetWidthOverride(bPortrait ? 664.f : 826.f);
        CafePrimaryActionSize->SetHeightOverride(128.f);
    }
    for(int32 Index=0;Index<CafeActionSizes.Num();++Index)
    {
        USizeBox* ActionSize=CafeActionSizes[Index];
        const bool Wide=Index==0||Index==3;
        ActionSize->SetWidthOverride(bPortrait?(Wide?664.f:328.f):(Wide?826.f:409.f));
        ActionSize->SetHeightOverride(Wide?142.f:196.f);
    }
    if(StitchModeWrap)StitchModeWrap->SetWrapSize(bPortrait?614.f:720.f);
    for(USizeBox* Mode:StitchModeSizes){Mode->SetWidthOverride(bPortrait?604.f:228.f);Mode->SetHeightOverride(bPortrait?240.f:320.f);}
    if(ComputerLevelWrap)ComputerLevelWrap->SetWrapSize(bPortrait?614.f:720.f);
    for(USizeBox* Card:ComputerLevelSizes)Card->SetWidthOverride(bPortrait?606.f:712.f);
    if (bRoomKeyboard) { ForceLayoutPrepass(); ScrollFocusedRoomInputIntoView(); }
}
