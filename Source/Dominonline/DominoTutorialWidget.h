// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoTutorial.h"
#include "DominoTutorialWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;

DECLARE_DELEGATE_OneParam(FDominoTutorialTileTapped, int32);
DECLARE_DELEGATE(FDominoTutorialClosed);

UCLASS()
class DOMINONLINE_API UDominoTutorialTileButton : public UButton
{
	GENERATED_BODY()
public:
	void InitializeIndex(int32 InIndex);
	FDominoTutorialTileTapped OnTileTapped;

private:
	int32 TileIndex = INDEX_NONE;
	UFUNCTION() void HandleClicked();
};

/** Interactive offline tutorial overlay showing highlighted tiles, directional arrows, and real-rule explanations. */
UCLASS()
class DOMINONLINE_API UDominoTutorialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void OpenTutorial(const FString& InConfigPath);
	bool IsTutorialOpen() const { return bIsOpen; }
	const FDominoTutorialSession& GetSession() const { return Session; }
	FDominoTutorialClosed OnTutorialClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FDominoTutorialSession Session;
	bool bIsOpen = false;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StepCounterText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ScoreBannerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ArrowHintText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintFeedbackText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> BoardRow;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> HandRow;
	UPROPERTY(Transient) TObjectPtr<UButton> ActionButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ActionButtonLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> SkipButton;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoTutorialTileButton>> HandButtons;

	void RefreshStepUI();
	void CloseOverlay();
	void HandleTileTapped(int32 HandIndex);
	UFUNCTION() void HandleActionClicked();
	UFUNCTION() void HandleSkipClicked();
};
