#include "DominonlineInventoryWidget.h"
#include "DominoUiKit.h"
#include "DominoGlass.h"
#include "DominoUiMotion.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Components/ScrollBoxSlot.h"
#include "DominoText.h"
#include "DominoGuestFeature.h"
#include "Internationalization/Internationalization.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineNameRenderer.h"
#include "DominoPresentationStyle.h"
#include "DominoStitchBackdrop.h"
#include "DominoMobilePresentation.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/GameInstance.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/EditableTextBox.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CanvasPanel.h"
#include "InputCoreTypes.h"
namespace
{
 const FLinearColor RarityRare=FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("7FB8FF"))), RarityEpic=FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("C69CFF"))), RarityExclusive=FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("FF9E7A")));
 const FLinearColor InventoryWalnut=DominoPresentationStyle::GlassSheet,InventoryGold=DominoPresentationStyle::AntiqueGold,InventoryIvory=DominoPresentationStyle::Ivory;
 bool InventoryPortrait(UWidgetTree* Tree)
 {const auto* Owner=Tree->GetTypedOuter<UDominonlineInventoryWidget>();return Owner&&Owner->IsPortraitPresentation();}
 int32 InventoryFontSize(UWidgetTree* Tree,int32 Size){return FMath::Max(15,Size);}
 UTextBlock* InventoryLabel(UWidgetTree* Tree,const FString& Text,int32 Size=18,bool bAuthored=true)
 {auto* L=Tree->ConstructWidget<UTextBlock>();if(Size>=24)DominoPresentationStyle::BrandText(L,InventoryFontSize(Tree,Size));else DominoPresentationStyle::Text(L,InventoryFontSize(Tree,Size));L->SetText(bAuthored?DominoText::Text(Text):FText::AsCultureInvariant(Text));L->SetColorAndOpacity(InventoryIvory);L->SetAutoWrapText(true);return L;}
 UButton* InventoryButton(UWidgetTree* Tree,const FString& Text)
 {auto* B=Tree->ConstructWidget<UButton>();DominoUi::StyleButton(B,DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(B);auto S=B->GetStyle();const float Vertical=16.f;S.SetNormalPadding(FMargin(14,Vertical)).SetPressedPadding(FMargin(14,Vertical));B->SetStyle(S);auto* L=InventoryLabel(Tree,Text,17);L->SetAutoWrapText(true);L->SetJustification(ETextJustify::Center);L->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(L);return B;}
}
void UDominonlineCosmeticActionButton::Configure(UDominonlineInventorySubsystem* InInventory,const FString& InKey,const FString& InCategory,int32 InAction)
{Inventory=InInventory;Key=InKey;Category=InCategory;Action=InAction;OnClicked.AddUniqueDynamic(this,&UDominonlineCosmeticActionButton::HandleAction);}
void UDominonlineCosmeticActionButton::HandleAction()
{
 if(Shop && !Shop->EnsureSessionReady())return;
 if(!Inventory)return;
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest((Action==0?TEXT("buy:"):Action==1?TEXT("equip:"):TEXT("unequip:"))+Key);
#endif
 if(Action==0){if(Shop)Shop->BeginBuy(Key);}else if(Action==1)Inventory->Equip(Key,Category);else if(Action==2)Inventory->Unequip(Category);else if(Action==3){if(Shop)Shop->BeginGift(Key);}else if(Action==4){if(Shop)Shop->ReadGift(Key);}
}
TSharedRef<SWidget> UDominonlineInventoryWidget::RebuildWidget()
{if(WidgetTree && !WidgetTree->RootWidget)Build();return Super::RebuildWidget();}
void UDominonlineInventoryWidget::NativeConstruct()
{Super::NativeConstruct();MenuLayerGuard.Acquire(this);FInternationalization::Get().OnCultureChanged().AddWeakLambda(this,[this](){Refresh();});auto* GI=GetGameInstance();AccountSession=GI?GI->GetSubsystem<UDominonlineAccountSubsystem>():nullptr;Inventory=GI?GI->GetSubsystem<UDominonlineInventorySubsystem>():nullptr;Gifts=GI?GI->GetSubsystem<UDominonlineGiftSubsystem>():nullptr;if(AccountSession){AccountSession->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::HandleAccountState);AccountSession->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);}if(Inventory)Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);if(Gifts)Gifts->OnGiftChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);Refresh();SetKeyboardFocus();}
void UDominonlineInventoryWidget::NativeDestruct()
{FInternationalization::Get().OnCultureChanged().RemoveAll(this);if(AccountSession){AccountSession->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::HandleAccountState);AccountSession->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);}if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);if(Gifts)Gifts->OnGiftChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);AccountSession=nullptr;Inventory=nullptr;Gifts=nullptr;MenuLayerGuard.Release();Super::NativeDestruct();}
void UDominonlineInventoryWidget::HandleAccountState(EDominonlineAuthState){Refresh();}
void UDominonlineInventoryWidget::Build()
{
 const FVector2D InitialViewport=UWidgetLayoutLibrary::GetViewportSize(this);bPortraitLayout=InitialViewport.X>0.f&&InitialViewport.Y>InitialViewport.X;
 SetIsFocusable(true);
 auto* Canvas=DominoPresentationStyle::LandscapeCanvas(WidgetTree);DesignSize=Cast<USizeBox>(Canvas->GetParent());
 auto* Background=WidgetTree->ConstructWidget<UBorder>();Background->SetBrushColor(DominoPresentationStyle::MenuTint);Background->SetVisibility(ESlateVisibility::HitTestInvisible);auto* BackgroundSlot=Canvas->AddChildToCanvas(Background);BackgroundSlot->SetAnchors(FAnchors(0,0,1,1));BackgroundSlot->SetOffsets(FMargin(-1200.f));
 auto* StitchBg=WidgetTree->ConstructWidget<UDominoStitchBackdrop>();StitchBg->SetVisibility(ESlateVisibility::HitTestInvisible);auto* StitchSlot=Canvas->AddChildToCanvas(StitchBg);StitchSlot->SetAnchors(FAnchors(0,0,1,1));StitchSlot->SetOffsets(FMargin(-1200.f));
 auto* Panel=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong);LayoutPanel=Panel;DominoUiMotion::EnterPanel(Panel);Panel->SetPadding(FMargin(24));auto* PanelSlot=Canvas->AddChildToCanvas(Panel);PanelSlot->SetAnchors(FAnchors(0,0,1,1));PanelSlot->SetOffsets(FMargin(24));
 auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Panel->SetContent(Content);
 auto* Reload=DominoUi::MakeButton(*WidgetTree,DominoUi::EButtonKind::Ghost,DominoText::Text(TEXT("Yenilə")),false);
 Reload->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Retry);
 UButton* BackButton=nullptr;
 Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Mağaza")),true,bPortraitLayout,Reload,&BackButton))->SetPadding(FMargin(0,0,0,8));
 BackButton->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Close);
 ShopNavigation=WidgetTree->ConstructWidget<UVerticalBox>();Content->AddChildToVerticalBox(ShopNavigation)->SetPadding(FMargin(0,2));
 TArray<UButton*> Segments;
 DominoUi::MakeSegmentedTabs(*WidgetTree,{DominoText::Text(TEXT("Mağaza")),DominoText::Text(TEXT("Əşyalarım")),DominoText::Text(TEXT("Hədiyyələr"))},false,&Segments);
 // Tab captions are single long words ("Əşyalarım", "Hədiyyələr"): a smaller base size keeps them inside a third of a phone width.
 for(UButton* Segment:Segments)if(auto* Caption=Cast<UTextBlock>(Segment->GetContent())){auto Font=Caption->GetFont();Font.Size=16;Caption->SetFont(Font);}
 ShopTabButtons.SetNum(5);
 ShopTabButtons[0]=Segments[0];ShopTabButtons[1]=Segments[1];ShopTabButtons[4]=Segments[2];
 ShopTabButtons[2]=InventoryButton(WidgetTree,TEXT("Göndərilən"));ShopTabButtons[3]=InventoryButton(WidgetTree,TEXT("Gələn"));
 ShopTabButtons[0]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::ShopView);ShopTabButtons[1]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::MineView);ShopTabButtons[2]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::SentView);ShopTabButtons[4]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::ReceivedView);ShopTabButtons[3]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::ReceivedView);LayoutShopNavigation();
 auto* Showcase=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);Showcase->SetPadding(FMargin(12,6));Content->AddChildToVerticalBox(Showcase)->SetPadding(FMargin(0,2,0,4));auto* ShowcaseContent=WidgetTree->ConstructWidget<UHorizontalBox>();Showcase->SetContent(ShowcaseContent);
 Balance=InventoryLabel(WidgetTree,FString(),18);Balance->SetColorAndOpacity(DominoPresentationStyle::TextDim);auto* BalanceSlot=ShowcaseContent->AddChildToHorizontalBox(Balance);BalanceSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));BalanceSlot->SetVerticalAlignment(VAlign_Center);
 Preview=InventoryLabel(WidgetTree,FString(),22);Preview->SetAutoWrapText(false);Preview->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);PreviewFrame=WidgetTree->ConstructWidget<USizeBox>();PreviewFrame->SetWidthOverride(bPortraitLayout?180.f:280.f);PreviewFrame->SetContent(Preview);ShowcaseContent->AddChildToHorizontalBox(PreviewFrame)->SetVerticalAlignment(VAlign_Center);
 UTextBlock* CoinText=nullptr;
 ShowcaseContent->AddChildToHorizontalBox(DominoUi::MakeChip(*WidgetTree,FText::GetEmpty(),DominoUi::EChipTone::Gold,18,NAME_None,&CoinText))->SetPadding(FMargin(8,0));
 CoinBalance=CoinText;CoinText->SetAutoWrapText(false);CoinText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
 auto* Filters=WidgetTree->ConstructWidget<UVerticalBox>();CategoryFilters=Filters;Content->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0,0,0,4));
 const TArray<FString> Captions={TEXT("Ad"),TEXT("Masa"),TEXT("İçki"),TEXT("Çərəz"),TEXT("Qəlyan, nişan")};
 CategoryFilterButtons.Reset();
 for(const auto& Caption:Captions)CategoryFilterButtons.Add(InventoryButton(WidgetTree,Caption));
 CategoryFilterButtons[0]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Names);CategoryFilterButtons[1]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Tables);
 CategoryFilterButtons[2]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Drinks);CategoryFilterButtons[3]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Snacks);CategoryFilterButtons[4]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Special);
 LayoutCategoryFilters();
 auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);Scroll->SetAnimateWheelScrolling(false);
 DominoPresentationStyle::ScrollContent(Scroll);Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);Scroll->SetAllowOverscroll(false);
 Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));Cards=WidgetTree->ConstructWidget<UWrapBox>();Cards->SetExplicitWrapSize(true);Cards->SetWrapSize(bPortraitLayout?608.f:1168.f);Cast<UScrollBoxSlot>(Scroll->AddChild(Cards))->SetPadding(FMargin(8));
 UButton* Prev=nullptr;UButton* Next=nullptr;UTextBlock* PageText=nullptr;
 Pager=DominoUi::MakePager(*WidgetTree,TEXT("Shop"),Prev,PageText,Next);PagePrev=Prev;PageNext=Next;PageLabel=PageText;
 Prev->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::PreviousPage);Next->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::NextPage);
 Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);
 Status=InventoryLabel(WidgetTree,FString(),17);Status->SetAutoWrapText(false);Status->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0,4));
 BaseFontSizes.Reset();WidgetTree->ForEachWidget([this](UWidget* W){if(auto* T=Cast<UTextBlock>(W))BaseFontSizes.Add(T,bPortraitLayout?FMath::Max(10,FMath::RoundToInt(T->GetFont().Size/1.5f)):T->GetFont().Size);});
 const FVector2D Viewport=UWidgetLayoutLibrary::GetViewportSize(this);UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X),FMath::RoundToInt(Viewport.Y)));
}

void UDominonlineInventoryWidget::NativeTick(const FGeometry& Geometry,float Delta)
{Super::NativeTick(Geometry,Delta);if(Status)Status->SetVisibility(Status->GetText().IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);const FVector2D Size=Geometry.GetLocalSize();UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X),FMath::RoundToInt(Size.Y)));}
void UDominonlineInventoryWidget::LayoutShopNavigation()
{
 if(!ShopNavigation)return;
 for(const auto& Button:ShopTabButtons)if(Button)Button->RemoveFromParent();ShopNavigation->ClearChildren();
 auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();
 for(int32 Index:{0,1,4}){auto* TabSlot=Row->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree,ShopTabButtons[Index]));TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));TabSlot->SetPadding(FMargin(3,0));}
 ShopNavigation->AddChildToVerticalBox(Row);
 GiftNavigation=WidgetTree->ConstructWidget<UHorizontalBox>();ShopNavigation->AddChildToVerticalBox(GiftNavigation)->SetPadding(FMargin(0,8));
 for(int32 Index:{3,2}){auto* TabSlot=GiftNavigation->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree,ShopTabButtons[Index]));TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));TabSlot->SetPadding(FMargin(3,0));}
 GiftNavigation->SetVisibility(View>=2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
}
void UDominonlineInventoryWidget::LayoutCategoryFilters()
{
 if(!CategoryFilters)return;
 for(const auto& Button:CategoryFilterButtons)if(Button)Button->RemoveFromParent();CategoryFilters->ClearChildren();
 auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();CategoryFilters->AddChildToVerticalBox(Row);
 // The last caption ("Qəlyan, nişan") is the longest: it gets a wider share so it stays on one line and the row keeps one button height.
 for(const auto& Button:CategoryFilterButtons){if(Button==CategoryFilterButtons[1])continue;auto* FilterSlot=Row->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree,Button));FSlateChildSize FilterSize(ESlateSizeRule::Fill);FilterSize.Value=Button==CategoryFilterButtons.Last()?1.7f:1.f;FilterSlot->SetSize(FilterSize);FilterSlot->SetPadding(FMargin(3,0));}

}
FReply UDominonlineInventoryWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{if(Event.GetKey()==EKeys::Escape||Event.GetKey()==EKeys::Android_Back){Close();return FReply::Handled();}return Super::NativeOnPreviewKeyDown(Geometry,Event);}
void UDominonlineInventoryWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
 if(!DesignSize||Viewport.X<=0||Viewport.Y<=0||Viewport==LastLayoutViewport)return;
 const bool Portrait=DominoMobilePresentation::IsPortrait(Viewport);const bool Changed=Portrait!=bPortraitLayout;LastLayoutViewport=Viewport;bPortraitLayout=Portrait;
 const FVector2D Design=DominoMobilePresentation::DesignSize(Viewport);DesignSize->SetWidthOverride(Design.X);DesignSize->SetHeightOverride(Design.Y);
 if(PreviewFrame)PreviewFrame->SetWidthOverride(Portrait?180.f:280.f);
 if(Changed){PageIndex=0;LayoutShopNavigation();LayoutCategoryFilters();if(Inventory)Refresh();}
}
void UDominonlineInventoryWidget::Refresh()
{
 if(!Cards)return;
 if(Pager)Pager->SetVisibility(ESlateVisibility::Collapsed);
 Cards->SetWrapSize(bPortraitLayout?608.f:1168.f);
 if(!AccountSession || AccountSession->IsOfflineGuest() || !AccountSession->HasSession())
 {
  Modal=0;SelectedKey.Empty();SelectedRecipient.Empty();SearchText.Empty();GiftMessage.Empty();UsernameEdit=nullptr;MessageEdit=nullptr;
  Cards->ClearChildren();Cards->SetIsEnabled(true);Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,DominoGuestFeature::Message(),24));
  Status->SetText(DominoText::Text(DominoGuestFeature::Message()));Balance->SetText(FText::GetEmpty());CoinBalance->SetText(FText::GetEmpty());
  ShopNavigation->SetVisibility(ESlateVisibility::Collapsed);CategoryFilters->SetVisibility(ESlateVisibility::Collapsed);Preview->SetVisibility(ESlateVisibility::Collapsed);
  return;
 }
 // Token/profile verification can temporarily leave a signed-in player non-ready.
 // Keep the current purchase/gift form and typed input while all account actions wait.
 if(!AccountSession->IsReady())
 {
  Cards->SetIsEnabled(false);ShopNavigation->SetIsEnabled(false);CategoryFilters->SetIsEnabled(false);
  const FString AccountMessage=AccountSession->GetUserMessage();
  Status->SetText(DominoText::Text(AccountSession->GetAuthState()==EDominonlineAuthState::AuthError&&!AccountMessage.IsEmpty()?AccountMessage:TEXT("Sorğu yoxlanılır…")));
  return;
 }
 Cards->SetIsEnabled(true);ShopNavigation->SetIsEnabled(true);CategoryFilters->SetIsEnabled(true);
 if(!Inventory)return;
 if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();if(MessageEdit)GiftMessage=MessageEdit->GetText().ToString();UsernameEdit=nullptr;MessageEdit=nullptr;
 Cards->ClearChildren();auto Snapshot=Inventory->GetSnapshot();const auto* Account=AccountSession.Get();
 if(Account && Account->IsReady())
 {
  const auto P=Account->GetProfile();Balance->SetText(DominoText::Text(DominoText::Format(TEXT("Səviyyə %d  ·  %lld XP"),P.Level,static_cast<long long>(P.XP))));
  CoinBalance->SetText(DominoText::Text(DominoText::Format(TEXT("%lld Coin"),static_cast<long long>(P.Coins))));
  DominonlineNameRenderer::Apply(Preview,P.DisplayName,Inventory->GetEquippedNameStyle());DominoUi::SingleLine(Preview);DominoUi::SingleLine(Balance);
 }
 const bool Busy=Inventory->IsBusy() || !Account || !Account->IsReady() || (Gifts&&Gifts->IsBusy());
 const FString GiftStatus=Gifts?Gifts->GetUserMessage():FString();
 Status->SetText(DominoText::Text(Busy?TEXT("Sorğu yoxlanılır…"):Inventory->HasPendingPurchase()?TEXT("Əvvəlki alışın nəticəsi məlum deyil. YENİLƏ düyməsi ilə yenidən yoxlayın."):!GiftStatus.IsEmpty()?GiftStatus:Inventory->GetUserMessage()));
 if(Gifts&&(Modal==2||Modal==3)&&!Gifts->GetReceipt().GiftId.IsEmpty()&&Gifts->GetReceipt().GiftId!=PreviousReceipt)Modal=4;
 ShopNavigation->SetVisibility(Modal==0?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 CategoryFilters->SetVisibility(Modal==0&&View<2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 Preview->SetVisibility(Modal==0&&View<2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 auto StyleTab=[this](UButton* B,bool Selected){DominoUi::StyleTile(B,Selected);auto Style=B->GetStyle();const float Vertical=16.f;Style.SetNormalPadding(FMargin(8,Vertical)).SetPressedPadding(FMargin(8,Vertical));B->SetStyle(Style);};
 for(int32 Tab=0;Tab<ShopTabButtons.Num();++Tab)if(auto* B=ShopTabButtons[Tab].Get())StyleTab(B,Tab==View||(Tab==4&&View>=2));
 if(GiftNavigation)GiftNavigation->SetVisibility(Modal==0&&View>=2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 const TArray<FString> FilterKeys={TEXT("name_style"),TEXT("table_prop"),TEXT("drink"),TEXT("snack"),TEXT("special")};
 for(int32 Tab=0;Tab<CategoryFilterButtons.Num()&&Tab<FilterKeys.Num();++Tab)if(auto* B=CategoryFilterButtons[Tab].Get()){StyleTab(B,Filter==FilterKeys[Tab]);if(auto* Caption=Cast<UTextBlock>(B->GetContent())){auto Font=Caption->GetFont();Font.Size=bPortraitLayout?18:17;Caption->SetFont(Font);Caption->SetAutoWrapText(false);Caption->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);}}
 if(Balance&&Balance->GetParent()&&Balance->GetParent()->GetParent())Balance->GetParent()->GetParent()->SetVisibility(Modal==0&&View<2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 if(Modal==0)AnimatedModal=0;
 if(Modal!=0){BuildModal();return;}if(View>=2){BuildHistory();return;}
 Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,Filter==TEXT("drink")?TEXT("Masada: sağ əlinizdə · yenisini seçəndə əvvəlki əvəz olunur"):Filter==TEXT("snack")?TEXT("Masada: sol əlinizdə · yenisini seçəndə əvvəlki əvəz olunur"):Filter==TEXT("special")?TEXT("Qəlyan kreslonun sağında durur · yenisini seçəndə əvvəlki əvəz olunur"):View==1?TEXT("Əşyalarım · sahib olduğunuz əşyalar"):TEXT("Mağaza · yeni nüsxə alın və ya hədiyyə edin"),16))->SetFillSpanWhenLessThan(2000.f);
 if(View==0)Snapshot.Catalog.StableSort([](const auto& A,const auto& B){return !A.bOwned&&B.bOwned;});
 TArray<UWidget*> RevealedCards;
 const auto Matches=[this](const auto& I){const bool Match=Filter==TEXT("special")?I.Category!=TEXT("name_style")&&I.Category!=TEXT("table_prop")&&I.Category!=TEXT("drink")&&I.Category!=TEXT("snack"):I.Category==Filter;return Match&&(View!=1||I.bOwned);};
 PageItems=0;for(const auto& I:Snapshot.Catalog)if(Matches(I))++PageItems;
 const int32 PerPage=4;
 DominoUi::UpdatePager(Pager,PagePrev,PageLabel,PageNext,PageIndex,PageItems,PerPage);
 int32 VisibleItems=0;for(const auto& I:Snapshot.Catalog)
 {
  const bool Match=Filter.Equals(TEXT("special"),ESearchCase::CaseSensitive)
   ? !I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("table_prop"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("drink"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("snack"),ESearchCase::CaseSensitive)
   : I.Category.Equals(Filter,ESearchCase::CaseSensitive);
  if(!Match||(View==1&&!I.bOwned))continue;
  const int32 ItemIndex=VisibleItems++;if(ItemIndex<PageIndex*PerPage||ItemIndex>=(PageIndex+1)*PerPage)continue;
  auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);Card->SetPadding(FMargin(12));auto* TileSize=WidgetTree->ConstructWidget<USizeBox>();TileSize->SetWidthOverride(bPortraitLayout?288.f:272.f);TileSize->SetHeightOverride(bPortraitLayout?280.f:240.f);TileSize->SetContent(Card);Cards->AddChildToWrapBox(TileSize)->SetPadding(FMargin(8));RevealedCards.Add(Card);
  auto* Body=WidgetTree->ConstructWidget<UVerticalBox>();Card->SetContent(Body);auto* Details=WidgetTree->ConstructWidget<UVerticalBox>();Body->AddChildToVerticalBox(Details)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));auto* Actions=WidgetTree->ConstructWidget<UHorizontalBox>();Body->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0,10,0,0));
  auto* TitleRow=WidgetTree->ConstructWidget<UHorizontalBox>();Details->AddChildToVerticalBox(TitleRow);
  // Each category gets its own picture until per-item thumbnails exist.
  const EDominoPresentationGlyph ItemGlyph=I.bTournamentExclusive?EDominoPresentationGlyph::Trophy:I.Category==TEXT("name_style")?EDominoPresentationGlyph::Tag:I.Category==TEXT("table_prop")?EDominoPresentationGlyph::Domino:I.Category==TEXT("drink")?EDominoPresentationGlyph::Tea:I.Category==TEXT("snack")?EDominoPresentationGlyph::Bowl:I.Category==TEXT("smoking_prop")||I.ItemKey.Contains(TEXT("hookah"))?EDominoPresentationGlyph::Hookah:EDominoPresentationGlyph::Ornament;
  auto* Icon=WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();Icon->Configure(ItemGlyph,28.f,DominoPresentationStyle::Mint);TitleRow->AddChildToHorizontalBox(Icon)->SetPadding(FMargin(0,0,8,0));
  auto* Name=InventoryLabel(WidgetTree,I.DisplayName,22);if(I.Category==TEXT("name_style"))DominonlineNameRenderer::Apply(Name,I.DisplayName,I.NameStyle);Name->SetAutoWrapText(false);Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);TitleRow->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  const FString Owned=DominoText::String(I.bEquipped?TEXT("Seçilib"):I.bOwned?TEXT("Sizindir"):I.bLockedByLevel?TEXT("Bağlıdır"):TEXT("Əldə edilməyib"));
  const FString Price=I.bHasCoinPrice?DominoText::Format(TEXT("%lld Coin"),static_cast<long long>(I.CoinPrice)):DominoText::String(TEXT("Xüsusi mükafat"));
  const TMap<FString,FString> Rarities={{TEXT("common"),TEXT("Adi")},{TEXT("uncommon"),TEXT("Fərqli")},{TEXT("rare"),TEXT("Nadir")},{TEXT("epic"),TEXT("Epik")},{TEXT("legendary"),TEXT("Əfsanəvi")},{TEXT("exclusive"),TEXT("Eksklüziv")}};
  const FString* Rarity=Rarities.Find(I.Rarity);
  // Rarity stays on its chip; equipped cards use only the mint selection rim.
  const TMap<FString,FLinearColor> RarityRims={{TEXT("uncommon"),DominoPresentationStyle::Secondary},{TEXT("rare"),RarityRare},{TEXT("epic"),RarityEpic},{TEXT("legendary"),DominoPresentationStyle::AntiqueGold},{TEXT("exclusive"),RarityExclusive}};
  if(I.bEquipped)Card->SetAccentRim(DominoPresentationStyle::Mint,2.f);else if(const auto* Rim=RarityRims.Find(I.Rarity))Card->SetAccentRim(*Rim,1.f);
  if(const auto* Rim=RarityRims.Find(I.Rarity))Icon->Configure(ItemGlyph,28.f,*Rim);
  const FString RarityText=Rarity?DominoText::String(*Rarity):I.Rarity;
  auto* Ownership=InventoryLabel(WidgetTree,FString(),15);
  // Price has its own chip; the remaining metadata occupies one secondary line.
  Ownership->SetText(FText::AsCultureInvariant(RarityText+TEXT(" · ")+DominoText::Format(TEXT("Səviyyə %d"),I.RequiredLevel)+TEXT(" · ")+Owned));
  DominoUi::SingleLine(Ownership);Ownership->SetClipping(EWidgetClipping::ClipToBounds);Details->AddChildToVerticalBox(Ownership)->SetPadding(FMargin(0,6));
  // Owned items need no price: Əşyalarım shows none, the shop shows the gift price when the item can still be gifted.
  const bool OwnedOnce=I.bOwned&&!I.bStackable;
  const FString ChipText=OwnedOnce&&I.bGiftable&&I.bHasCoinPrice?DominoText::Format(TEXT("Hədiyyə: %lld Coin"),static_cast<long long>(I.CoinPrice)):Price;
  UTextBlock* PriceText=nullptr;auto* PriceChip=DominoUi::MakeChip(*WidgetTree,DominoText::Text(ChipText),DominoUi::EChipTone::Gold,15,NAME_None,&PriceText);PriceText->SetAutoWrapText(false);Details->AddChildToVerticalBox(PriceChip)->SetHorizontalAlignment(HAlign_Left);
  if(View==1||(OwnedOnce&&!(I.bGiftable&&I.bHasCoinPrice)))PriceChip->SetVisibility(ESlateVisibility::Collapsed);
  if(I.bTournamentExclusive)DominoUi::ReadableToolTip(Ownership,DominoText::Text(TEXT("Turnir mükafatı · Eksklüziv")));
  auto* Desc=InventoryLabel(WidgetTree,I.Description,15);DominoUi::SingleLine(Desc);Desc->SetClipping(EWidgetClipping::ClipToBounds);Details->AddChildToVerticalBox(Desc)->SetPadding(FMargin(0,5));
  auto Action=[&](const TCHAR* Caption,int32 Kind,bool Enabled)
  {
   auto* B=WidgetTree->ConstructWidget<UDominonlineCosmeticActionButton>();B->Configure(Inventory,I.ItemKey,I.Category,Kind);B->SetShop(this);
   DominoUi::StyleButton(B,Kind==0?DominoUi::EButtonKind::Primary:DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(B);auto S=B->GetStyle();const float Vertical=16.f;S.SetNormalPadding(FMargin(8,Vertical)).SetPressedPadding(FMargin(8,Vertical));B->SetStyle(S);
   auto* L=InventoryLabel(WidgetTree,Caption,18);L->SetJustification(ETextJustify::Center);L->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(L);if(!bPortraitLayout){auto Font=L->GetFont();Font.Size=16;L->SetFont(Font);}B->SetIsEnabled(!Busy&&Enabled);
   auto* ActionSlot=Actions->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree,B));ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));ActionSlot->SetPadding(FMargin(4,0));
  };
  const bool CoinAllowed=I.bCoinPurchasable&&I.bHasCoinPrice&&!I.bAdminGrantOnly&&(!I.bTournamentExclusive||I.bTournamentCoinPurchase)&&!I.bLockedByLevel&&(!I.bSeasonPass||I.bSeasonSaleOpen);
  // Season rewards are earned on the season track, never sold; say so instead of a dead price.
  if(!I.SeasonKey.IsEmpty()&&!I.bSeasonPass&&!I.bOwned){Ownership->SetText(DominoText::Text(TEXT("Season reward · earned by playing")));Ownership->SetColorAndOpacity(DominoPresentationStyle::TextDim);}
  if(I.bSeasonPass&&!I.bSeasonSaleOpen&&!I.bOwned){Ownership->SetText(DominoText::Text(TEXT("Sold only during the season")));Ownership->SetColorAndOpacity(DominoPresentationStyle::TextDim);}
  const bool EnoughCoins=Account&&Account->GetProfile().Coins>=I.CoinPrice;
  if(CoinAllowed&&EnoughCoins&&(!I.bOwned||I.bStackable))Action(TEXT("Al"),0,Inventory->CanPurchase(I.ItemKey)&&!(Gifts&&Gifts->HasPendingGift()));
  if(CoinAllowed&&EnoughCoins&&I.bGiftable)Action(TEXT("Hədiyyə"),3,!Inventory->HasPendingPurchase()&&Gifts&&Gifts->CanGift(I.ItemKey));
  if(CoinAllowed&&!EnoughCoins){Ownership->SetText(DominoText::Text(TEXT("Coin balansı kifayət etmir")));Ownership->SetColorAndOpacity(DominoPresentationStyle::DangerText);}
  if(I.bOwned&&!I.bLockedByLevel&&I.ItemKey!=TEXT("name_standard")&&!I.bSeasonPass)Action(I.bEquipped?TEXT("Çıxar"):TEXT("Seç"),I.bEquipped?2:1,!Inventory->HasPendingPurchase()&&(I.bEquipped||Inventory->CanEquip(I.ItemKey)));
 }
 if(VisibleItems>0&&(AnimatedView!=View||AnimatedFilter!=Filter)){DominoUiMotion::Stagger(RevealedCards);AnimatedView=View;AnimatedFilter=Filter;}
 if(VisibleItems==0)Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,Busy?TEXT("Yüklənir…"):TEXT("Bu bölmədə hələ əşya yoxdur."),20));
}
bool UDominonlineInventoryWidget::EnsureSessionReady()
{if(AccountSession&&AccountSession->IsReady())return true;Refresh();return false;}
void UDominonlineInventoryWidget::Close(){if(Modal!=0){CancelModal();return;}if(Inventory){
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("close"));
#endif
 Inventory->HideCosmetics();}RemoveFromParent();}
void UDominonlineInventoryWidget::Retry(){if(AccountSession&&AccountSession->HasSession()&&AccountSession->GetAuthState()==EDominonlineAuthState::AuthError&&!AccountSession->IsBusy()){AccountSession->RetryConnection();return;}if(!EnsureSessionReady())return;if(Gifts&&Gifts->HasPendingGift())Gifts->RetryPending();else{if(Inventory)Inventory->Retry();if(Gifts)Gifts->RefreshHistory();}}
void UDominonlineInventoryWidget::Names(){PageIndex=0;Filter=TEXT("name_style");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:name_style"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Tables(){PageIndex=0;Filter=TEXT("table_prop");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:table_prop"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Drinks(){PageIndex=0;Filter=TEXT("drink");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:drink"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Snacks(){PageIndex=0;Filter=TEXT("snack");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:snack"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Special(){PageIndex=0;Filter=TEXT("special");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:special"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::ShopView(){PageIndex=0;View=0;Modal=0;Refresh();}
void UDominonlineInventoryWidget::MineView(){PageIndex=0;View=1;Modal=0;Refresh();}
void UDominonlineInventoryWidget::SentView(){PageIndex=0;if(!EnsureSessionReady())return;View=2;Modal=0;Refresh();if(Gifts)Gifts->RefreshHistory();}
void UDominonlineInventoryWidget::ReceivedView(){PageIndex=0;if(!EnsureSessionReady())return;View=3;Modal=0;Refresh();if(Gifts)Gifts->RefreshHistory();}
void UDominonlineInventoryWidget::BeginBuy(const FString& Key)
{if(!EnsureSessionReady())return;if(!Inventory||!Inventory->CanPurchase(Key)||(Gifts&&(Gifts->IsBusy()||Gifts->HasPendingGift())))return;const auto* I=Inventory->FindItem(Key);if(!I)return;SelectedKey=Key;QuotedCost=I->CoinPrice;Modal=1;Refresh();}
void UDominonlineInventoryWidget::BeginGift(const FString& Key)
{if(!EnsureSessionReady())return;if(!Inventory||Inventory->HasPendingPurchase()||!Gifts||!Gifts->CanGift(Key))return;const auto* I=Inventory->FindItem(Key);if(!I)return;SelectedKey=Key;QuotedCost=I->CoinPrice;SelectedRecipient.Empty();SearchText.Empty();GiftMessage.Empty();PreviousReceipt=Gifts->GetReceipt().GiftId;Modal=2;Refresh();}
void UDominonlineInventoryWidget::FindRecipient()
{if(!EnsureSessionReady())return;if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();if(Gifts)Gifts->Lookup(SearchText);}
void UDominonlineInventoryWidget::SelectRecipient()
{
 if(!EnsureSessionReady())return;
 if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();
 if(!Gifts||Gifts->IsBusy()||Gifts->GetRecipients().Num()!=1)return;const auto& R=Gifts->GetRecipients()[0];
 if(!R.Username.Equals(SearchText.TrimStartAndEnd(),ESearchCase::IgnoreCase)||R.UserId.Equals(GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>()->GetProfile().UserId,ESearchCase::IgnoreCase))return;
 SelectedRecipient=R.UserId;Modal=3;Refresh();
}
void UDominonlineInventoryWidget::Confirm()
{
 if(!EnsureSessionReady())return;
 if(!Inventory||!Gifts||Gifts->IsBusy()||Inventory->IsBusy())return;const auto* I=Inventory->FindItem(SelectedKey);if(!I)return;
 if(I->CoinPrice!=QuotedCost){QuotedCost=I->CoinPrice;Refresh();Status->SetText(DominoText::Text(TEXT("Qiymət dəyişib. Yeni qiyməti yoxlayıb təsdiqləyin.")));return;}
 if(Modal==1){if(!Inventory->CanPurchase(SelectedKey)||Gifts->HasPendingGift())return;Modal=0;Inventory->Purchase(SelectedKey);Refresh();}
 else if(Modal==3){if(MessageEdit)GiftMessage=MessageEdit->GetText().ToString();Gifts->SendGift(SelectedKey,SelectedRecipient,GiftMessage);}
}
void UDominonlineInventoryWidget::CancelModal(){if(Gifts&&Gifts->GetGiftState()==EDominonlineGiftState::Sending)return;Modal=0;SelectedRecipient.Empty();Refresh();}
void UDominonlineInventoryWidget::ReadGift(const FString& Id){if(!EnsureSessionReady())return;if(Gifts)Gifts->MarkRead(Id);}
void UDominonlineInventoryWidget::BuildModal()
{
 const auto* I=Inventory->FindItem(SelectedKey);auto* Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 if(!I||!Account)return;
 auto* Box=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong);if(AnimatedModal!=Modal){DominoUiMotion::EnterPanel(Box);AnimatedModal=Modal;}Box->SetPadding(FMargin(18));Cards->AddChildToWrapBox(Box)->SetFillSpanWhenLessThan(2000.f);
 auto* Form=WidgetTree->ConstructWidget<UVerticalBox>();Box->SetContent(Form);
 auto Label=[&](const FString& Text,int32 Size=20){auto* L=InventoryLabel(WidgetTree,Text,Size);Form->AddChildToVerticalBox(L)->SetPadding(FMargin(0,2));return L;};
 auto Button=[&](const TCHAR* Text){auto* B=InventoryButton(WidgetTree,Text);Form->AddChildToVerticalBox(DominoUi::TouchTarget(*WidgetTree,B))->SetPadding(FMargin(0,5));return B;};
 auto Input=[&](const TCHAR* Hint,const FString& Value){auto* E=WidgetTree->ConstructWidget<UEditableTextBox>();DominoPresentationStyle::Input(E);E->SetHintText(DominoText::Text(Hint));E->SetText(FText::AsCultureInvariant(Value));auto Style=E->GetWidgetStyle();auto* FontLabel=InventoryLabel(WidgetTree,FString(),20);Style.SetFont(FontLabel->GetFont());const FSlateColor Ink(DominoPresentationStyle::Ivory);Style.SetForegroundColor(Ink).SetFocusedForegroundColor(Ink);Style.TextStyle.SetColorAndOpacity(Ink);E->SetWidgetStyle(Style);auto* Size=WidgetTree->ConstructWidget<USizeBox>();Size->SetHeightOverride(56.f);Size->AddChild(E);Form->AddChildToVerticalBox(Size)->SetPadding(FMargin(0,6));return E;};
 const bool Busy=Inventory->IsBusy()||Gifts->IsBusy()||!Account->IsReady();
 if(Modal==4){Label(TEXT("Hədiyyə göndərildi"),28);Label(I->DisplayName,24);Label(DominoText::Format(TEXT("Alıcı: @%s"),*Gifts->GetReceipt().Username));Label(TEXT("Yeni nüsxə alıcıya çatdı. Sizin əşyanız saxlanıldı."),18);auto* B=Button(TEXT("MAĞAZAYA QAYIT"));B->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::CancelModal);return;}
 Label(Modal==1?TEXT("Alışı təsdiqləyin"):Modal==2?TEXT("Hədiyyə · alıcı axtarışı"):TEXT("Hədiyyəni təsdiqləyin"),26);
 auto* Name=Label(I->DisplayName,24);if(I->Category==TEXT("name_style"))DominonlineNameRenderer::Apply(Name,Account->GetProfile().DisplayName+TEXT(" · ")+I->DisplayName,I->NameStyle);
 if(Modal==2){
  Label(TEXT("Dəqiq istifadəçi adı ilə axtarın. E-poçt istifadə edilmir."),18);UsernameEdit=Input(TEXT("İstifadəçi adı"),SearchText);
  auto* Find=Button(TEXT("ALICI AXTAR"));Find->SetIsEnabled(!Busy&&!Gifts->HasPendingGift());Find->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::FindRecipient);
  if(Gifts->GetRecipients().Num()==1){const auto& R=Gifts->GetRecipients()[0];if(R.Username.Equals(SearchText.TrimStartAndEnd(),ESearchCase::IgnoreCase)){
   Label(DominoText::Format(TEXT("%s  ·  @%s  ·  Səviyyə %d"),*R.DisplayName,*R.Username,R.Level));auto* Select=Button(TEXT("BU ALICINI SEÇ"));Select->SetIsEnabled(!Busy&&!R.UserId.Equals(Account->GetProfile().UserId,ESearchCase::IgnoreCase));Select->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::SelectRecipient);
  }}
 }else{
  if(Modal==3){const auto* R=Gifts->GetRecipients().FindByPredicate([&](const auto& V){return V.UserId==SelectedRecipient;});if(!R)return;Label(DominoText::Format(TEXT("Alıcı: %s  ·  @%s  ·  Səviyyə %d"),*R->DisplayName,*R->Username,R->Level),20);Label(TEXT("Aşağı səviyyəli alıcı qəbul edə bilər; istifadə üçün səviyyə tələb olunur."),17);MessageEdit=Input(TEXT("İstəyə bağlı mesaj · maksimum 80 simvol"),GiftMessage);}
  int64 After=0;const int64 Coins=Account->GetProfile().Coins;const bool Enough=DominonlineGiftProtocol::BalanceAfter(Coins,QuotedCost,After);
  Label(DominoText::Format(TEXT("Qiymət: %lld Coin  ·  Balans: %lld  ·  Sonra: %s"),static_cast<long long>(QuotedCost),static_cast<long long>(Coins),Enough?*FString::Printf(TEXT("%lld"),static_cast<long long>(After)):*DominoText::String(TEXT("kifayət etmir"))),20);
  auto* Send=Button(Modal==1?TEXT("TƏSDİQLƏ · AL"):TEXT("HƏDİYYƏ GÖNDƏR"));DominoUi::StyleButton(Send,DominoUi::EButtonKind::Primary);Send->SetIsEnabled(!Busy&&Enough&&!Gifts->HasPendingGift()&&(Modal==1?Inventory->CanPurchase(SelectedKey):Gifts->CanGift(SelectedKey)));Send->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Confirm);
 }
 auto* Cancel=Button(TEXT("LƏĞV ET"));Cancel->SetIsEnabled(Gifts->GetGiftState()!=EDominonlineGiftState::Sending);Cancel->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::CancelModal);
}
void UDominonlineInventoryWidget::BuildHistory()
{
 Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,View==3?TEXT("Gələn hədiyyələr"):TEXT("Göndərilən hədiyyələr"),24))->SetFillSpanWhenLessThan(2000.f);
 PageItems=0;if(Gifts)for(const auto& G:Gifts->GetHistory())if(G.bReceived==(View==3))++PageItems;
 const int32 PerPage=4;DominoUi::UpdatePager(Pager,PagePrev,PageLabel,PageNext,PageIndex,PageItems,PerPage);
 int32 Count=0;if(Gifts)for(const auto& G:Gifts->GetHistory()){
  if(G.bReceived!=(View==3))continue;const int32 ItemIndex=Count++;if(ItemIndex<PageIndex*PerPage||ItemIndex>=(PageIndex+1)*PerPage)continue;auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);Card->SetPadding(FMargin(8));auto* GiftSize=WidgetTree->ConstructWidget<USizeBox>();GiftSize->SetWidthOverride(bPortraitLayout?288.f:272.f);GiftSize->SetHeightOverride(bPortraitLayout?260.f:220.f);GiftSize->SetClipping(EWidgetClipping::ClipToBounds);GiftSize->SetContent(Card);Cards->AddChildToWrapBox(GiftSize)->SetPadding(FMargin(8));auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Card->SetContent(Content);
  const FString GiftTitle=DominoText::String(G.ItemName)+(G.bReceived&&!G.bRead?DominoText::String(TEXT(" · YENİ")):FString());
  auto* Name=InventoryLabel(WidgetTree,GiftTitle,24,false);if(const auto* I=Inventory->FindItem(G.ItemKey))if(I->Category==TEXT("name_style"))DominonlineNameRenderer::Apply(Name,GiftTitle,I->NameStyle);Content->AddChildToVerticalBox(Name);
  Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,DominoText::Format(TEXT("%s: %s · @%s"),G.bReceived?*DominoText::String(TEXT("Göndərən")):*DominoText::String(TEXT("Alıcı")),G.bReceived?*G.SenderName:*G.RecipientName,G.bReceived?*G.SenderUsername:*G.RecipientUsername),20));
  Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,DominoText::Format(TEXT("%s UTC  ·  %lld Coin  ·  %s"),*G.CreatedAt.Left(10),static_cast<long long>(G.Cost),G.Status==TEXT("completed")?*DominoText::String(TEXT("Tamamlandı")):*G.Status),17));
  if(!G.Message.IsEmpty())Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,G.Message,15,false));
  if(G.bReceived&&!G.bRead){auto* B=WidgetTree->ConstructWidget<UDominonlineCosmeticActionButton>();B->Configure(Inventory,G.GiftId,FString(),4);B->SetShop(this);DominoUi::StyleButton(B,DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(B);auto S=B->GetStyle();const float Vertical=16.f;S.SetNormalPadding(FMargin(8,Vertical)).SetPressedPadding(FMargin(16,Vertical));B->SetStyle(S);auto* ReadLabel=InventoryLabel(WidgetTree,TEXT("OXUNDU"),18);ReadLabel->SetJustification(ETextJustify::Center);ReadLabel->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(ReadLabel);B->SetIsEnabled(!Gifts->IsBusy());Content->AddChildToVerticalBox(DominoUi::TouchTarget(*WidgetTree,B))->SetPadding(FMargin(0,8));}
 }
 if(Count==0)Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,TEXT("Hələ hədiyyə yoxdur."),20));
 Cards->AddChildToWrapBox(InventoryLabel(WidgetTree,TEXT("Ən son 50 əməliyyat göstərilir."),16))->SetFillSpanWhenLessThan(2000.f);
 // Ellipsis alone does not stop a long line from drawing over the next card: clip each line and each card like the shop cards do.
 TFunction<void(UWidget*)> Compact=[&](UWidget* Widget){if(auto* Text=Cast<UTextBlock>(Widget)){DominoUi::SingleLine(Text);Text->SetClipping(EWidgetClipping::ClipToBounds);}if(auto* Panel=Cast<UPanelWidget>(Widget))for(auto* Child:Panel->GetAllChildren())Compact(Child);};Compact(Cards);
 if(Count>0&&AnimatedView!=View){DominoUiMotion::Stagger(Cards->GetAllChildren());AnimatedView=View;}
}
#if WITH_DEV_AUTOMATION_TESTS
FString UDominonlineInventoryWidget::PreviewForTest() const{return Preview?Preview->GetText().ToString():FString();}
int32 UDominonlineInventoryWidget::CardCountForTest() const{return Cards?Cards->GetChildrenCount():0;}
void UDominonlineInventoryWidget::SearchForTest(const FString& Name){SearchText=Name;if(UsernameEdit)UsernameEdit->SetText(FText::AsCultureInvariant(Name));FindRecipient();}
#endif

void UDominonlineInventoryWidget::PreviousPage(){PageIndex=FMath::Max(0,PageIndex-1);Refresh();}
void UDominonlineInventoryWidget::NextPage(){PageIndex=FMath::Min(DominoUi::PageCount(PageItems,4)-1,PageIndex+1);Refresh();}
