#include "DominonlineInventoryWidget.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineNameRenderer.h"
#include "DominoPresentationStyle.h"
#include "Blueprint/WidgetTree.h"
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
namespace
{
 const FLinearColor InventoryWalnut=DominoPresentationStyle::Walnut,InventoryGold=DominoPresentationStyle::AntiqueGold,InventoryIvory=DominoPresentationStyle::Ivory;
 UTextBlock* InventoryLabel(UWidgetTree* Tree,const FString& Text,int32 Size=18)
 {auto* L=Tree->ConstructWidget<UTextBlock>();DominoPresentationStyle::BrandText(L,Size);L->SetText(FText::FromString(Text));L->SetColorAndOpacity(InventoryIvory);L->SetAutoWrapText(true);return L;}
 UButton* InventoryButton(UWidgetTree* Tree,const FString& Text)
 {auto* B=Tree->ConstructWidget<UButton>();DominoPresentationStyle::Button(B);auto S=B->GetStyle();S.SetNormalPadding(FMargin(14)).SetPressedPadding(FMargin(14));B->SetStyle(S);auto* L=InventoryLabel(Tree,Text,18);L->SetAutoWrapText(false);L->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(L);return B;}
}
void UDominonlineCosmeticActionButton::Configure(UDominonlineInventorySubsystem* InInventory,const FString& InKey,const FString& InCategory,int32 InAction)
{Inventory=InInventory;Key=InKey;Category=InCategory;Action=InAction;OnClicked.AddUniqueDynamic(this,&UDominonlineCosmeticActionButton::HandleAction);}
void UDominonlineCosmeticActionButton::HandleAction()
{
 if(!Inventory)return;
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest((Action==0?TEXT("buy:"):Action==1?TEXT("equip:"):TEXT("unequip:"))+Key);
#endif
 if(Action==0){if(Shop)Shop->BeginBuy(Key);}else if(Action==1)Inventory->Equip(Key,Category);else if(Action==2)Inventory->Unequip(Category);else if(Action==3){if(Shop)Shop->BeginGift(Key);}else if(Action==4){if(Shop)Shop->ReadGift(Key);}
}
TSharedRef<SWidget> UDominonlineInventoryWidget::RebuildWidget()
{if(WidgetTree && !WidgetTree->RootWidget)Build();return Super::RebuildWidget();}
void UDominonlineInventoryWidget::NativeConstruct()
{Super::NativeConstruct();Inventory=GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();Gifts=GetGameInstance()->GetSubsystem<UDominonlineGiftSubsystem>();Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);Gifts->OnGiftChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);Refresh();}
void UDominonlineInventoryWidget::NativeDestruct()
{if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);if(Gifts)Gifts->OnGiftChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);Inventory=nullptr;Gifts=nullptr;Super::NativeDestruct();}
void UDominonlineInventoryWidget::Build()
{
 auto* Back=WidgetTree->ConstructWidget<UBorder>();Back->SetBrushColor(InventoryWalnut);Back->SetPadding(FMargin(0));WidgetTree->RootWidget=Back;
 auto* Scale=WidgetTree->ConstructWidget<UScaleBox>();Scale->SetStretch(EStretch::ScaleToFit);Back->SetContent(Scale);
 auto* Design=WidgetTree->ConstructWidget<USizeBox>();Design->SetWidthOverride(1100);Design->SetHeightOverride(680);Scale->AddChild(Design);
 auto* Panel=WidgetTree->ConstructWidget<UBorder>();DominoPresentationStyle::Panel(Panel,DominoPresentationStyle::Charcoal);Panel->SetPadding(FMargin(24));Design->AddChild(Panel);
 auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Panel->SetContent(Content);
 auto* Title=InventoryLabel(WidgetTree,TEXT("KOSMETİKA · MAĞAZA VƏ HƏDİYYƏLƏR"),28);Title->SetColorAndOpacity(InventoryGold);Content->AddChildToVerticalBox(Title);
 auto* Tabs=WidgetTree->ConstructWidget<UHorizontalBox>();ShopNavigation=Tabs;Content->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0,8));
 TArray<UButton*> TabButtons;for(const auto* Caption:{TEXT("MAĞAZA"),TEXT("ƏŞYALARIM"),TEXT("GÖNDƏRİLƏN"),TEXT("GƏLƏN")}){auto* B=InventoryButton(WidgetTree,Caption);Tabs->AddChildToHorizontalBox(B)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));TabButtons.Add(B);}
 TabButtons[0]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::ShopView);TabButtons[1]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::MineView);TabButtons[2]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::SentView);TabButtons[3]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::ReceivedView);
 Balance=InventoryLabel(WidgetTree,FString(),18);Content->AddChildToVerticalBox(Balance)->SetPadding(FMargin(0,5));
 Preview=InventoryLabel(WidgetTree,FString(),26);Content->AddChildToVerticalBox(Preview)->SetPadding(FMargin(0,3,0,10));
 auto* Filters=WidgetTree->ConstructWidget<UHorizontalBox>();CategoryFilters=Filters;Content->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0,0,0,12));
 const TArray<FString> Captions={TEXT("AD"),TEXT("MASA"),TEXT("İÇKİ"),TEXT("ÇƏRƏZ"),TEXT("XÜSUSİ")};
 TArray<UButton*> Buttons;
 for(const auto& Caption:Captions){auto* B=InventoryButton(WidgetTree,Caption);auto* FilterSlot=Filters->AddChildToHorizontalBox(B);FilterSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));FilterSlot->SetPadding(FMargin(3,0));Buttons.Add(B);}
 Buttons[0]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Names);Buttons[1]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Tables);
 Buttons[2]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Drinks);Buttons[3]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Snacks);Buttons[4]->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Special);
 auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);Scroll->SetAnimateWheelScrolling(false);
 Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));Cards=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Cards);
 Status=InventoryLabel(WidgetTree,FString(),17);Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0,10));
 auto* Footer=WidgetTree->ConstructWidget<UHorizontalBox>();Content->AddChildToVerticalBox(Footer);
 auto* Reload=InventoryButton(WidgetTree,TEXT("YENİLƏ / YENİDƏN CƏHD"));Footer->AddChildToHorizontalBox(Reload)->SetPadding(FMargin(0,0,12,0));Reload->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Retry);
 auto* BackButton=InventoryButton(WidgetTree,TEXT("GERİ"));Footer->AddChildToHorizontalBox(BackButton);BackButton->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Close);
}
void UDominonlineInventoryWidget::Refresh()
{
 if(!Cards||!Inventory)return;
 if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();if(MessageEdit)GiftMessage=MessageEdit->GetText().ToString();UsernameEdit=nullptr;MessageEdit=nullptr;
 Cards->ClearChildren();auto Snapshot=Inventory->GetSnapshot();const auto* Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 if(Account && Account->IsReady())
 {
  const auto P=Account->GetProfile();Balance->SetText(FText::FromString(FString::Printf(TEXT("Səviyyə %d  ·  %lld XP  ·  %lld Coin  ·  %s"),P.Level,static_cast<long long>(P.XP),static_cast<long long>(P.Coins),*Inventory->GetEquippedNameLabel())));
  DominonlineNameRenderer::Apply(Preview,P.DisplayName,Inventory->GetEquippedNameStyle());
 }
 const bool Busy=Inventory->IsBusy() || !Account || !Account->IsReady() || (Gifts&&Gifts->IsBusy());
 const FString GiftStatus=Gifts?Gifts->GetUserMessage():FString();
 Status->SetText(FText::FromString(Busy?TEXT("Sorğu yoxlanılır…"):!GiftStatus.IsEmpty()?GiftStatus:Inventory->GetUserMessage()));
 if(Gifts&&(Modal==2||Modal==3)&&!Gifts->GetReceipt().GiftId.IsEmpty()&&Gifts->GetReceipt().GiftId!=PreviousReceipt)Modal=4;
 ShopNavigation->SetVisibility(Modal==0?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 CategoryFilters->SetVisibility(Modal==0&&View<2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 Preview->SetVisibility(Modal==0&&View<2?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
 for(int32 Tab=0;Tab<ShopNavigation->GetChildrenCount();++Tab)if(auto* B=Cast<UButton>(ShopNavigation->GetChildAt(Tab)))DominoPresentationStyle::Button(B,Tab==View);
 const TArray<FString> FilterKeys={TEXT("name_style"),TEXT("table_prop"),TEXT("drink"),TEXT("snack"),TEXT("special")};
 for(int32 Tab=0;Tab<CategoryFilters->GetChildrenCount()&&Tab<FilterKeys.Num();++Tab)if(auto* B=Cast<UButton>(CategoryFilters->GetChildAt(Tab)))DominoPresentationStyle::Button(B,Filter==FilterKeys[Tab]);
 if(Modal!=0){BuildModal();return;}if(View>=2){BuildHistory();return;}
 Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,View==1?TEXT("ƏŞYALARIM · sahib olduğunuz əşyalar"):TEXT("MAĞAZA · yeni nüsxə alın və ya hədiyyə edin"),18));
 if(View==0)Snapshot.Catalog.StableSort([](const auto& A,const auto& B){return !A.bOwned&&B.bOwned;});
 for(const auto& I:Snapshot.Catalog)
 {
  const bool Match=Filter.Equals(TEXT("special"),ESearchCase::CaseSensitive)
   ? !I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("table_prop"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("drink"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("snack"),ESearchCase::CaseSensitive)
   : I.Category.Equals(Filter,ESearchCase::CaseSensitive);
  if(!Match||(View==1&&!I.bOwned))continue;
  auto* Card=WidgetTree->ConstructWidget<UBorder>();DominoPresentationStyle::Panel(Card,InventoryWalnut);Card->SetPadding(FMargin(16));Cards->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,4));
  auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();Card->SetContent(Row);auto* Details=WidgetTree->ConstructWidget<UVerticalBox>();Row->AddChildToHorizontalBox(Details)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  auto* Name=InventoryLabel(WidgetTree,I.DisplayName,22);if(I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive))DominonlineNameRenderer::Apply(Name,I.DisplayName,I.NameStyle);Details->AddChildToVerticalBox(Name);
  const FString Owned=I.bEquipped?TEXT("Seçilib"):I.bOwned?TEXT("Sizindir"):I.bLockedByLevel?TEXT("Bağlıdır"):TEXT("Əldə edilməyib");
  const FString Price=I.bHasCoinPrice?FString::Printf(TEXT("%lld Coin"),static_cast<long long>(I.CoinPrice)):TEXT("Xüsusi mükafat");
  const TMap<FString,FString> Rarities={{TEXT("common"),TEXT("Adi")},{TEXT("uncommon"),TEXT("Fərqli")},{TEXT("rare"),TEXT("Nadir")},{TEXT("epic"),TEXT("Epik")},{TEXT("legendary"),TEXT("Əfsanəvi")},{TEXT("exclusive"),TEXT("Eksklüziv")}};
  const FString* Rarity=Rarities.Find(I.Rarity);
  auto* Ownership=InventoryLabel(WidgetTree,FString::Printf(TEXT("%s  ·  Səviyyə %d  ·  %s  ·  %s"),Rarity?**Rarity:*I.Rarity,I.RequiredLevel,*Price,*Owned),17);Ownership->SetColorAndOpacity(I.bLockedByLevel?DominoPresentationStyle::DangerText:I.bEquipped?DominoPresentationStyle::AmberHighlight:DominoPresentationStyle::Muted);Details->AddChildToVerticalBox(Ownership);
  if(I.Category==TEXT("name_style")){auto* Live=InventoryLabel(WidgetTree,FString(),24);DominonlineNameRenderer::Apply(Live,Account&&Account->IsReady()?Account->GetProfile().DisplayName:TEXT("OYUNÇU ADI"),I.NameStyle);Details->AddChildToVerticalBox(Live);if(!I.NameStyle.BadgeKey.IsEmpty())Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("PREMIUM"),14));}
  if(I.bLockedByLevel)Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,FString::Printf(TEXT("Səviyyə %d tələb olunur"),I.RequiredLevel),17));
  if(I.bTournamentExclusive)Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("Turnir mükafatı · Eksklüziv"),17));
  else if(I.bGiftable)Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("Hədiyyə edilə bilər · yeni nüsxə"),16));
  auto* Desc=InventoryLabel(WidgetTree,I.Description,16);Desc->SetWrapTextAt(590);Details->AddChildToVerticalBox(Desc)->SetPadding(FMargin(0,5));
  auto Action=[&](const TCHAR* Caption,int32 Kind,bool Enabled)
  {
   auto* B=WidgetTree->ConstructWidget<UDominonlineCosmeticActionButton>();B->Configure(Inventory,I.ItemKey,I.Category,Kind);B->SetShop(this);
   DominoPresentationStyle::Button(B,Kind==0||Kind==1);auto S=B->GetStyle();S.SetNormalPadding(FMargin(16)).SetPressedPadding(FMargin(16));B->SetStyle(S);
   auto* L=InventoryLabel(WidgetTree,Caption,18);L->SetAutoWrapText(false);L->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(L);B->SetIsEnabled(!Busy&&Enabled);
   Row->AddChildToHorizontalBox(B)->SetPadding(FMargin(6,0));
  };
  const bool CoinAllowed=I.bCoinPurchasable&&I.bHasCoinPrice&&!I.bAdminGrantOnly&&(!I.bTournamentExclusive||I.bTournamentCoinPurchase)&&!I.bLockedByLevel;
  const bool EnoughCoins=Account&&Account->GetProfile().Coins>=I.CoinPrice;
  if(CoinAllowed&&EnoughCoins&&(!I.bOwned||I.bStackable))Action(TEXT("AL"),0,Inventory->CanPurchase(I.ItemKey)&&!(Gifts&&Gifts->HasPendingGift()));
  if(CoinAllowed&&EnoughCoins&&I.bGiftable)Action(TEXT("HƏDİYYƏ"),3,Gifts&&Gifts->CanGift(I.ItemKey));
  if(CoinAllowed&&!EnoughCoins)Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("Coin balansı kifayət etmir"),17));
  if(I.bOwned&&!I.bLockedByLevel&&I.ItemKey!=TEXT("name_standard"))Action(I.bEquipped?TEXT("ÇIXAR"):TEXT("SEÇ"),I.bEquipped?2:1,I.bEquipped||Inventory->CanEquip(I.ItemKey));
 }
 if(Cards->GetChildrenCount()==0)Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,Busy?TEXT("Yüklənir…"):TEXT("Bu bölmədə hələ əşya yoxdur."),20));
}
void UDominonlineInventoryWidget::Close(){if(Modal!=0){CancelModal();return;}if(Inventory){
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("close"));
#endif
 Inventory->HideCosmetics();}}
void UDominonlineInventoryWidget::Retry(){if(Gifts&&Gifts->HasPendingGift())Gifts->RetryPending();else{if(Inventory)Inventory->Retry();if(Gifts)Gifts->RefreshHistory();}}
void UDominonlineInventoryWidget::Names(){Filter=TEXT("name_style");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:name_style"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Tables(){Filter=TEXT("table_prop");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:table_prop"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Drinks(){Filter=TEXT("drink");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:drink"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Snacks(){Filter=TEXT("snack");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:snack"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::Special(){Filter=TEXT("special");
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("filter:special"));
#endif
 Refresh();}
void UDominonlineInventoryWidget::ShopView(){View=0;Modal=0;Refresh();}
void UDominonlineInventoryWidget::MineView(){View=1;Modal=0;Refresh();}
void UDominonlineInventoryWidget::SentView(){View=2;Modal=0;Refresh();if(Gifts)Gifts->RefreshHistory();}
void UDominonlineInventoryWidget::ReceivedView(){View=3;Modal=0;Refresh();if(Gifts)Gifts->RefreshHistory();}
void UDominonlineInventoryWidget::BeginBuy(const FString& Key)
{if(!Inventory||!Inventory->CanPurchase(Key)||(Gifts&&(Gifts->IsBusy()||Gifts->HasPendingGift())))return;const auto* I=Inventory->FindItem(Key);if(!I)return;SelectedKey=Key;QuotedCost=I->CoinPrice;Modal=1;Refresh();}
void UDominonlineInventoryWidget::BeginGift(const FString& Key)
{if(!Gifts||!Gifts->CanGift(Key))return;const auto* I=Inventory->FindItem(Key);if(!I)return;SelectedKey=Key;QuotedCost=I->CoinPrice;SelectedRecipient.Empty();SearchText.Empty();GiftMessage.Empty();PreviousReceipt=Gifts->GetReceipt().GiftId;Modal=2;Refresh();}
void UDominonlineInventoryWidget::FindRecipient()
{if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();if(Gifts)Gifts->Lookup(SearchText);}
void UDominonlineInventoryWidget::SelectRecipient()
{
 if(UsernameEdit)SearchText=UsernameEdit->GetText().ToString();
 if(!Gifts||Gifts->IsBusy()||Gifts->GetRecipients().Num()!=1)return;const auto& R=Gifts->GetRecipients()[0];
 if(!R.Username.Equals(SearchText.TrimStartAndEnd(),ESearchCase::IgnoreCase)||R.UserId.Equals(GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>()->GetProfile().UserId,ESearchCase::IgnoreCase))return;
 SelectedRecipient=R.UserId;Modal=3;Refresh();
}
void UDominonlineInventoryWidget::Confirm()
{
 if(!Inventory||!Gifts||Gifts->IsBusy()||Inventory->IsBusy())return;const auto* I=Inventory->FindItem(SelectedKey);if(!I)return;
 if(I->CoinPrice!=QuotedCost){QuotedCost=I->CoinPrice;Refresh();Status->SetText(FText::FromString(TEXT("Qiymət dəyişib. Yeni qiyməti yoxlayıb təsdiqləyin.")));return;}
 if(Modal==1){if(!Inventory->CanPurchase(SelectedKey)||Gifts->HasPendingGift())return;Modal=0;Inventory->Purchase(SelectedKey);Refresh();}
 else if(Modal==3){if(MessageEdit)GiftMessage=MessageEdit->GetText().ToString();Gifts->SendGift(SelectedKey,SelectedRecipient,GiftMessage);}
}
void UDominonlineInventoryWidget::CancelModal(){if(Gifts&&Gifts->GetGiftState()==EDominonlineGiftState::Sending)return;Modal=0;SelectedRecipient.Empty();Refresh();}
void UDominonlineInventoryWidget::ReadGift(const FString& Id){if(Gifts)Gifts->MarkRead(Id);}
void UDominonlineInventoryWidget::BuildModal()
{
 const auto* I=Inventory->FindItem(SelectedKey);auto* Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 if(!I||!Account)return;
 auto* Box=WidgetTree->ConstructWidget<UBorder>();DominoPresentationStyle::Panel(Box,InventoryWalnut);Box->SetPadding(FMargin(18));Cards->AddChildToVerticalBox(Box)->SetPadding(FMargin(8));
 auto* Form=WidgetTree->ConstructWidget<UVerticalBox>();Box->SetContent(Form);
 auto Label=[&](const FString& Text,int32 Size=20){auto* L=InventoryLabel(WidgetTree,Text,Size);Form->AddChildToVerticalBox(L)->SetPadding(FMargin(0,2));return L;};
 auto Button=[&](const TCHAR* Text){auto* B=InventoryButton(WidgetTree,Text);Form->AddChildToVerticalBox(B)->SetPadding(FMargin(0,5));return B;};
 auto Input=[&](const TCHAR* Hint,const FString& Value){auto* E=WidgetTree->ConstructWidget<UEditableTextBox>();E->SetHintText(FText::FromString(Hint));E->SetText(FText::FromString(Value));auto Style=E->GetWidgetStyle();auto* FontLabel=InventoryLabel(WidgetTree,FString(),20);Style.SetFont(FontLabel->GetFont());const FSlateColor Ink(DominoPresentationStyle::InputInk);Style.SetForegroundColor(Ink).SetFocusedForegroundColor(Ink);Style.TextStyle.SetColorAndOpacity(Ink);E->SetWidgetStyle(Style);auto* Size=WidgetTree->ConstructWidget<USizeBox>();Size->SetHeightOverride(52);Size->AddChild(E);Form->AddChildToVerticalBox(Size)->SetPadding(FMargin(0,6));return E;};
 const bool Busy=Inventory->IsBusy()||Gifts->IsBusy()||!Account->IsReady();
 if(Modal==4){Label(TEXT("HƏDİYYƏ GÖNDƏRİLDİ"),28);Label(I->DisplayName,24);Label(TEXT("Alıcı: @")+Gifts->GetReceipt().Username);Label(TEXT("Yeni nüsxə alıcıya çatdı. Sizin əşyanız saxlanıldı."),18);auto* B=Button(TEXT("MAĞAZAYA QAYIT"));B->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::CancelModal);return;}
 Label(Modal==1?TEXT("ALIŞI TƏSDİQLƏYİN"):Modal==2?TEXT("HƏDİYYƏ · ALICI AXTARIŞI"):TEXT("HƏDİYYƏNİ TƏSDİQLƏYİN"),26);
 auto* Name=Label(I->DisplayName,24);if(I->Category==TEXT("name_style"))DominonlineNameRenderer::Apply(Name,Account->GetProfile().DisplayName+TEXT(" · ")+I->DisplayName,I->NameStyle);
 if(Modal==2){
  Label(TEXT("Dəqiq istifadəçi adı ilə axtarın. E-poçt istifadə edilmir."),18);UsernameEdit=Input(TEXT("İstifadəçi adı"),SearchText);
  auto* Find=Button(TEXT("ALICI AXTAR"));Find->SetIsEnabled(!Busy&&!Gifts->HasPendingGift());Find->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::FindRecipient);
  if(Gifts->GetRecipients().Num()==1){const auto& R=Gifts->GetRecipients()[0];if(R.Username.Equals(SearchText.TrimStartAndEnd(),ESearchCase::IgnoreCase)){
   Label(FString::Printf(TEXT("%s  ·  @%s  ·  Səviyyə %d"),*R.DisplayName,*R.Username,R.Level));auto* Select=Button(TEXT("BU ALICINI SEÇ"));Select->SetIsEnabled(!Busy&&!R.UserId.Equals(Account->GetProfile().UserId,ESearchCase::IgnoreCase));Select->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::SelectRecipient);
  }}
 }else{
  if(Modal==3){const auto* R=Gifts->GetRecipients().FindByPredicate([&](const auto& V){return V.UserId==SelectedRecipient;});if(!R)return;Label(FString::Printf(TEXT("Alıcı: %s  ·  @%s  ·  Səviyyə %d"),*R->DisplayName,*R->Username,R->Level),20);Label(TEXT("Aşağı səviyyəli alıcı qəbul edə bilər; istifadə üçün səviyyə tələb olunur."),17);MessageEdit=Input(TEXT("İstəyə bağlı mesaj · maksimum 80 simvol"),GiftMessage);}
  int64 After=0;const int64 Coins=Account->GetProfile().Coins;const bool Enough=DominonlineGiftProtocol::BalanceAfter(Coins,QuotedCost,After);
  Label(FString::Printf(TEXT("Qiymət: %lld Coin  ·  Balans: %lld  ·  Sonra: %s"),static_cast<long long>(QuotedCost),static_cast<long long>(Coins),Enough?*FString::Printf(TEXT("%lld"),static_cast<long long>(After)):TEXT("kifayət etmir")),20);
  auto* Send=Button(Modal==1?TEXT("TƏSDİQLƏ · AL"):TEXT("HƏDİYYƏ GÖNDƏR"));Send->SetIsEnabled(!Busy&&Enough&&!Gifts->HasPendingGift()&&(Modal==1?Inventory->CanPurchase(SelectedKey):Gifts->CanGift(SelectedKey)));Send->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::Confirm);
 }
 auto* Cancel=Button(TEXT("LƏĞV ET"));Cancel->SetIsEnabled(Gifts->GetGiftState()!=EDominonlineGiftState::Sending);Cancel->OnClicked.AddDynamic(this,&UDominonlineInventoryWidget::CancelModal);
}
void UDominonlineInventoryWidget::BuildHistory()
{
 Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,View==3?TEXT("GƏLƏN HƏDİYYƏLƏR"):TEXT("GÖNDƏRİLƏN HƏDİYYƏLƏR"),24));
 int32 Count=0;if(Gifts)for(const auto& G:Gifts->GetHistory()){
  if(G.bReceived!=(View==3))continue;++Count;auto* Card=WidgetTree->ConstructWidget<UBorder>();DominoPresentationStyle::Panel(Card,InventoryWalnut);Card->SetPadding(FMargin(18));Cards->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,5));auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Card->SetContent(Content);
  auto* Name=InventoryLabel(WidgetTree,G.ItemName+(G.bReceived&&!G.bRead?TEXT(" · YENİ"):TEXT("")),24);if(const auto* I=Inventory->FindItem(G.ItemKey))if(I->Category==TEXT("name_style"))DominonlineNameRenderer::Apply(Name,Name->GetText().ToString(),I->NameStyle);Content->AddChildToVerticalBox(Name);
  Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,FString::Printf(TEXT("%s: %s · @%s"),G.bReceived?TEXT("Göndərən"):TEXT("Alıcı"),G.bReceived?*G.SenderName:*G.RecipientName,G.bReceived?*G.SenderUsername:*G.RecipientUsername),20));
  Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,FString::Printf(TEXT("%s UTC  ·  %lld Coin  ·  %s"),*G.CreatedAt.Left(10),static_cast<long long>(G.Cost),G.Status==TEXT("completed")?TEXT("Tamamlandı"):*G.Status),17));
  if(!G.Message.IsEmpty())Content->AddChildToVerticalBox(InventoryLabel(WidgetTree,G.Message,20));
  if(G.bReceived&&!G.bRead){auto* B=WidgetTree->ConstructWidget<UDominonlineCosmeticActionButton>();B->Configure(Inventory,G.GiftId,FString(),4);B->SetShop(this);DominoPresentationStyle::Button(B);B->SetContent(InventoryLabel(WidgetTree,TEXT("OXUNDU"),18));B->SetIsEnabled(!Gifts->IsBusy());Content->AddChildToVerticalBox(B)->SetPadding(FMargin(0,8));}
 }
 if(Count==0)Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("Hələ hədiyyə yoxdur."),20));
 Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,TEXT("Ən son 50 əməliyyat göstərilir."),16));
}
#if WITH_DEV_AUTOMATION_TESTS
FString UDominonlineInventoryWidget::PreviewForTest() const{return Preview?Preview->GetText().ToString():FString();}
int32 UDominonlineInventoryWidget::CardCountForTest() const{return Cards?Cards->GetChildrenCount():0;}
void UDominonlineInventoryWidget::SearchForTest(const FString& Name){SearchText=Name;if(UsernameEdit)UsernameEdit->SetText(FText::FromString(Name));FindRecipient();}
#endif
