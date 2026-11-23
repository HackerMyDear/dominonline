#pragma once

#include "Blueprint/UserWidget.h"
#include "DominoVariantRules.h"
#include "TimerManager.h"
#include "DominoVariantWidget.generated.h"

class SButton;
class SScrollBox;
class STextBlock;
class UDominoTileFaceWidget;

struct FDominoVariantText
{
	const TCHAR* Name;
	const TCHAR* AnalyticsMode;
	const TCHAR* Summary;
	const TCHAR* Rules;
};

const FDominoVariantText& GetDominoVariantText(EDominoVariant Mode);

/** Standalone match presentation and opponent timing. All legality and scoring live in the rules. */
UCLASS()
class UDominoVariantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void BeginMatch(EDominoVariant Mode, int32 Seed);
	void StopMatch();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	friend struct FDominoVariantWidgetTestAccess;

	void PublishPosition();
	void RefreshHud();
	void RefreshActions();
	void ScheduleOpponent();
	void PlayOpponentTurn();
	void FinishAnalytics();
	void ApplyMove(int32 Seat, int32 Index, EDominoBoardSide Side);
	FReply PickTile(int32 Index);
	FReply PlaySelected(EDominoBoardSide Side);
	FReply Draw();
	FReply Pass();
	FReply NextHand();
	FReply Leave();

	static constexpr float OpponentDelaySeconds = .9f;
	TOptional<FDominoVariantRules> Match;
	FTimerHandle OpponentTimer;
	bool bAnalyticsActive = false;
	int32 SelectedTile = INDEX_NONE;
	FText ActionMessage;
	FText MovePoints;

	UPROPERTY(Transient) TArray<TObjectPtr<UDominoTileFaceWidget>> HandFaces;

	TSharedPtr<STextBlock> NameLabel;
	TSharedPtr<STextBlock> ScoreLabel;
	TSharedPtr<STextBlock> MarketLabel;
	TSharedPtr<STextBlock> StatusLabel;
	TSharedPtr<STextBlock> PointsLabel;
	TSharedPtr<SScrollBox> HandRow;
	TSharedPtr<SButton> LeftButton;
	TSharedPtr<SButton> RightButton;
	TSharedPtr<SButton> DrawButton;
	TSharedPtr<SButton> PassButton;
	TSharedPtr<SButton> NextButton;
};
