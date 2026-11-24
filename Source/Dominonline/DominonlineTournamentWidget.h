#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "DominoMenuLayerGuard.h"
#include "DominonlineTournamentWidget.generated.h"
class UDominonlineTournamentWidget;
class UDominonlineAccountSubsystem;
class UDominonlineTournamentSubsystem;
class UHorizontalBox;
class UVerticalBox;
class UTextBlock;
class UEditableTextBox;
class UComboBoxString;
class UScrollBox;
class USizeBox;
class UBorder;
class UDominonlineTournamentOperationsSubsystem;
UCLASS()
class DOMINONLINE_API UDominonlineTournamentChoice:public UComboBoxString
{
 GENERATED_BODY()
public:
 void ConfigureFont(const FSlateFontInfo& Info){InitFont(Info);}
};
UCLASS()
class DOMINONLINE_API UDominonlineTournamentActionButton:public UButton
{
 GENERATED_BODY()
public:
 void Configure(UDominonlineTournamentWidget* InOwner,const FString& InAction,const FString& InValue);
private:
 friend struct FDominoNoScrollAccessor;
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentWidget> Owner;
 FString Action,Value;
 UFUNCTION() void Click();
};
UCLASS()
class DOMINONLINE_API UDominonlineTournamentWidget:public UUserWidget
{
 GENERATED_BODY()
public:
 void Configure(bool Admin);
 void Act(const FString& Action,const FString& Value=FString());
 bool IsPortraitPresentation() const{return bPortraitLayout;}
protected:
 TSharedRef<SWidget> RebuildWidget() override;
 void NativeConstruct() override;
 void NativeTick(const FGeometry& Geometry,float Delta) override;
 void NativeDestruct() override;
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
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentSubsystem> Tournaments;
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentOperationsSubsystem> Operations;
 UPROPERTY(Transient) TObjectPtr<class UDominonlineMatchRoutingSubsystem> Routing;
 FString RoutingMatch;
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Heading;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
 UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
 UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
 UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
 TMap<TWeakObjectPtr<UWidget>,int32> BaseFontSizes;
 FIntPoint LastLayoutViewport=FIntPoint::ZeroValue;
 bool bPortraitLayout=false;
 void UpdateResponsiveLayout(FIntPoint Viewport);
 UPROPERTY(Transient) TMap<FString,TObjectPtr<UEditableTextBox>> Inputs;
 UPROPERTY(Transient) TMap<FString,TObjectPtr<UComboBoxString>> Choices;
 bool bAdmin=false;FString View=TEXT("list"),Selected,RewardId,PlacementId,Filter;
 bool bSaving=false;float RefreshSeconds=0;
 TMap<FString,FString> ChoiceValues;
 FString ConfirmationAction;int64 QuotedFee=0;
 UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> ContentRows;
 FString PageView;
 void PageContent();
 void ShowContentPage();
 void Bracket();
 void Build();
 bool EnsureSessionReady();
 bool OperationsView();
 bool OperationsAction(const FString& Action,const FString& Value);
 void UserText(const FString& S,int32 Size=20);
 void Text(const FString& Value,int32 Size=20);
 void Button(const FString& Label,const FString& Action,const FString& Value=FString(),bool Enabled=true);
 void Field(const FString& Key,const FString& Label,const FString& Value);
 void Choice(const FString& Key,const FString& Label,const TArray<FString>& Options,const FString& Value);
 FString Value(const FString& Key) const;
 void Form();
 void Details();
 void RewardForm();
 void ParticipantForm();
 void Submit();
 FString AnimatedView;
 UFUNCTION() void BackFromHeader();
 UFUNCTION() void Refresh();
#if WITH_DEV_AUTOMATION_TESTS
public:
 friend struct FDominoMaster105GuestAccessor;
 friend struct FDominoAutonomousPerfectionAccessor;
 FString ViewForTest() const{return View;}
 void FillForTest(const FString& Key,const FString& Text);
 int32 RowCountForTest() const;
 float ScrollEndForTest() const;
 void ScrollForTest(float Offset);
 void CreateKeyForTest(const FString& Key){TestCreateKey=Key;}
 void ShowRoutingForTest(){View=TEXT("routing");Refresh();}
 bool RoutingInputsEnabledForTest()const;
 bool RoutingViewForTest()const{return View==TEXT("routing");}
private:
 FString TestCreateKey;
#endif
};
