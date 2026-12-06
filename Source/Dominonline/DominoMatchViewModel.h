#pragma once

#include "CoreMinimal.h"
#include "DominoTableProps.h"

class FJsonObject;

enum class EDominoMatchViewApplyResult : uint8
{
	Applied,
	IgnoredStaleOrDuplicate,
	NeedsSnapshot,
	Rejected,
};

enum class EDominoRemoteActionLifecycle : uint8
{
	Idle,
	Selected,
	PendingServer,
	Accepted,
	Rejected,
	Recovering,
};

struct DOMINONLINE_API FDominoRemoteBoardTile
{
	int32 Id = INDEX_NONE;
	int32 Left = INDEX_NONE;
	int32 Right = INDEX_NONE;
	int32 Side = INDEX_NONE; // 0 = left, 1 = right
	int32 Sequence = INDEX_NONE;
};

struct DOMINONLINE_API FDominoRemoteSeatView
{
	bool bAssigned = false;
	bool bReady = false;
	bool bIsBot = false;
	int32 HandCount = 0;
	int32 Team = INDEX_NONE;
	FString DisplayName;
	FDominoTablePropLoadout TableProps;
};

/** Public score summary for a resolved hand. Exact tiles remain private to their owner. */
struct FDominoRemoteResolvedHand
{
	int32 Seat=INDEX_NONE, Points=0, Pips=0;
};
struct DOMINONLINE_API FDominoRemoteMatchView
{
	bool bValid = false;
	bool bPrivateHandSynchronized = false;
	FString MatchId;
	bool bFriendsVsBots = false;
	/** Chaos friend room: one house rule per round ("double_stakes", "blitz", "big_bonus"). */
	bool bChaos = false;
	FString ChaosRule;
	FString Status;
	int64 StateVersion = INDEX_NONE;
	int64 ServerTime = 0;
	double ReceivedSeconds = 0;
	bool bLocalOwner = false;
	int32 LastRoundNumber = 0;
	int32 OwnerSeat = INDEX_NONE;
	int32 LocalSeat = INDEX_NONE;
	int32 Turn = INDEX_NONE;
	int64 Deadline = INDEX_NONE;
	bool bOpening = false;
	int32 RequiredDoubleTileId = INDEX_NONE;
	int32 Target = 0;
	int32 Round = 0;
	int32 Winner = INDEX_NONE;
	int64 CompletedAt = INDEX_NONE;
	int64 VoteDeadline = INDEX_NONE;
	TArray<FDominoRemoteSeatView> Seats;
	TArray<FDominoRemoteBoardTile> Board;
	TArray<int32> PrivateHand;
	TArray<int32> SetScores;
	TArray<int32> MatchWins;
	FString LastRoundKind;
	int32 LastRoundWinner = INDEX_NONE;
	int32 LastRoundAward = 0;
	int32 LastRoundBase = 0;
	int32 LastRoundCarry = 0;
	int32 LastRoundCarryIn = 0;
	int32 LastRoundActor = INDEX_NONE;
	TArray<bool> Continued;
	TArray<FDominoRemoteResolvedHand> ResolvedHands;
	bool bInitial13Available=false,bInitial13Active=false,bInitial13WasActive=false,bInitial13Committed=false;
	int32 PhantomTeam=INDEX_NONE,PhantomPoints=0,PhantomHands=0,OfficialAward=0;
	TArray<int32> BotSeats;
	bool IsBotOnlyNoRewardMatch() const { return BotSeats.Num() >= 3; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FDominoRemoteMatchViewChanged, const FDominoRemoteMatchView&);
DECLARE_MULTICAST_DELEGATE_OneParam(FDominoRemoteActionLifecycleChanged, EDominoRemoteActionLifecycle);

/** Pure data projection of protocol-v1 state. It never writes ADominoGameState or PlayerState. */
class DOMINONLINE_API FDominoMatchViewModel
{
public:
	const FDominoRemoteMatchView& GetView() const { return View; }
	EDominoRemoteActionLifecycle GetActionLifecycle() const { return ActionLifecycle; }
	const FString& GetPendingMoveId() const { return PendingMoveId; }
	int64 GetPendingExpectedVersion() const { return PendingExpectedVersion; }
	int64 GetAcknowledgedVersion() const { return AcknowledgedVersion; }

	EDominoMatchViewApplyResult ApplySnapshot(const TSharedPtr<FJsonObject>& Message, const FString& ExpectedMatchId, FString& OutError);
	EDominoMatchViewApplyResult ApplyEvent(const TSharedPtr<FJsonObject>& Message, FString& OutError);

	bool CanStartAction(const TSharedPtr<FJsonObject>& Action, FString& OutError) const;
	bool SelectPlayTile(int32 TileId, const FString& Side, FString& OutError);
	bool BuildSelectedActionEnvelope(FString& OutJson, FString& OutError) const;
	void CancelSelectedAction();
	bool BeginAction(const TSharedPtr<FJsonObject>& Action, const FString& MoveId, int64 ExpectedVersion, FString& OutError);
	void MarkActionSubmitted();
	void HandleAcknowledgement(const TSharedPtr<FJsonObject>& Message);
	void HandleServerError(const FString& ErrorCode);
	void BeginRecovery();
	bool BuildRecoveryRetryEnvelope(FString& OutJson, FString& OutError) const;
	void Clear();

	FDominoRemoteMatchViewChanged OnViewChanged;
	FDominoRemoteActionLifecycleChanged OnActionLifecycleChanged;

private:
	FDominoRemoteMatchView View;
	TSharedPtr<FJsonObject> CurrentPublicState;
	TSharedPtr<FJsonObject> SelectedAction;
	TSharedPtr<FJsonObject> PendingAction;
	FString PendingMoveId;
	int64 PendingExpectedVersion = INDEX_NONE;
	int64 AcknowledgedVersion = INDEX_NONE;
	EDominoRemoteActionLifecycle ActionLifecycle = EDominoRemoteActionLifecycle::Idle;

	void SetActionLifecycle(EDominoRemoteActionLifecycle NewState);
	bool CanReplaceAction() const;
	EDominoMatchViewApplyResult ApplySnapshotInternal(const TSharedPtr<FJsonObject>& Message, const FString& ExpectedMatchId, FString& OutError, bool bAllowPrivateHandMismatch);
};
