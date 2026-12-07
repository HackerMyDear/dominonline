// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoViewRig.h"
#include "DominoPresentationState.h"
#include "DominoMobilePresentation.h"
#include "DominoCharacterPresentation.h"
#include "GameFramework/PlayerController.h"
#include "DominoPlayerController.generated.h"

class UDominoPrototypeHUDWidget;
class UDominoMainMenuWidget;
class UDominoVariantWidget;
enum class EDominoVariant : uint8;
class UDominonlineQAControlCenter;
class ADominoCafeEnvironment;

/** Client-owned command surface. The GameMode derives the authoritative seat. */
UCLASS()
class DOMINONLINE_API ADominoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Server connection identity; never taken from a client seat field. */
	FString UdpConnectionId, UdpSessionId;
	int64 UdpOwnershipEpoch = 0;
	bool bUdpReconnectCandidate = false;
	UFUNCTION(Server, Reliable) void ServerEnrollUdpReconnect(const FString& PublicKey);
	UFUNCTION(Client, Reliable) void ClientUdpEnrolled(const FString& Session,const FString& Room,const FString& Match,int64 Epoch,const FString& Connection);
	UFUNCTION(Client, Reliable) void ClientUdpChallenge(const FString& Challenge);
	UFUNCTION(Server, Reliable) void ServerCompleteUdpReconnect(const FString& Signature);
	UFUNCTION(Client, Reliable) void ClientUdpReconnectDenied(const FString& Code);
	UFUNCTION(Server, Reliable) void ServerSubmitOwnedAction(int64 Epoch,int64 Sequence,int64 Revision,int32 Kind,int32 Index,int32 Side);
	bool IsUdpSnapshotReady() const { return bUdpSnapshotReady; }
	int64 GetLastAppliedUdpRevision() const { return LastAppliedUdpRevision; }
	bool IsUdpActionPending() const { return bUdpActionPending; }
	ADominoPlayerController();
	bool IsCloudOnline() const;
	const FDominoPresentationState* GetPresentationState() const;
	const FDominoPresentationPlayer* GetPresentationPlayer() const;
	bool SubmitCloudAction(const TSharedRef<class FJsonObject>& Action);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	UFUNCTION(Exec, Category="Developer QA") void DominoPreview();
	UFUNCTION(Exec, Category="Developer QA") void DominoQA();
#endif

	UFUNCTION(Server, Reliable)
	void ServerRequestPlayTile(int32 HandTileIndex, int32 BoardSide);

	UFUNCTION(Server, Reliable)
	void ServerRequestPass();
	UFUNCTION(Server, Reliable) void ServerRequestPassForTurn(int32 ExpectedSeat, int32 ExpectedPlayedCount, float ExpectedDeadline);
	UFUNCTION(Server, Reliable) void ServerRequestLobbySeat(int32 SeatIndex);
	UFUNCTION(Server, Reliable) void ServerSetLobbyReady(bool bReady);
	UFUNCTION(Server, Reliable) void ServerSetLobbyDisplayName(const FString& DisplayName);
	UFUNCTION(Server, Reliable)
	void ServerContinueHand(int32 ResultSerial);

	UFUNCTION(Server, Reliable)
	void ServerSubmitExtensionVote(int32 Vote);

	UFUNCTION(Server, Reliable)
	void ServerRequestStartMatch(int32 InitialMatchTarget);

	UFUNCTION(Server, Reliable)
	void ServerRequestStartVsComputer(int32 InitialMatchTarget, int32 ComputerLevel, bool bBlitz);

	UFUNCTION(Client, Reliable)
	void ClientReceiveDominoActionFeedback(const FString& Message, bool bSuccess);

	/** Local HUD routing seam; these methods only forward to the existing server RPCs. */
	void RequestPlayTileFromHUD(int32 HandTileIndex, int32 BoardSide);
	void RequestPassFromHUD();
	void RequestContinueHandFromHUD(int32 ResultSerial);
	void RequestExtensionVoteFromHUD(int32 Vote);
	void RequestStartMatchFromHUD(int32 InitialMatchTarget);
	void RequestLeaveCloudLobbyFromHUD();
	void RequestStartVsComputerFromHUD(int32 InitialMatchTarget);
	void StartVsComputerFromMainMenu();
	bool StartVariantFromMainMenu(EDominoVariant Mode);
	void CloseVariant();
	bool PreparePlayerHostedRoomFromMainMenu(FString& OutHostAddress, FString& OutError);
	bool StartPreparedPlayerHostedRoom(FString& OutError);
	/** Presentation only; switching does not request an authoritative action or reload a world. */
	void SetGameplayOrientation(EDominoGameplayOrientation NewOrientation, bool bPersistPreference = true);
	EDominoGameplayOrientation GetGameplayOrientation() const { return GameplayOrientation; }
	bool IsPortraitPresentation() const { return DominoMobilePresentation::IsPortrait(PresentationViewport); }
	FIntPoint GetPresentationViewport() const { return PresentationViewport; }
	void ApplyPresentationViewport(FIntPoint Viewport);
	bool IsGyroscopeCameraEnabled() const { return CameraControlPreference.bGyroscopeEnabled; }
	float GetGyroscopeCameraSensitivity() const { return CameraControlPreference.GyroscopeSensitivity; }
	float GetTouchCameraSensitivity() const { return CameraControlPreference.TouchSensitivity; }
	void SetGyroscopeCameraEnabled(bool bEnabled);
	void CycleGyroscopeCameraSensitivity();
	void CycleTouchCameraSensitivity();
	void ResetCameraOrbit();
	void FitTableCamera();
	bool IsCameraGestureActive() const { return bTouchOrbitActive || bTwoFingerGesture || bTouchSuppressedUntilRelease; }
	bool IsPassTurnSnapshotCurrent(int32 ExpectedSeat, int32 ExpectedPlayedCount, float ExpectedDeadline) const;
	float GetCameraOrbitYaw() const;
#if WITH_DEV_AUTOMATION_TESTS
	void EnablePausedPresentationForTest() { bShouldPerformFullTickWhenPaused = true; }
#endif
	UFUNCTION(BlueprintPure, Category="Domino|Presentation")
	bool IsGameplayPresentationBusy() const;
	UFUNCTION(BlueprintPure, Category="Domino|Presentation")
	class ADominoShufflePresentation* GetShufflePresentation() const { return ShufflePresentation; }
	ADominoCharacterPresentation* GetCharacterForShuffle(int32 Seat);
	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void ReturnToMainMenu();
	/** Applies the saved table cloth (or the festive one) to the hero table. */
	void RefreshTableCloth();
	/** Rebuilds the finished hand's chain tile by tile while the result is on screen (DominoHandReplay). */
	void StartHandReplay();
	bool IsHandReplaying() const { return HandReplayStart >= 0.0; }
	/** Reloads the standalone shell and starts a new match against computers. */
	void RematchVsComputer();
	/** Chooses a computer ladder level and starts it through the same reload as a rematch. */
	void PlayComputerLevel(int32 Level);
	/** Ladder level of the computer match in progress, or 0 outside one. */
	int32 GetComputerMatchLevel() const { return ActiveComputerLevel; }
	/** Stores a finished computer match once; returns the level the win unlocked, or INDEX_NONE. */
	int32 RecordComputerMatchResult(bool bLocalTeamWon);

	UDominoPrototypeHUDWidget* GetPrototypeHUDWidget() const;
	UDominoMainMenuWidget* GetMainMenuWidget() const { return MainMenuWidget; }
	UDominoVariantWidget* GetVariantWidget() const { return VariantWidget; }
	bool IsShowingMainMenu() const { return bInMainMenu && MainMenuWidget != nullptr && VariantWidget == nullptr; }
	bool IsInitialShuffleReady() const;
	virtual void PreClientTravel(const FString& PendingURL,ETravelType TravelType,bool bIsSeamlessTravel) override;
	int32 LastBrandPhase=INDEX_NONE;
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

	/** Back key reaching the viewport (no widget focused) is routed to the in-game menu. */
	void HandleBackKey();

	UFUNCTION(BlueprintCallable, Category = "Domino|Presentation")
	void SetImmersiveLookYaw(float Yaw);

	virtual void Tick(float DeltaTime) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Domino|Prototype HUD")
	TSubclassOf<UDominoPrototypeHUDWidget> PrototypeHUDWidgetClass;

private:
	UPROPERTY(Transient) TObjectPtr<class UDominoReconnectStatusWidget> UdpStatusWidget;
	bool bUdpEnrollmentSent = false, bUdpSnapshotReady = false, bUdpActionPending = false;
	int64 UdpActionSequence = 0, LastAppliedUdpRevision = 0;
	FString LastUdpStatus;
	void TickUdpReconnect();
	bool SubmitOwnedAction(int32 Kind,int32 Index=0,int32 Side=0);
	UPROPERTY(Transient)
	TObjectPtr<UDominoPrototypeHUDWidget> PrototypeHUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UDominoMainMenuWidget> MainMenuWidget;
	UPROPERTY(Transient) TObjectPtr<UDominoVariantWidget> VariantWidget;
	#if WITH_EDITORONLY_DATA
	UPROPERTY(Transient) TObjectPtr<UDominonlineQAControlCenter> QAControlCenter;
	#endif

	UPROPERTY(Transient)
	bool bInMainMenu = true;
	EDominoGameplayOrientation GameplayOrientation = EDominoGameplayOrientation::Landscape;
	FIntPoint PresentationViewport = FIntPoint(1280, 720);
	void RequestPresentationOrientation(bool bFrontEnd);
	void EnterPlayerHostedLobby();

	UPROPERTY(Transient)
	TArray<class ADominoTileActor*> LocalHandVisuals;

	UPROPERTY(Transient)
	TObjectPtr<class ADominoBoardVisualizer> BoardVisualizer;
	UPROPERTY(Transient) TObjectPtr<class ADominoShufflePresentation> ShufflePresentation;
	UPROPERTY(Transient) TObjectPtr<ADominoCharacterPresentation> LocalShuffleBody;
	bool bPendingVsComputerAfterShuffle = false;
	int32 ActiveComputerLevel = 0;
	bool bActiveBlitz = false;
	double HandReplayStart = -1.0;
	TArray<FDominoPublicBoardTile> HandReplayBoard;
	/** Local play record (DominoPlayerStats): each finished hand counts once; INDEX_NONE until the first sighting. */
	int32 LastStatsHandSerial = INDEX_NONE;
	void RecordFinishedHandStats(const FDominoPresentationState& State);
	bool bComputerResultRecorded = false;
	int32 UnlockedByComputerResult = INDEX_NONE;

	/** One local presentation environment shared by ClassicTable and ImmersiveSeated. */
	UPROPERTY(Transient)
	TObjectPtr<ADominoCafeEnvironment> CafeEnvironment;

	UPROPERTY(Transient)
	TObjectPtr<class ADominoCafeEnvironmentV2> CafeEnvironmentV2;

	/** Per-seat drink/snack/hookah props (V2 only). */
	UPROPERTY(Transient)
	TObjectPtr<class ADominoTablePropPresenter> TablePropPresenter;
	uint32 TablePropBotSeed = 0;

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
	FDominoCameraControlPreference CameraControlPreference;
	float CurrentGyroscopeYaw = 0.f;
	float GyroscopeNeutralRadians = 0.f;
	bool bGyroscopeNeedsNeutral = true;
	bool bTouchCandidate = false;
	bool bTouchOrbitActive = false;
	FVector2D TouchStartPosition = FVector2D::ZeroVector;
	FVector2D LastTouchPosition = FVector2D::ZeroVector;
	float TouchOrbitVelocity = 0.f;
	bool bTouchWasDown = false;
	mutable FDominoPresentationState PresentationState;
	mutable FDominoPresentationPlayer PresentationPlayer;
	bool bLobbyNameSent = false;
	bool bTwoFingerGesture = false;
	bool bTouchSuppressedUntilRelease = false;
	FVector2D TwoFingerCenter = FVector2D::ZeroVector;
	float TwoFingerDistance = 0.f;
	double TouchPressTime = 0;
	FDominoTableDoubleTap TableDoubleTap;
	bool IsEligiblePassTablePoint(const FVector2D& Position) const;
	void HandleEmptyTableTap(const FVector2D& Position);
	FDelegateHandle ApplicationForegroundHandle;
	void TickCameraControls(float DeltaTime);
	void ApplyCombinedCameraOrbit();
	void CaptureGyroscopeNeutral();
	void HandleApplicationEnteredForeground();
	bool CanStartCameraOrbitAt(const FVector2D& ScreenPosition) const;
	void ApplyCameraPointerDelta(float HorizontalPixels, float DeltaTime);
	void SaveCameraControlPreference();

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
	void UpdateTablePropPresentation(int32 LocalSeat, const FDominoPresentationState* GS);
	void DispatchCharacterPresentationEvents(const FDominoPresentationState& GameState);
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
	friend struct FDominoWalletRefreshTestAccessor;
	friend struct FDominoCharacterPresentationTestAccessor;
	friend struct FDominoMobilePresentationTestAccessor;
	friend struct FDominoCameraControlTestAccessor;
	friend struct FDominoMasterFixTestAccessor;
	friend struct FDominoPreviewTestAccessor;
#endif
};
