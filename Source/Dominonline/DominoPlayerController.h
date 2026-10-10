// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoViewRig.h"
#include "DominoCharacterPresentation.h"
#include "GameFramework/PlayerController.h"
#include "DominoPlayerController.generated.h"

class UDominoPrototypeHUDWidget;
class UDominoMainMenuWidget;
class ADominoCafeEnvironment;

/** Client-owned command surface. The GameMode derives the authoritative seat. */
UCLASS()
class DOMINONLINE_API ADominoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADominoPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UFUNCTION(Server, Reliable)
	void ServerRequestPlayTile(int32 HandTileIndex, int32 BoardSide);

	UFUNCTION(Server, Reliable)
	void ServerRequestPass();
	UFUNCTION(Server, Reliable)
	void ServerContinueHand(int32 ResultSerial);

	UFUNCTION(Server, Reliable)
	void ServerSubmitExtensionVote(int32 Vote);

	UFUNCTION(Server, Reliable)
	void ServerRequestStartMatch(int32 InitialMatchTarget);

	UFUNCTION(Server, Reliable)
	void ServerRequestStartVsComputer(int32 InitialMatchTarget);

	UFUNCTION(Client, Reliable)
	void ClientReceiveDominoActionFeedback(const FString& Message, bool bSuccess);

	/** Local HUD routing seam; these methods only forward to the existing server RPCs. */
	void RequestPlayTileFromHUD(int32 HandTileIndex, int32 BoardSide);
	void RequestPassFromHUD();
	void RequestContinueHandFromHUD(int32 ResultSerial);
	void RequestExtensionVoteFromHUD(int32 Vote);
	void RequestStartMatchFromHUD(int32 InitialMatchTarget);
	void RequestStartVsComputerFromHUD(int32 InitialMatchTarget);
	void StartVsComputerFromMainMenu();
	UFUNCTION(BlueprintPure, Category="Domino|Presentation")
	bool IsGameplayPresentationBusy() const;
	UFUNCTION(BlueprintPure, Category="Domino|Presentation")
	class ADominoShufflePresentation* GetShufflePresentation() const { return ShufflePresentation; }
	ADominoCharacterPresentation* GetCharacterForShuffle(int32 Seat);
	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void ReturnToMainMenu();

	UDominoPrototypeHUDWidget* GetPrototypeHUDWidget() const;
	class ADominoBoardVisualizer* GetBoardVisualizer() const { return BoardVisualizer; }
	const FString& GetLatestActionFeedback() const;
	int32 GetActionFeedbackRevision() const;
	bool WasLatestActionSuccessful() const;
	int32 GetHUDRequestRevision() const;
	int32 GetLastHUDHandTileIndex() const;
	int32 GetLastHUDBoardSide() const;
	int32 GetLastHUDVote() const;
	UFUNCTION(BlueprintPure, Category = "Domino|Presentation")
	EDominoViewMode GetViewMode() const { return ViewMode; }

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void SetViewMode(EDominoViewMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void ToggleViewMode();

	UFUNCTION(BlueprintPure, Category = "Domino|Presentation")
	ADominoViewRig* GetViewRig() const { return ViewRig; }

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void AddImmersiveLookInput(float YawDelta);

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void ResetImmersiveLook();

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void SetImmersiveLookYaw(float Yaw);

	virtual void Tick(float DeltaTime) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Domino|Prototype HUD")
	TSubclassOf<UDominoPrototypeHUDWidget> PrototypeHUDWidgetClass;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDominoPrototypeHUDWidget> PrototypeHUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UDominoMainMenuWidget> MainMenuWidget;

	UPROPERTY(Transient)
	bool bInMainMenu = true;

	UPROPERTY(Transient)
	TArray<class ADominoTileActor*> LocalHandVisuals;

	UPROPERTY(Transient)
	TObjectPtr<class ADominoBoardVisualizer> BoardVisualizer;
	UPROPERTY(Transient) TObjectPtr<class ADominoShufflePresentation> ShufflePresentation;
	UPROPERTY(Transient) TObjectPtr<ADominoCharacterPresentation> LocalShuffleBody;
	bool bPendingVsComputerAfterShuffle = false;

	/** One local presentation environment shared by ClassicTable and ImmersiveSeated. */
	UPROPERTY(Transient)
	TObjectPtr<ADominoCafeEnvironment> CafeEnvironment;

	UPROPERTY(Transient)
	TObjectPtr<class ADominoCafeEnvironmentV2> CafeEnvironmentV2;

	/** Character presentation actors mapped by their opponent absolute seat index. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<ADominoCharacterPresentation>> OpponentCharacters;

	/** Local presentation only: never replicated and never sent to GameMode. */
	UPROPERTY(Transient)
	EDominoViewMode ViewMode = EDominoViewMode::ClassicTable;

	UPROPERTY(Transient)
	TObjectPtr<ADominoViewRig> ViewRig;

	UPROPERTY(Transient)
	float CurrentImmersiveYaw = 0.f;

	UPROPERTY(Transient)
	bool bIsRecenteringLook = false;

	int32 LastRenderedHandCount = -1;
	bool bHasCharacterEventSnapshot = false;
	int32 LastCharacterActiveSeat = INDEX_NONE;
	int32 LastCharacterPlayedTileCount = INDEX_NONE;
	int32 LastCharacterTeamAScore = 0;
	int32 LastCharacterTeamBScore = 0;
	bool bCharacterResultHandled = false;
	void RefreshLocalHandVisuals();
	void UpdateLocalHandPresentation();
	void UpdateCharacterPresentation();
	void DispatchCharacterPresentationEvents(const class ADominoGameState& GameState);
	void LookLeft();
	void LookRight();

	FString LatestActionFeedback;
	int32 ActionFeedbackRevision = 0;
	bool bLatestActionSuccessful = false;
	int32 HUDRequestRevision = 0;
	int32 LastHUDHandTileIndex = INDEX_NONE;
	int32 LastHUDBoardSide = INDEX_NONE;
	int32 LastHUDVote = INDEX_NONE;

	void SendGameFlowFeedback(
		const struct FDominoGameFlowResult& Result,
		const FString& SuccessMessage,
		bool bPassRequest = false);

#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDomino3DPrototypeTestAccessor;
	friend struct FDominoViewModeTestAccessor;
	friend struct FDominoCharacterPresentationTestAccessor;
#endif
};
