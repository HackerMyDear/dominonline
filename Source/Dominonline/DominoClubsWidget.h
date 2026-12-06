#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoMenuLayerGuard.h"
#include "DominoClubsWidget.generated.h"

class UBorder;
class UEditableTextBox;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UDominoClubsSubsystem;

/** One action/payload per button, including rebuilt rows. */
UCLASS()
class DOMINONLINE_API UDominoClubsActionButton : public UButton
{
    GENERATED_BODY()
public:
    void Configure(class UDominoClubsWidget* InOwner, const FString& InAction, const FString& InPayload = FString());
private:
    UPROPERTY(Transient) TObjectPtr<class UDominoClubsWidget> ActionOwner;
    FString Action;
    FString Payload;
    UFUNCTION() void Click();
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoClubsTestAccessor;
#endif
};

/** Məhəllə klubları sheet: my club and the weekly war, browse/join, create. Fits without scrolling. */
UCLASS()
class DOMINONLINE_API UDominoClubsWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    enum class EView : uint8 { Home, Browse, Create, Memories };
    void Configure(UDominoClubsSubsystem* InClubs);
    void Act(const FString& Action, const FString& Payload = FString());
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
    FDominoMenuLayerGuard MenuLayerGuard;
    TWeakPtr<SWidget> PreviousFocus;
    UPROPERTY(Transient) TObjectPtr<UDominoClubsSubsystem> Clubs;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
    UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Title;
    UPROPERTY(Transient) TObjectPtr<UDominoClubsActionButton> HeaderAction;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderActionLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Body;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NameInput;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> SearchInput;
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
    UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
    UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
    EView View = EView::Home;
    int32 PageIndex = 0;
    int32 FilterCity = -1;     // -1 = every city
    int32 FormCity = 0, FormEmblem = 0, FormColor = 0, FormMotto = 0;
    FString PendingKick;
    bool bConfirmLeave = false;
    bool bHadClub = false;
    bool bPortrait = false;
    FIntPoint LastViewport = FIntPoint::ZeroValue;
    void Build();
    void UpdateResponsiveLayout(FIntPoint Viewport);
    void Close();
    void BuildHome();
    void BuildIntro();
    void BuildBrowse();
    void BuildCreate();
    /** "Kafe xatırlayır": plaque, framed scores and the trophy wall. */
    void BuildMemories();
    UFUNCTION() void Refresh();
    UFUNCTION() void PreviousPage();
    UFUNCTION() void NextPage();
    UFUNCTION() void SearchCommitted(const FText& Text, ETextCommit::Type Commit);
    UDominoClubsActionButton* MakeAction(const FString& Caption, const FString& Action, const FString& Payload = FString(),
        int32 Kind = 1, FName Name = NAME_None);
    UWidget* Emblem(int32 Index, int32 Color, float Size);
    UHorizontalBox* Cycler(const FString& Caption, const FString& Value, const FString& Action, FName Name);
    UTextBlock* Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bPlayerText = false);
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoClubsTestAccessor;
#endif
};
