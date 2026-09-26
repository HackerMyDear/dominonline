// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoMainMenuWidget.generated.h"

class ADominoPlayerController;
class UBorder;
class UTextBlock;
class UVerticalBox;

/** Native front-end surface kept separate from the in-match HUD. */
UCLASS()
class DOMINONLINE_API UDominoMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializeForPlayer(ADominoPlayerController* InController);

	int32 GetPrimaryActionCount() const { return 6; }
	bool IsShowingSubPanel() const { return bShowingSubPanel; }
	FString GetLastPanelName() const { return LastPanelName; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerController> OwningDominoController;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelBodyText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PanelBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionList;

	bool bShowingSubPanel = false;
	FString LastPanelName;

	void BuildWidgetTree();
	void ShowPanel(const FString& Title, const FString& Body);
	void ReturnToMainPanel();

	UFUNCTION()
	void HandlePlayVsComputerClicked();

	UFUNCTION()
	void HandleHostClicked();

	UFUNCTION()
	void HandleJoinClicked();

	UFUNCTION()
	void HandleHowToPlayClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleExitClicked();

	UFUNCTION()
	void HandleBackClicked();
};
