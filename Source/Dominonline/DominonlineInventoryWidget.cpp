#include "DominonlineInventoryWidget.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineAccountSubsystem.h"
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
namespace
{
 const FLinearColor InventoryWalnut(0.028f,0.012f,0.007f,1),InventoryGreen(0.012f,0.060f,0.036f,1),InventoryGold(0.83f,0.58f,0.23f,1),InventoryIvory(0.95f,0.91f,0.79f,1);
 UTextBlock* InventoryLabel(UWidgetTree* Tree,const FString& Text,int32 Size=18)
 {auto* L=Tree->ConstructWidget<UTextBlock>();DominoPresentationStyle::BrandText(L,Size);L->SetText(FText::FromString(Text));L->SetColorAndOpacity(InventoryIvory);L->SetAutoWrapText(true);return L;}
 UButton* InventoryButton(UWidgetTree* Tree,const FString& Text)
 {auto* B=Tree->ConstructWidget<UButton>();B->SetBackgroundColor(FLinearColor(.12f,.09f,.035f,1));auto S=B->GetStyle();S.SetNormalPadding(FMargin(14)).SetPressedPadding(FMargin(14));B->SetStyle(S);auto* L=InventoryLabel(Tree,Text,18);L->SetColorAndOpacity(InventoryGold);B->SetContent(L);return B;}
}
void UDominonlineCosmeticActionButton::Configure(UDominonlineInventorySubsystem* InInventory,const FString& InKey,const FString& InCategory,int32 InAction)
{Inventory=InInventory;Key=InKey;Category=InCategory;Action=InAction;OnClicked.AddUniqueDynamic(this,&UDominonlineCosmeticActionButton::HandleAction);}
void UDominonlineCosmeticActionButton::HandleAction()
{
 if(!Inventory)return;
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest((Action==0?TEXT("buy:"):Action==1?TEXT("equip:"):TEXT("unequip:"))+Key);
#endif
 if(Action==0)Inventory->Purchase(Key);else if(Action==1)Inventory->Equip(Key,Category);else Inventory->Unequip(Category);
}
TSharedRef<SWidget> UDominonlineInventoryWidget::RebuildWidget()
{if(WidgetTree && !WidgetTree->RootWidget)Build();return Super::RebuildWidget();}
void UDominonlineInventoryWidget::NativeConstruct()
{Super::NativeConstruct();Inventory=GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineInventoryWidget::Refresh);Refresh();}
void UDominonlineInventoryWidget::NativeDestruct()
{if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineInventoryWidget::Refresh);Inventory=nullptr;Super::NativeDestruct();}
void UDominonlineInventoryWidget::Build()
{
 auto* Back=WidgetTree->ConstructWidget<UBorder>();Back->SetBrushColor(InventoryWalnut);Back->SetPadding(FMargin(0));WidgetTree->RootWidget=Back;
 auto* Scale=WidgetTree->ConstructWidget<UScaleBox>();Scale->SetStretch(EStretch::ScaleToFit);Back->SetContent(Scale);
 auto* Design=WidgetTree->ConstructWidget<USizeBox>();Design->SetWidthOverride(1100);Design->SetHeightOverride(680);Scale->AddChild(Design);
 auto* Panel=WidgetTree->ConstructWidget<UBorder>();Panel->SetBrushColor(InventoryGreen);Panel->SetPadding(FMargin(24));Design->AddChild(Panel);
 auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Panel->SetContent(Content);
 auto* Title=InventoryLabel(WidgetTree,TEXT("KOSMETİKA"),30);Title->SetColorAndOpacity(InventoryGold);Content->AddChildToVerticalBox(Title);
 Balance=InventoryLabel(WidgetTree,FString(),18);Content->AddChildToVerticalBox(Balance)->SetPadding(FMargin(0,5));
 Preview=InventoryLabel(WidgetTree,FString(),26);Content->AddChildToVerticalBox(Preview)->SetPadding(FMargin(0,3,0,10));
 auto* Filters=WidgetTree->ConstructWidget<UHorizontalBox>();Content->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0,0,0,12));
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
 if(!Cards||!Inventory)return;Cards->ClearChildren();const auto Snapshot=Inventory->GetSnapshot();const auto* Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 if(Account && Account->IsReady())
 {
  const auto P=Account->GetProfile();Balance->SetText(FText::FromString(FString::Printf(TEXT("Səviyyə %d  ·  %lld XP  ·  %lld Coin  ·  %s"),P.Level,static_cast<long long>(P.XP),static_cast<long long>(P.Coins),*Inventory->GetEquippedNameLabel())));
  DominonlineNameRenderer::Apply(Preview,P.DisplayName,Inventory->GetEquippedNameStyle());
 }
 const bool Busy=Inventory->IsBusy() || !Account || !Account->IsReady();
 Status->SetText(FText::FromString(Busy?TEXT("İnventar yoxlanılır…"):Inventory->GetUserMessage()));
 for(const auto& I:Snapshot.Catalog)
 {
  const bool Match=Filter.Equals(TEXT("special"),ESearchCase::CaseSensitive)
   ? !I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("table_prop"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("drink"),ESearchCase::CaseSensitive)&&!I.Category.Equals(TEXT("snack"),ESearchCase::CaseSensitive)
   : I.Category.Equals(Filter,ESearchCase::CaseSensitive);
  if(!Match)continue;
  auto* Card=WidgetTree->ConstructWidget<UBorder>();Card->SetBrushColor(InventoryWalnut);Card->SetPadding(FMargin(16));Cards->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,4));
  auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();Card->SetContent(Row);auto* Details=WidgetTree->ConstructWidget<UVerticalBox>();Row->AddChildToHorizontalBox(Details)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  auto* Name=InventoryLabel(WidgetTree,I.DisplayName,22);if(I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive))DominonlineNameRenderer::Apply(Name,I.DisplayName,I.NameStyle);Details->AddChildToVerticalBox(Name);
  const FString Owned=I.bEquipped?TEXT("Seçilib"):I.bOwned?TEXT("Sizindir"):I.bLockedByLevel?TEXT("Bağlıdır"):TEXT("Əldə edilməyib");
  const FString Price=I.bHasCoinPrice?FString::Printf(TEXT("%lld Coin"),static_cast<long long>(I.CoinPrice)):TEXT("Xüsusi mükafat");
  Details->AddChildToVerticalBox(InventoryLabel(WidgetTree,FString::Printf(TEXT("%s  ·  Səviyyə %d  ·  %s  ·  %s"),*I.Rarity,I.RequiredLevel,*Price,*Owned),17));
  auto* Desc=InventoryLabel(WidgetTree,I.Description,16);Desc->SetWrapTextAt(590);Details->AddChildToVerticalBox(Desc)->SetPadding(FMargin(0,5));
  auto Action=[&](const TCHAR* Caption,int32 Kind,bool Enabled)
  {
   auto* B=WidgetTree->ConstructWidget<UDominonlineCosmeticActionButton>();B->Configure(Inventory,I.ItemKey,I.Category,Kind);
   B->SetBackgroundColor(FLinearColor(.12f,.09f,.035f,1));auto S=B->GetStyle();S.SetNormalPadding(FMargin(16)).SetPressedPadding(FMargin(16));B->SetStyle(S);
   auto* L=InventoryLabel(WidgetTree,Caption,18);L->SetColorAndOpacity(InventoryGold);B->SetContent(L);B->SetIsEnabled(!Busy&&Enabled);
   Row->AddChildToHorizontalBox(B)->SetPadding(FMargin(6,0));
  };
  if(!I.bOwned||I.bStackable)Action(TEXT("AL"),0,Inventory->CanPurchase(I.ItemKey));
  if(I.bOwned)Action(I.bEquipped?TEXT("ÇIXAR"):TEXT("SEÇ"),I.bEquipped?2:1,I.bEquipped||Inventory->CanEquip(I.ItemKey));
 }
 if(Cards->GetChildrenCount()==0)Cards->AddChildToVerticalBox(InventoryLabel(WidgetTree,Busy?TEXT("Yüklənir…"):TEXT("Bu bölmədə hələ əşya yoxdur."),20));
}
void UDominonlineInventoryWidget::Close(){if(Inventory){
#if WITH_DEV_AUTOMATION_TESTS
 Inventory->RecordUiActionForTest(TEXT("close"));
#endif
 Inventory->HideCosmetics();}}
void UDominonlineInventoryWidget::Retry(){if(Inventory)Inventory->Retry();}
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
#if WITH_DEV_AUTOMATION_TESTS
FString UDominonlineInventoryWidget::PreviewForTest() const{return Preview?Preview->GetText().ToString():FString();}
int32 UDominonlineInventoryWidget::CardCountForTest() const{return Cards?Cards->GetChildrenCount():0;}
#endif
