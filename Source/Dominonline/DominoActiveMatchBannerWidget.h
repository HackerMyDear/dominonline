#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoActiveMatchBannerWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UDominoActiveMatchSubsystem;

/** Non-modal safe-area top banner letting a player return to or dismiss an active online match. */
UCLASS()
class DOMINONLINE_API UDominoActiveMatchBannerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Configure(UDominoActiveMatchSubsystem* InSubsystem);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDominoActiveMatchSubsystem> ActiveMatch;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Banner;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Caption;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ReturnButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReturnCaption;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DismissButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DismissCaption;

	FString AnimatedMatchId;

	void Build();

	UFUNCTION()
	void Refresh();

	UFUNCTION()
	void HandleReturnClicked();

	UFUNCTION()
	void HandleDismissClicked();
};
