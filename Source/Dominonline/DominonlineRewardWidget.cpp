#include "DominonlineRewardWidget.h"
#include "DominonlineRewardSubsystem.h"
#include "DominoPresentationStyle.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
TSharedRef<SWidget> UDominonlineRewardWidget::RebuildWidget()
{ if(WidgetTree && !WidgetTree->RootWidget) Build(); return Super::RebuildWidget(); }
void UDominonlineRewardWidget::NativeConstruct()
{
 Super::NativeConstruct(); Rewards=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>():nullptr;
 if(Rewards) Rewards->OnRewardChanged.AddUniqueDynamic(this,&UDominonlineRewardWidget::Refresh);
 Refresh(Rewards?Rewards->GetRewardState():EDominonlineRewardState::Idle);
}
void UDominonlineRewardWidget::NativeDestruct()
{ if(Rewards) Rewards->OnRewardChanged.RemoveDynamic(this,&UDominonlineRewardWidget::Refresh); Rewards=nullptr; Super::NativeDestruct(); }
void UDominonlineRewardWidget::Build()
{
 const FLinearColor Gold=DominoPresentationStyle::AntiqueGold,Ivory=DominoPresentationStyle::Ivory;
 auto* Root=WidgetTree->ConstructWidget<UBorder>(); Root->SetBrushColor(DominoPresentationStyle::Walnut.CopyWithNewOpacity(0.97f)); Root->SetPadding(FMargin(0)); WidgetTree->RootWidget=Root;
 auto* Scale=WidgetTree->ConstructWidget<UScaleBox>(); Scale->SetStretch(EStretch::ScaleToFit); Root->SetContent(Scale);
 auto* Design=WidgetTree->ConstructWidget<USizeBox>(); Design->SetWidthOverride(1280); Design->SetHeightOverride(720); Scale->AddChild(Design);
 auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>(); Design->AddChild(Canvas);
 auto* Card=WidgetTree->ConstructWidget<UBorder>(); DominoPresentationStyle::Panel(Card,DominoPresentationStyle::Charcoal); Card->SetPadding(FMargin(30,20));
 auto* CardSlot=Canvas->AddChildToCanvas(Card); CardSlot->SetAnchors(FAnchors(0.5f)); CardSlot->SetAlignment(FVector2D(0.5f)); CardSlot->SetSize(FVector2D(620,560));
 auto* Content=WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Content);
 auto Label=[this,Content,Ivory](const TCHAR* Text,int32 Size)
 { auto* L=WidgetTree->ConstructWidget<UTextBlock>(); L->SetText(FText::FromString(Text)); DominoPresentationStyle::BrandText(L,Size); L->SetColorAndOpacity(Ivory); L->SetAutoWrapText(true); Content->AddChildToVerticalBox(L)->SetPadding(FMargin(0,8)); return L; };
 auto* Title=Label(TEXT("MATÇ MÜKAFATI"),30); Title->SetColorAndOpacity(Gold);
 Summary=Label(TEXT("Mükafat yoxlanılır…"),24); LevelUp=Label(TEXT(""),26); LevelUp->SetColorAndOpacity(Gold); Message=Label(TEXT(""),18);
 auto Button=[this,Content,Ivory](const TCHAR* Text)
 { auto* B=WidgetTree->ConstructWidget<UButton>(); DominoPresentationStyle::Button(B); auto Style=B->GetStyle(); Style.SetNormalPadding(FMargin(12)).SetPressedPadding(FMargin(12)); B->SetStyle(Style);
   auto* L=WidgetTree->ConstructWidget<UTextBlock>(); DominoPresentationStyle::BrandText(L,19); L->SetColorAndOpacity(FSlateColor::UseForeground()); L->SetText(FText::FromString(Text)); L->SetJustification(ETextJustify::Center); B->SetContent(L); Content->AddChildToVerticalBox(B)->SetPadding(FMargin(0,5)); return B; };
 Normal=Button(TEXT("NORMAL MÜKAFATI AL")); Normal->OnClicked.AddDynamic(this,&UDominonlineRewardWidget::ClaimNormal);
 DominoPresentationStyle::Button(Normal,true);
 Ad=Button(TEXT("REKLAM — 10 COIN CƏMİ · ƏLÇATAN DEYİL")); Ad->OnClicked.AddDynamic(this,&UDominonlineRewardWidget::ClaimAd);
 Retry=Button(TEXT("YENİDƏN CƏHD ET")); Retry->OnClicked.AddDynamic(this,&UDominonlineRewardWidget::RetryRequest);
 auto* Back=Button(TEXT("BAĞLA")); Back->OnClicked.AddDynamic(this,&UDominonlineRewardWidget::Close);
}
void UDominonlineRewardWidget::Refresh(EDominonlineRewardState State)
{
 if(!Rewards || !Summary) return;
 const auto Event=Rewards->GetRewardEvent(); const auto Result=Rewards->GetRewardResult();
 const bool Claimed=State==EDominonlineRewardState::Claimed;
 Summary->SetText(FText::FromString(Claimed
  ? FString::Printf(TEXT("+%lld Coin  ·  +%lld XP\nBalans: %lld Coin  ·  XP: %lld"),static_cast<long long>(Result.CoinsGained),static_cast<long long>(Result.XPGained),static_cast<long long>(Result.CoinBalance),static_cast<long long>(Result.TotalXP))
  : Event.EventId.IsEmpty()?TEXT("Mükafat yoxlanılır…")
  : FString::Printf(TEXT("Normal: +%lld Coin  ·  +%lld XP"),static_cast<long long>(Event.NormalCoins),static_cast<long long>(Event.XPAmount))));
 LevelUp->SetText(FText::FromString(Claimed && Result.bLevelUp && !Result.bDuplicate?FString::Printf(TEXT("SƏVİYYƏ ARTDI!\nSəviyyə %d"),Result.Level):FString()));
 FString Text=Rewards->GetRewardMessage(); if(Claimed && Result.bDuplicate) Text=TEXT("Bu mükafat artıq alınıb. Əlavə məbləğ yazılmadı.");
 Message->SetText(FText::FromString(Text));
 Message->SetColorAndOpacity(State==EDominonlineRewardState::Error?DominoPresentationStyle::DangerText:DominoPresentationStyle::Muted);
 Normal->SetVisibility(Claimed?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
 Normal->SetIsEnabled(!Rewards->IsBusy() && Event.bEnabled && !Event.EventId.IsEmpty());
 Ad->SetIsEnabled(!Rewards->IsBusy() && !Claimed && Rewards->IsAdOptionAvailable());
 if(auto* AdText=Cast<UTextBlock>(Ad->GetContent())) AdText->SetText(FText::FromString(FString::Printf(TEXT("REKLAM — %lld COIN CƏMİ · %s"),static_cast<long long>(Event.RewardedTotalCoins),Rewards->IsAdOptionAvailable()?TEXT("SEÇ"):TEXT("ƏLÇATAN DEYİL"))));
 Retry->SetVisibility(State==EDominonlineRewardState::Error?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
}
void UDominonlineRewardWidget::ClaimNormal(){if(Rewards) Rewards->ClaimNormalReward();}
void UDominonlineRewardWidget::ClaimAd(){if(Rewards) Rewards->ClaimRewardedAlternative();}
void UDominonlineRewardWidget::RetryRequest(){if(Rewards) Rewards->RetryRewardRequest();}
void UDominonlineRewardWidget::Close(){if(Rewards) Rewards->HideRewardPresentation();}
#if WITH_DEV_AUTOMATION_TESTS
FString UDominonlineRewardWidget::SummaryForTest() const {return Summary?Summary->GetText().ToString():FString();}
FString UDominonlineRewardWidget::LevelUpForTest() const {return LevelUp?LevelUp->GetText().ToString():FString();}
bool UDominonlineRewardWidget::AdEnabledForTest() const {return Ad && Ad->GetIsEnabled();}
#endif
