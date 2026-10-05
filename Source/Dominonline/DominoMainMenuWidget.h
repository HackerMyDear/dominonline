// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoMainMenuWidget.generated.h"

class ADominoPlayerController;
class UBorder;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class UButton;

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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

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
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CafeLogoBorder;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CafeActionsBorder;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SoundControls;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SoundToggleLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MasterVolumeLabel;
	bool bCafeLayout = false;
	float EntranceTime = 0.f;

	bool bShowingSubPanel = false;
	FString LastPanelName;

	void BuildWidgetTree();
	void BuildCafeWidgetTree();
	void ShowPanel(const FString& Title, const FString& Body);
	void ReturnToMainPanel();
	void RefreshAudioControls();
	void PlayClick();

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
	UFUNCTION()
	void HandleSoundToggleClicked();
	UFUNCTION()
	void HandleVolumeDownClicked();
	UFUNCTION()
	void HandleVolumeUpClicked();
};
