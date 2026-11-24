#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/WrapBox.h"
#include "DominoMenuLayerGuard.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineInventoryWidget.generated.h"
class UDominonlineInventorySubsystem;
class UDominonlineAccountSubsystem;
class UDominonlineGiftSubsystem;
class UDominonlineInventoryWidget;
class UEditableTextBox;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class USizeBox;
class UBorder;
UCLASS()
class DOMINONLINE_API UDominonlineCosmeticActionButton : public UButton
{
 GENERATED_BODY()
public:
 void Configure(UDominonlineInventorySubsystem* InInventory,const FString& InKey,const FString& InCategory,int32 InAction);
 void SetShop(UDominonlineInventoryWidget* InShop){Shop=InShop;}
private:
 friend struct FDominoNoScrollAccessor;
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventoryWidget> Shop;
 FString Key,Category;int32 Action=0;
 UFUNCTION() void HandleAction();
};
UCLASS()
class DOMINONLINE_API UDominonlineInventoryWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 void BeginBuy(const FString& Key);
 void BeginGift(const FString& Key);
 void ReadGift(const FString& Id);
 bool EnsureSessionReady();
 bool IsPortraitPresentation() const{return bPortraitLayout;}
protected:
 TSharedRef<SWidget> RebuildWidget() override;
 void NativeConstruct() override;
 void NativeDestruct() override;
 void NativeTick(const FGeometry& Geometry,float Delta) override;
 FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
 friend struct FDominoNoScrollAccessor;
 UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
 UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
 UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
 int32 PageIndex=0, PageItems=0;
 UFUNCTION() void PreviousPage();
 UFUNCTION() void NextPage();
 FDominoMenuLayerGuard MenuLayerGuard;
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> AccountSession;
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
 UPROPERTY(Transient) TObjectPtr<UDominonlineGiftSubsystem> Gifts;
 UPROPERTY(Transient) TObjectPtr<UEditableTextBox> UsernameEdit;
 UPROPERTY(Transient) TObjectPtr<UEditableTextBox> MessageEdit;
 UPROPERTY(Transient) TObjectPtr<UWrapBox> Cards;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Balance;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Preview;
 UPROPERTY(Transient) TObjectPtr<USizeBox> PreviewFrame;
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> ShopNavigation;
 UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ShopTabButtons;
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> CategoryFilters;
 UPROPERTY(Transient) TArray<TObjectPtr<UButton>> CategoryFilterButtons;
 UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
 UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
 TMap<TWeakObjectPtr<UWidget>,int32> BaseFontSizes;
 FIntPoint LastLayoutViewport=FIntPoint::ZeroValue;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> CoinBalance;
 UPROPERTY(Transient) TObjectPtr<UHorizontalBox> GiftNavigation;
 int32 AnimatedView=-1,AnimatedModal=0;
 FString AnimatedFilter;
 bool bPortraitLayout=false;
 void UpdateResponsiveLayout(FIntPoint Viewport);
 void LayoutShopNavigation();
 void LayoutCategoryFilters();
 FString Filter=TEXT("name_style");
 FString SelectedKey,SelectedRecipient,SearchText,GiftMessage,PreviousReceipt;
 int32 View=0,Modal=0;
 int64 QuotedCost=0;
 void BuildModal();
 void BuildHistory();
 void Build();
 UFUNCTION() void Refresh();
 UFUNCTION() void HandleAccountState(EDominonlineAuthState State);
 UFUNCTION() void Close();
 UFUNCTION() void Retry();
 UFUNCTION() void Names();
 UFUNCTION() void Tables();
 UFUNCTION() void Drinks();
 UFUNCTION() void Snacks();
 UFUNCTION() void Special();
 UFUNCTION() void ShopView();
 UFUNCTION() void MineView();
 UFUNCTION() void SentView();
 UFUNCTION() void ReceivedView();
 UFUNCTION() void FindRecipient();
 UFUNCTION() void SelectRecipient();
 UFUNCTION() void Confirm();
 UFUNCTION() void CancelModal();
#if WITH_DEV_AUTOMATION_TESTS
public:
 friend struct FDominoMaster105GuestAccessor;
 friend struct FDominoAutonomousPerfectionAccessor;
 void FilterForTest(const FString& Category){PageIndex=0;Filter=Category;Refresh();}
 FString PreviewForTest() const;
 int32 CardCountForTest() const;
 void ViewForTest(int32 InView){PageIndex=0;View=InView;Modal=0;Refresh();}
 void SearchForTest(const FString& Name);
 void SelectForTest(){SelectRecipient();}
 void ConfirmForTest(){Confirm();}
 void CancelForTest(){CancelModal();}
 int32 ModalForTest() const{return Modal;}
#endif
};
