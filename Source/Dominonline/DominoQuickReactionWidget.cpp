#include "DominoQuickReactionWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominonlineSocialSubsystem.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoUiKit.h"
#include "Engine/GameInstance.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"

// Hook only. Codex builds the reaction bar, the bubbles and the gift menu (CODEX_SOCIAL_PROMPT.md, R1 and S2).
void UDominoQuickReactionWidget::ConfigureForHud(UDominoPrototypeHUDWidget* InHud)
{
	Hud = InHud;
	if (Hud && Hud->GetOwningPlayer()) SetOwningPlayer(Hud->GetOwningPlayer());
}

void UDominoQuickReactionButton::Configure(UDominoQuickReactionWidget* InOwner, int32 InAction, int32 InValue)
{
    ReactionOwner = InOwner; Action = InAction; Value = InValue;
    OnClicked.AddUniqueDynamic(this, &ThisClass::Clicked);
    OnPressed.AddUniqueDynamic(this, &ThisClass::Pressed);
    OnReleased.AddUniqueDynamic(this, &ThisClass::Released);
}
void UDominoQuickReactionButton::Clicked() { if (ReactionOwner) ReactionOwner->Act(Action, Value); }
void UDominoQuickReactionButton::Pressed() { PressedAt = FPlatformTime::Seconds(); }
void UDominoQuickReactionButton::Released() { if (ReactionOwner) ReactionOwner->Hold(Action, Value, FPlatformTime::Seconds() - PressedAt); }

TSharedRef<SWidget> UDominoQuickReactionWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

UDominoQuickReactionButton* UDominoQuickReactionWidget::MakeButton(const FString& Caption, int32 Action, int32 Value, int32 FontSize)
{
    auto* Button = WidgetTree->ConstructWidget<UDominoQuickReactionButton>();
    DominoUi::StyleTile(Button, false);
    DominoUiMotion::AttachPress(Button);
    auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
    DominoPresentationStyle::Text(Text, FontSize, DominoPresentationStyle::TextMain);
    Text->SetColorAndOpacity(FSlateColor::UseForeground()); Text->SetAutoWrapText(true);
    Text->SetJustification(ETextJustify::Center); Text->SetText(DominoText::Text(Caption));
    Button->SetContent(Text); Button->Configure(this, Action, Value);
    return Button;
}

void UDominoQuickReactionWidget::Build()
{
    using namespace DominoPresentationStyle;
    Root = WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget = Root;
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Entry = MakeButton(TEXT("☺"), 0, 0, 28);
    Entry->Rename(TEXT("SocialReactionEntry"), WidgetTree);
    FButtonStyle Round = Entry->GetStyle();
    Round.Normal = DominoPresentationStyle::PillBrush(GlassRaised, HairlineStrong, 1.f);
    Round.Hovered = DominoPresentationStyle::PillBrush(GlassHover, Mint.CopyWithNewOpacity(.70f), 1.5f);
    Round.Pressed = DominoPresentationStyle::PillBrush(GlassPressed, Mint.CopyWithNewOpacity(.85f), 1.5f);
    Entry->SetStyle(Round);
    Entry->SetToolTipText(DominoText::Text(TEXT("Quick reactions")));
    Root->AddChildToCanvas(Entry)->SetSize(FVector2D(56));
    Panel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Raised, TEXT("SocialReactionPanel"));
    Panel->SetPadding(FMargin(Space16, Space12));
    auto* PanelSlot = Root->AddChildToCanvas(Panel); PanelSlot->SetSize(FVector2D(392, 350)); PanelSlot->SetZOrder(10);
    auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(); Panel->SetContent(Column);
    // The shared button padding is sized for wide menu buttons; two-word Azerbaijani phrases overflow these cells.
    auto Compact = [](UButton* Button)
    {
        FButtonStyle Style = Button->GetStyle();
        Style.SetNormalPadding(FMargin(8.f, 4.f)); Style.SetPressedPadding(FMargin(8.f, 5.f, 8.f, 3.f));
        Button->SetStyle(Style);
    };
    for (int32 Row = 0; Row < 4; ++Row)
    {
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
        Column->AddChildToVerticalBox(Line)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        for (int32 Col = 0; Col < 2; ++Col)
        {
            const int32 Id = Row * 2 + Col;
            auto* Button = MakeButton(UDominonlineSocialSubsystem::ReactionText(Id), 1, Id, 17);
            Compact(Button); Choices.Add(Button);
            auto* ButtonSlot = Line->AddChildToHorizontalBox(Button); ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ButtonSlot->SetPadding(FMargin(3));
        }
    }
    auto* Hide = MakeButton(TEXT("Hide reactions"), 2, 0, 17);
    Compact(Hide); HideLabel = Cast<UTextBlock>(Hide->GetContent());
    Column->AddChildToVerticalBox(Hide)->SetPadding(FMargin(3, 8));
    Panel->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        auto* Target = MakeButton(TEXT(""), 4, Seat);
        FButtonStyle TargetStyle = Target->GetStyle();
        TargetStyle.Normal = FSlateColorBrush(FLinearColor::Transparent);
        TargetStyle.Hovered = FSlateRoundedBoxBrush(GlassSheen, RadiusButton);
        TargetStyle.Pressed = TargetStyle.Hovered; Target->SetStyle(TargetStyle);
        auto* TargetSlot = Root->AddChildToCanvas(Target); TargetSlot->SetZOrder(1);
        Target->SetVisibility(ESlateVisibility::Collapsed); GiftTargets.Add(Target);
        auto* Bubble = MakeButton(TEXT(""), 3, Seat, 19);
        Bubble->SetToolTipText(DominoText::Text(TEXT("Hold to mute this seat")));
        BubbleButtons.Add(Bubble); BubbleLabels.Add(Cast<UTextBlock>(Bubble->GetContent()));
        auto* BubbleSlot = Root->AddChildToCanvas(Bubble); BubbleSlot->SetSize(FVector2D(220, 66)); BubbleSlot->SetZOrder(5);
        Bubble->SetVisibility(ESlateVisibility::Collapsed);
    }
    GiftPanel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Raised, TEXT("SocialGiftPanel"));
    GiftPanel->SetPadding(FMargin(Space16, Space12));
    auto* GiftSlot = Root->AddChildToCanvas(GiftPanel); GiftSlot->SetZOrder(12);
    auto* Gifts = WidgetTree->ConstructWidget<UVerticalBox>(); GiftPanel->SetContent(Gifts);
    const TCHAR* GiftLabels[] = {TEXT("Tea (1 free a day, then 20 coins)"), TEXT("Lemon tea (30 coins)"), TEXT("Turkish coffee (40 coins)"), TEXT("Retry pending gift"), TEXT("Close")};
    for (int32 I = 0; I < 5; ++I)
    {
        auto* GiftButton = MakeButton(GiftLabels[I], I < 3 ? 5 : I == 3 ? 6 : 7, I);
        Gifts->AddChildToVerticalBox(GiftButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        GiftChoices.Add(GiftButton);
    }
    GiftPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoQuickReactionWidget::Act(int32 Action, int32 Value)
{
    auto* Social = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr;
    if (!Social || !Panel) return;
    if (Action == 0)
    {
        GiftPanel->SetVisibility(ESlateVisibility::Collapsed);
        const bool bOpen = Panel->GetVisibility() == ESlateVisibility::Collapsed;
        Panel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bOpen)
        {
            DominoUiMotion::EnterPanel(Panel);
            TArray<UWidget*> StaggerItems;
            StaggerItems.Reserve(Choices.Num());
            for (UButton* Choice : Choices) if (Choice) StaggerItems.Add(Choice);
            DominoUiMotion::Stagger(StaggerItems);
        }
    }
    else if (Action == 1) { if (Social->SendReaction(uint8(Value))) Panel->SetVisibility(ESlateVisibility::Collapsed); }
    else if (Action == 2) Social->SetReactionsHidden(!Social->AreReactionsHidden());
    else if (Action == 4 && Social->CanGiftSeat(Value))
    {
        GiftSeat = Value; Panel->SetVisibility(ESlateVisibility::Collapsed);
        const bool bOpen = GiftPanel->GetVisibility() == ESlateVisibility::Collapsed;
        GiftPanel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (bOpen)
        {
            DominoUiMotion::EnterPanel(GiftPanel);
            TArray<UWidget*> StaggerItems;
            StaggerItems.Reserve(GiftChoices.Num());
            for (UButton* Choice : GiftChoices)
                if (Choice && Choice->GetVisibility() != ESlateVisibility::Collapsed) StaggerItems.Add(Choice);
            DominoUiMotion::Stagger(StaggerItems);
        }
    }
    else if (Action == 5 && Value >= 0 && Value < 3)
    {
        const TCHAR* Keys[] = {TEXT("drink_classic_tea"), TEXT("drink_lemon_tea"), TEXT("drink_turkish_coffee")};
        Social->SendTableGift(GiftSeat, Keys[Value]); GiftPanel->SetVisibility(ESlateVisibility::Collapsed);
    }
    else if (Action == 6) Social->RetryPendingTableGift();
    else if (Action == 7) GiftPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoQuickReactionWidget::Hold(int32 Action, int32 Seat, double Seconds)
{
    if (Action != 3 || Seconds < .65) return;
    auto* PC = Cast<ADominoPlayerController>(GetOwningPlayer());
    const auto* Player = PC ? PC->GetPresentationPlayer() : nullptr;
    if (Player && Player->SeatIndex == Seat) return;
    if (auto* Social = GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>())
        if (const auto* Bubble = Social->GetBubble(Seat); Bubble && !Bubble->bGift) Social->MuteSeat(Seat);
}

void UDominoQuickReactionWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
    Super::NativeTick(Geometry, Delta);
    if (!Root || !Hud || !GetGameInstance()) return;
    auto* Social = GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>();
    auto* PC = Cast<ADominoPlayerController>(GetOwningPlayer());
    const auto* State = PC ? PC->GetPresentationState() : nullptr;
    const bool Playing = Social && PC && State && !PC->IsShowingMainMenu() &&
        State->GameplayPhase != EDominoGameplayPhase::WaitingForPlayers && !State->bMatchComplete;
    Entry->SetVisibility(Playing ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!Playing) { Panel->SetVisibility(ESlateVisibility::Collapsed); GiftPanel->SetVisibility(ESlateVisibility::Collapsed); for (const auto& Bubble : BubbleButtons) Bubble->SetVisibility(ESlateVisibility::Collapsed); for (const auto& Target : GiftTargets) Target->SetVisibility(ESlateVisibility::Collapsed); return; }
    const FVector2D Size = Geometry.GetLocalSize();
    const bool Portrait = Size.Y > Size.X;
    const float Diameter = Portrait ? 72.f : 56.f;
    FVector2D HandTop(Size.X * .5f, Size.Y - 184);
    FVector2D HandSize(584, 168);
    if (const auto* Hand = Hud->GetWidgetFromName(TEXT("CafeHand")))
    {
        const FGeometry HG = Hand->GetCachedGeometry();
        if (HG.GetLocalSize().X > 0)
        {
            HandTop = Geometry.AbsoluteToLocal(HG.LocalToAbsolute(FVector2D::ZeroVector));
            HandSize = Geometry.AbsoluteToLocal(HG.LocalToAbsolute(HG.GetLocalSize())) - HandTop;
        }
    }
    const FVector2D EntryAt(FMath::Clamp(HandTop.X + HandSize.X - Diameter, 8.f, float(Size.X) - Diameter - 8), FMath::Max(8.f, float(HandTop.Y) - Diameter - 8));
    auto* EntrySlot = Cast<UCanvasPanelSlot>(Entry->Slot); EntrySlot->SetPosition(EntryAt); EntrySlot->SetSize(FVector2D(Diameter));
    const FVector2D PanelSize(FMath::Min(float(Size.X) - 16, Portrait ? 520.f : 392.f), Portrait ? 460.f : 350.f);
    auto* PanelSlot = Cast<UCanvasPanelSlot>(Panel->Slot); PanelSlot->SetSize(PanelSize);
    PanelSlot->SetPosition(FVector2D(FMath::Clamp(float(EntryAt.X + Diameter - PanelSize.X), 8.f, float(Size.X - PanelSize.X - 8)), FMath::Max(8.f, float(EntryAt.Y - PanelSize.Y - 8))));
    HideLabel->SetText(DominoText::Text(Social->AreReactionsHidden() ? TEXT("Show reactions") : TEXT("Hide reactions")));
    const FVector2D GiftSize(FMath::Min(float(Size.X) - 16, Portrait ? 520.f : 370.f), Portrait ? 500.f : 340.f);
    auto* GiftSlot = Cast<UCanvasPanelSlot>(GiftPanel->Slot); GiftSlot->SetSize(GiftSize);
    GiftSlot->SetPosition(FVector2D(FMath::Clamp(float(EntryAt.X + Diameter - GiftSize.X), 8.f, float(Size.X - GiftSize.X - 8)), FMath::Max(8.f, float(EntryAt.Y - GiftSize.Y - 8))));
    for (int32 I = 0; I < 3; ++I) GiftChoices[I]->SetIsEnabled(!Social->IsBusy() && Social->CanGiftSeat(GiftSeat));
    GiftChoices[3]->SetVisibility(Social->HasPendingTableGift() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    GiftChoices[3]->SetIsEnabled(!Social->IsBusy());
    for (const auto& Choice : Choices) Choice->SetIsEnabled(Social->GetReactionCooldown() <= 0 && !Social->AreReactionsHidden());
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        auto* SeatPanel = Hud->GetSeatPanelForSocial(Seat);
        const bool CanGift = SeatPanel && Social->CanGiftSeat(Seat);
        GiftTargets[Seat]->SetVisibility(CanGift ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (CanGift)
        {
            const auto SG = SeatPanel->GetCachedGeometry();
            const FVector2D Start = Geometry.AbsoluteToLocal(SG.LocalToAbsolute(FVector2D::ZeroVector));
            const FVector2D End = Geometry.AbsoluteToLocal(SG.LocalToAbsolute(SG.GetLocalSize()));
            auto* TargetSlot = Cast<UCanvasPanelSlot>(GiftTargets[Seat]->Slot); TargetSlot->SetPosition(Start); TargetSlot->SetSize(End - Start);
        }
        const auto* Bubble = Social->GetBubble(Seat);
        BubbleButtons[Seat]->SetVisibility(Bubble ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        if (!Bubble) continue;
        BubbleLabels[Seat]->SetText(FText::FromString(Bubble->Caption));
        FVector2D At(Size.X * .5f - 110, Size.Y * .35f);
        if (SeatPanel)
        {
            const auto SG = SeatPanel->GetCachedGeometry();
            At = Geometry.AbsoluteToLocal(SG.LocalToAbsolute(FVector2D(0, SG.GetLocalSize().Y))) + FVector2D(0, 6);
        }
        else
        {
            const auto* Player = PC->GetPresentationPlayer(); const int32 Relative = Player ? (Seat - Player->SeatIndex + 4) % 4 : Seat;
            if (Relative == 0) At = FVector2D(HandTop.X, HandTop.Y - 76);
            else if (Relative == 1) At = FVector2D(12, Size.Y * .45f);
            else if (Relative == 3) At = FVector2D(Size.X - 232, Size.Y * .45f);
        }
        At.X = FMath::Clamp(float(At.X), 8.f, FMath::Max(8.f, float(Size.X) - 228));
        At.Y = FMath::Clamp(float(At.Y), 8.f, FMath::Max(8.f, float(HandTop.Y) - 74));
        Cast<UCanvasPanelSlot>(BubbleButtons[Seat]->Slot)->SetPosition(At);
    }
}
