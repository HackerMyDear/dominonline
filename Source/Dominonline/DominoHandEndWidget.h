#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoGameState.h"
#include "DominoHandEndWidget.generated.h"

class UTextBlock;
class UHorizontalBox;
class UButton;
class ADominoPlayerController;

/** Displays only the server's resolved hand snapshot; never scores a tile. */
UCLASS()
class DOMINONLINE_API UDominoHandEndWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(const FDominoPublicHandResult& Result, int32 LocalSeat, float ServerNow, ADominoPlayerController* Controller);
    const FString& GetHeaderText() const { return HeaderText; }
    const FString& GetExplanationText() const { return ExplanationText; }
    bool IsReviewVisible() const { return bReviewVisible; }
    int32 GetRenderedTileCount() const { return RenderedTileCount; }
    int32 GetRenderedPlayerCount() const { return RenderedPlayerCount; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<ADominoPlayerController> OwnerController;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Heading;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Reason;
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> PlayerColumns;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Totals;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Award;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Explanation;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Carry;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Special;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Starter;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Score;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Deadline;
    UPROPERTY(Transient) TObjectPtr<UButton> ContinueButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ContinueCaption;
    FDominoPublicHandResult Displayed;
    int32 Seat = INDEX_NONE, BuiltSerial = INDEX_NONE, BuiltSeat = INDEX_NONE;
    int32 RenderedTileCount = 0, RenderedPlayerCount = 0;
    bool bReviewVisible = false;
    FString HeaderText, ExplanationText;
    void BuildTree();
    void Refresh();
    void BuildPlayers();
    float Now = 0.f;
    UFUNCTION() void HandleContinue();
};
