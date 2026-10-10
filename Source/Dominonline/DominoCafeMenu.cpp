#include "DominoMainMenuWidget.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UDominoMainMenuWidget::BuildCafeWidgetTree()
{
    using namespace DominoPresentationStyle;
    bCafeLayout = true;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
    auto Place = [&](UWidget* Widget, FVector2D Position, FVector2D Size)
    {
        UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
        Slot->SetPosition(Position); Slot->SetSize(Size);
    };
    auto Glyph = [&](EDominoPresentationGlyph Kind, float Size)
    {
        UDominoPresentationGlyphWidget* Symbol = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Symbol->Configure(Kind, Size); Symbol->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Symbol;
    };
    UBorder* Scrim = WidgetTree->ConstructWidget<UBorder>();
    Scrim->SetBrushColor(Charcoal.CopyWithNewOpacity(0.12f));
    Scrim->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(Scrim, FVector2D::ZeroVector, FVector2D(1280, 720));

    CafeLogoBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CafeLogo"));
    Panel(CafeLogoBorder, Charcoal.CopyWithNewOpacity(0.93f));
    CafeLogoBorder->SetPadding(FMargin(26.f, 12.f));
    Place(CafeLogoBorder, FVector2D(354, 38), FVector2D(572, 130));
    UHorizontalBox* Logo = WidgetTree->ConstructWidget<UHorizontalBox>();
    CafeLogoBorder->SetContent(Logo);
    UVerticalBox* Titles = WidgetTree->ConstructWidget<UVerticalBox>();
    Logo->AddChildToHorizontalBox(Titles)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UTextBlock* Brand = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MenuBrand"));
    BrandText(Brand, 48); Brand->SetText(FText::FromString(TEXT("Dominonline")));
    Titles->AddChildToVerticalBox(Brand);
    UTextBlock* Subtitle = WidgetTree->ConstructWidget<UTextBlock>();
    Text(Subtitle, 12, Ivory); Subtitle->SetText(FText::FromString(TEXT("WELCOME TO YOUR TEA HOUSE")));
    Titles->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(3.f, 2.f));
    UDominoTileFaceWidget* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>();
    Face->Configure(3, 6, false);
    Logo->AddChildToHorizontalBox(Face)->SetPadding(FMargin(12.f, 1.f));
    Place(Glyph(EDominoPresentationGlyph::Ornament, 30.f), FVector2D(625, 14), FVector2D(30, 30));

    CafeActionsBorder = WidgetTree->ConstructWidget<UBorder>();
    Panel(CafeActionsBorder, Walnut.CopyWithNewOpacity(0.94f));
    CafeActionsBorder->SetPadding(FMargin(8.f));
    Place(CafeActionsBorder, FVector2D(20, 535), FVector2D(1240, 169));
    ActionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ActionList"));
    CafeActionsBorder->SetContent(ActionList);
    UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
    ActionList->AddChildToVerticalBox(Actions)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto Action = [&](FName Name, EDominoPresentationGlyph Kind, const TCHAR* Caption, const TCHAR* Hint, bool bPrimary = false)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        Button(Control, bPrimary);
        UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(); Control->SetContent(Content);
        Content->AddChildToVerticalBox(Glyph(Kind, 35.f))->SetHorizontalAlignment(HAlign_Center);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
        Text(Label, 18, Ivory); Label->SetJustification(ETextJustify::Center);
        Label->SetText(FText::FromString(Caption));
        USizeBox* CaptionBox = WidgetTree->ConstructWidget<USizeBox>();
        CaptionBox->SetHeightOverride(60.f);
        Cast<USizeBoxSlot>(CaptionBox->AddChild(Label))->SetVerticalAlignment(VAlign_Center);
        Content->AddChildToVerticalBox(CaptionBox)->SetPadding(FMargin(0.f, 7.f, 0.f, 3.f));
        UTextBlock* HintLabel = WidgetTree->ConstructWidget<UTextBlock>();
        Text(HintLabel, 11, bPrimary ? Ivory : Muted); HintLabel->SetJustification(ETextJustify::Center);
        HintLabel->SetText(FText::FromString(Hint));
        Content->AddChildToVerticalBox(HintLabel);
        UHorizontalBoxSlot* Slot = Actions->AddChildToHorizontalBox(Control);
        FSlateChildSize Width(ESlateSizeRule::Fill); Width.Value = bPrimary ? 1.25f : 1.f;
        Slot->SetSize(Width); Slot->SetPadding(FMargin(4.f, 0.f));
        return Control;
    };
    Action(TEXT("PlayVsComputer"), EDominoPresentationGlyph::Computer, TEXT("Play vs\nComputer"), TEXT("TAKE YOUR SEAT"), true)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePlayVsComputerClicked);
    Action(TEXT("HostGame"), EDominoPresentationGlyph::Lock, TEXT("Host\nGame"), TEXT("COMING SOON"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostClicked);
    Action(TEXT("JoinGame"), EDominoPresentationGlyph::People, TEXT("Join\nGame"), TEXT("COMING SOON"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleJoinClicked);
    Action(TEXT("HowToPlay"), EDominoPresentationGlyph::Book, TEXT("How to\nPlay"), TEXT("THE RULES"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHowToPlayClicked);
    Action(TEXT("Settings"), EDominoPresentationGlyph::Settings, TEXT("Settings"), TEXT("SOUND & VIEWS"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSettingsClicked);
    Action(TEXT("Exit"), EDominoPresentationGlyph::Exit, TEXT("Exit"), TEXT("SEE YOU SOON"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleExitClicked);

    PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
    Panel(PanelBorder); PanelBorder->SetPadding(FMargin(24.f));
    Place(PanelBorder, FVector2D(340, 175), FVector2D(600, 356));
    UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(); PanelBorder->SetContent(Info);
    PanelTitleText = WidgetTree->ConstructWidget<UTextBlock>(); Text(PanelTitleText, 24, AntiqueGold);
    Info->AddChildToVerticalBox(PanelTitleText)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    Info->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    PanelBodyText = WidgetTree->ConstructWidget<UTextBlock>(); Text(PanelBodyText, 15);
    PanelBodyText->SetAutoWrapText(true); Scroll->AddChild(PanelBodyText);

    SoundControls = WidgetTree->ConstructWidget<UHorizontalBox>();
    Info->AddChildToVerticalBox(SoundControls)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    auto SoundButton = [&](FName Name, const TCHAR* Caption)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); Button(Control);
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(); Text(Label, 16);
        Label->SetText(FText::FromString(Caption)); Label->SetJustification(ETextJustify::Center); Control->SetContent(Label);
        UHorizontalBoxSlot* Slot = SoundControls->AddChildToHorizontalBox(Control);
        Slot->SetPadding(FMargin(3.f, 0.f)); Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        return Control;
    };
    UButton* Sound = SoundButton(TEXT("SoundToggle"), TEXT("Sound on"));
    SoundToggleLabel = Cast<UTextBlock>(Sound->GetContent());
    Sound->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSoundToggleClicked);
    UButton* Down = SoundButton(TEXT("VolumeDown"), TEXT("-")); Down->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVolumeDownClicked);
    MasterVolumeLabel = WidgetTree->ConstructWidget<UTextBlock>(); Text(MasterVolumeLabel, 15);
    MasterVolumeLabel->SetJustification(ETextJustify::Center);
    SoundControls->AddChildToHorizontalBox(MasterVolumeLabel)->SetVerticalAlignment(VAlign_Center);
    UButton* Up = SoundButton(TEXT("VolumeUp"), TEXT("+")); Up->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVolumeUpClicked);
    SoundControls->SetVisibility(ESlateVisibility::Collapsed);

    UButton* Back = WidgetTree->ConstructWidget<UButton>(); Button(Back);
    UTextBlock* BackLabel = WidgetTree->ConstructWidget<UTextBlock>(); Text(BackLabel, 16);
    BackLabel->SetText(FText::FromString(TEXT("Back to your table"))); Back->SetContent(BackLabel);
    Info->AddChildToVerticalBox(Back)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    Back->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleBackClicked);
    PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
    RefreshAudioControls();
}
