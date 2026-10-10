#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "DominonlineTournamentWidget.generated.h"
class UDominonlineTournamentWidget;
class UDominonlineTournamentSubsystem;
class UVerticalBox;
class UTextBlock;
class UEditableTextBox;
class UComboBoxString;
class UScrollBox;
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
protected:
 TSharedRef<SWidget> RebuildWidget() override;
 void NativeConstruct() override;
 void NativeTick(const FGeometry& Geometry,float Delta) override;
 void NativeDestruct() override;
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentSubsystem> Tournaments;
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentOperationsSubsystem> Operations;
 UPROPERTY(Transient) TObjectPtr<class UDominonlineMatchRoutingSubsystem> Routing;
 FString RoutingMatch;
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Heading;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
 UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
 UPROPERTY(Transient) TMap<FString,TObjectPtr<UEditableTextBox>> Inputs;
 UPROPERTY(Transient) TMap<FString,TObjectPtr<UComboBoxString>> Choices;
 bool bAdmin=false;FString View=TEXT("list"),Selected,RewardId,PlacementId,Filter;
 bool bSaving=false;float RefreshSeconds=0;
 TMap<FString,FString> ChoiceValues;
 FString ConfirmationAction;int64 QuotedFee=0;
 void Build();
 bool OperationsView();
 bool OperationsAction(const FString& Action,const FString& Value);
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
 UFUNCTION() void Refresh();
#if WITH_DEV_AUTOMATION_TESTS
public:
 FString ViewForTest() const{return View;}
 void FillForTest(const FString& Key,const FString& Text);
 int32 RowCountForTest() const;
 void ScrollForTest(float Offset);
 void CreateKeyForTest(const FString& Key){TestCreateKey=Key;}
 void ShowRoutingForTest(){View=TEXT("routing");Refresh();}
 bool RoutingInputsEnabledForTest()const;
 bool RoutingViewForTest()const{return View==TEXT("routing");}
private:
 FString TestCreateKey;
#endif
};
