#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoMenuLayerGuard.h"
#include "DominoSeasonWidget.generated.h"

class UButton;
class UProgressBar;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UDominoSeasonSubsystem;
class UDominonlineInventorySubsystem;

/** The season sheet: tier track, today's XP, the community meter and the reward ladder. Presentation only. */
UCLASS()
class DOMINONLINE_API UDominoSeasonWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void Refresh();
#if WITH_DEV_AUTOMATION_TESTS
	void BindForTest(UDominoSeasonSubsystem* InSeason);
	FString GetHeadlineForTest() const;
	FString GetClaimCaptionForTest() const;
	bool IsClaimEnabledForTest() const;
	bool IsPassVisibleForTest() const;
	int32 GetLadderRowsForTest() const;
	int32 GetLadderTotalRowsForTest() const { return LadderTotal; }
	FString GetCommunityTextForTest() const;
	FString GetCountdownTextForTest() const;
	FString GetCommunityTitleForTest() const;
	FString GetChapterTextForTest() const;
#endif
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
private:
	void Build();
	UFUNCTION() void HandleClose();
	UFUNCTION() void HandleClaim();
	UFUNCTION() void HandleBuyPass();
	UFUNCTION() void HandleInventoryChanged();
	UFUNCTION() void HandlePrevPage();
	UFUNCTION() void HandleNextPage();
	/** Once a second while a countdown is near: only the countdown line changes. */
	void TickCountdown();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> Headline;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Chapter;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CommunityLabel;
	FTimerHandle CountdownTimer;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TierText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> TierBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TodayText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CommunityText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> CommunityBar;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Ladder;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
	UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
	int32 PageIndex = 0;
	int32 LadderTotal = 0;
	static constexpr int32 RowsPerPage = 6;
	UPROPERTY(Transient) TObjectPtr<UButton> ClaimButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ClaimCaption;
	UPROPERTY(Transient) TObjectPtr<UButton> PassButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PassCaption;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TObjectPtr<UDominoSeasonSubsystem> Season;
	UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
	FDelegateHandle SeasonHandle;
	FDominoMenuLayerGuard MenuLayerGuard;
};
