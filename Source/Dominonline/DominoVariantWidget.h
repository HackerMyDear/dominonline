#pragma once

#include "Blueprint/UserWidget.h"
#include "DominoVariantRules.h"
#include "DominoCommentator.h"
#include "TimerManager.h"
#include "DominoVariantWidget.generated.h"

class SBorder;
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
const TCHAR* GetDominoChaosRuleText(EDominoChaosRule Rule);

/** Standalone match presentation and opponent timing. All legality and scoring live in the rules. */
UCLASS()
class UDominoVariantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void BeginMatch(EDominoVariant Mode, int32 Seed);
	void StopMatch();
	/** True when a touch at this viewport pixel lands on the open table, not on a HUD panel. */
	bool IsCameraOrbitStartAllowed(const FVector2D& ScreenPosition) const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	friend struct FDominoVariantWidgetTestAccess;

	void PublishPosition();
	void RefreshHud();
	void RefreshActions();
	/** Feeds the shared text commentator a two-seat view of this match. */
	void UpdateCommentary();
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
	static constexpr float HandTileWidth = 54.f;
	static constexpr float HandTileHeight = 96.f;
	TOptional<FDominoVariantRules> Match;
	FTimerHandle OpponentTimer;
	bool bAnalyticsActive = false;
	int32 SelectedTile = INDEX_NONE;
	FText ActionMessage;
	FText MovePoints;
	// Blitz chaos rule: the human's turn clock (written with Gemini, reviewed).
	static constexpr float BlitzTurnDuration = 5.0f;
	float BlitzRemainingSeconds = 0.0f;
	bool bBlitzCountdownActive = false;
	int32 LastSeenTurn = INDEX_NONE;
	bool bLastSeenHandOver = true;
	int32 LastDisplayedBlitzSeconds = INDEX_NONE;
	void BlitzTimeout();
	FDominoCommentator Commentator;
	uint32 CommentarySeed = 0;
	int32 PassSerial = 0;
	int32 HandsFinished = 0;
	bool bHandCounted = false;
	double CommentaryUntil = 0;

	UPROPERTY(Transient) TArray<TObjectPtr<UDominoTileFaceWidget>> HandFaces;

	TSharedPtr<STextBlock> NameLabel;
	TSharedPtr<STextBlock> ScoreLabel;
	TSharedPtr<STextBlock> MarketLabel;
	TSharedPtr<STextBlock> StatusLabel;
	TSharedPtr<STextBlock> PointsLabel;
	TSharedPtr<STextBlock> CommentaryLabel;
	TSharedPtr<STextBlock> RuleLabel;
	TSharedPtr<SBorder> RuleBadge;
	TSharedPtr<SScrollBox> HandRow;
	TSharedPtr<SButton> LeftButton;
	TSharedPtr<SButton> RightButton;
	TSharedPtr<SButton> DrawButton;
	TSharedPtr<SButton> PassButton;
	TSharedPtr<SButton> NextButton;
	TSharedPtr<SWidget> HeaderPanel;
	TSharedPtr<SWidget> TopRightPanel;
	TSharedPtr<SWidget> FooterPanel;
	FReply ResetCamera();
};
