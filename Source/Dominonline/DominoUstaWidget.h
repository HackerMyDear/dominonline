#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoMenuLayerGuard.h"
#include "DominoUstaCoach.h"
#include "DominoUstaWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UDominoUstaWidget;

/** One action/payload per button, including rebuilt rows. */
UCLASS()
class DOMINONLINE_API UDominoUstaActionButton : public UButton
{
	GENERATED_BODY()
public:
	void Configure(UDominoUstaWidget* InOwner, const FString& InAction, const FString& InPayload = FString());
private:
	UPROPERTY(Transient) TObjectPtr<UDominoUstaWidget> ActionOwner;
	FString Action;
	FString Payload;
	UFUNCTION() void Click();
};

/** Ustanın stolu sheet: table list, one decision at a time, results and the daily question. Fits without scrolling. */
UCLASS()
class DOMINONLINE_API UDominoUstaWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	enum class EView : uint8 { Home, Play, Result };
	/** Opens the sheet over the main menu. */
	static UDominoUstaWidget* Show(APlayerController* Owner);
	void Act(const FString& Action, const FString& Payload = FString());
	/** Local progress file; tests point it at a scratch ini. */
	FString ProgressPath;
protected:
	TSharedRef<SWidget> RebuildWidget() override;
	void NativeConstruct() override;
	void NativeDestruct() override;
	void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
	FDominoMenuLayerGuard MenuLayerGuard;
	UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
	UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Title;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Body;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
	UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
	UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
	EView View = EView::Home;
	int32 PageIndex = 0;
	bool bPortrait = false;
	FIntPoint LastViewport = FIntPoint::ZeroValue;
	/** Current lesson (or the one-decision daily question). */
	FDominoUstaLesson Lesson;
	bool bDaily = false;
	FString DayKey;
	FString PreviousDayKey;
	int32 Step = 0;
	int32 Points = 0;
	int32 Selected = INDEX_NONE;   // hand tile waiting for a side
	int32 Chosen = INDEX_NONE;     // option the player picked; reveal is shown while set
	FDominoUstaJudgement LastJudgement;
	bool bNewStamp = false;
	int32 DailyStreak = 0;
	FString Message;

	void Build();
	void UpdateResponsiveLayout(FIntPoint Viewport);
	void Close();
	UFUNCTION() void Refresh();
	UFUNCTION() void PreviousPage();
	UFUNCTION() void NextPage();
	void BuildHome();
	void BuildPlay();
	void BuildResult();
	void StartLesson(int32 LessonId);
	void StartDaily();
	void ChooseTile(int32 HandIndex);
	void Commit(int32 Option);
	void Advance();
	void Finish();
	int32 LessonsPerPage() const { return 6; }
	UDominoUstaActionButton* MakeAction(const FString& Caption, const FString& Action, const FString& Payload = FString(),
		int32 Kind = 1, FName Name = NAME_None, bool bTranslate = true);
	UTextBlock* Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bTranslate = true);
	UBorder* Card(UWidget* Content);
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoUstaTestAccessor;
#endif
};
