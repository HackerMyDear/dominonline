#include "DominoPresentationState.h"
#include "DominoPlayerState.h"
#include "DominoMatchViewModel.h"
#include "DominonlineSocialSubsystem.h"
#include "Engine/GameInstance.h"

void FDominoPresentationState::FromUdp(const ADominoGameState& S)
{
    *this = FDominoPresentationState{};
    ReconnectRoomId = S.ReconnectRoomId;
    AuthoritativeMatchId = S.AuthoritativeMatchId;
    AuthoritativeRevision = S.AuthoritativeRevision;
    LastHandResult = S.LastHandResult;
    Initial13 = S.Initial13;
    PublicPlayedTiles = S.PublicPlayedTiles;
    GameplayPhase = S.GameplayPhase;
    CurrentPlayerIndex = S.CurrentPlayerIndex;
    LeftOpenPip = S.LeftOpenPip;
    RightOpenPip = S.RightOpenPip;
    PlayedTileCount = S.PlayedTileCount;
    ConfirmedPassSerial = S.ConfirmedPassSerial;
    TeamASetScore = S.TeamASetScore;
    TeamBSetScore = S.TeamBSetScore;
    TeamAMatchWins = S.TeamAMatchWins;
    TeamBMatchWins = S.TeamBMatchWins;
    MatchTarget = S.MatchTarget;
    RequiredStartingDoublePip = S.RequiredStartingDoublePip;
    bHandActive = S.bHandActive;
    bSetComplete = S.bSetComplete;
    bMatchComplete = S.bMatchComplete;
    WinningTeamIndex = S.WinningTeamIndex;
    bExtensionVoteActive = S.bExtensionVoteActive;
    ProposedMatchTarget = S.ProposedMatchTarget;
    bCurrentPlayerBotControlled = S.bCurrentPlayerBotControlled;
    PublicSeatHandCounts = S.PublicSeatHandCounts;
    PublicSeatConnected = S.PublicSeatConnected;
    PublicSeatBotControlled = S.PublicSeatBotControlled;
    SocialMatchId = S.SocialMatchId;
    bTableGiftsAvailable = !SocialMatchId.IsEmpty();
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        if (S.GiftedDrinkKeys.IsValidIndex(Seat)) GiftedDrinkKey[Seat] = S.GiftedDrinkKeys[Seat];
        if (S.SocialSeatUsers.IsValidIndex(Seat)) SocialSeatUserIds[Seat] = S.SocialSeatUsers[Seat];
    }
    for (const APlayerState* Player : S.PlayerArray)
    {
        const auto* DominoPlayer = Cast<ADominoPlayerState>(Player);
        if (DominoPlayer && DominoPlayer->HasValidSeat() && DominoPlayer->bSeatConnected && !DominoPlayer->bBotControlled)
            PublicSeatTableProps[DominoPlayer->SeatIndex] = DominoPlayer->GetTableProps();
    }
    LobbyPlayerCount = S.LobbyPlayerCount;
    bSeatSelectionLobby = S.bSeatSelectionLobby;
    LobbySeatNames = S.LobbySeatNames;
    LobbySeatReady = S.LobbySeatReady;
    PublicSeatOccupied = S.PublicSeatOccupied;
    PublicSeatTeamIndices = S.PublicSeatTeamIndices;
    bCanStartMatch = S.bCanStartMatch;
    bCanStartVsComputer = S.bCanStartVsComputer;
    CurrentTimerMode = S.CurrentTimerMode;
    CurrentTimerDurationSeconds = S.CurrentTimerDurationSeconds;
    ServerTimerEndTime = S.ServerTimerEndTime;

    ClockSeconds = S.GetServerWorldTimeSeconds(); SampleSeconds = FPlatformTime::Seconds();
}
void FDominoPresentationPlayer::FromUdp(const ADominoPlayerState& S)
{
    SeatIndex=S.SeatIndex; DominoTeamIndex=S.DominoTeamIndex; bLobbyReady=S.bLobbyReady;
    bLobbyHost=S.bLobbyHost; bSeatConnected=S.bSeatConnected; bBotControlled=S.bBotControlled;
    PublicHandCount=S.PublicHandCount; PrivateHand=S.PrivateHand;
}

void FDominoPresentationState::ApplySocial(const UGameInstance* GameInstance)
{
    if (bCloudflare && GameInstance)
        if (const auto* Social = GameInstance->GetSubsystem<UDominonlineSocialSubsystem>()) Social->FillCloudPresentation(*this);
}
void FDominoPresentationPlayer::FromWorker(const FDominoRemoteMatchView& V)
{
    *this=FDominoPresentationPlayer{};
    SeatIndex=V.LocalSeat; DominoTeamIndex=SeatIndex>=0?SeatIndex%2:INDEX_NONE;
    bLobbyHost=V.bLocalOwner; bSeatConnected=V.bValid;
    if(V.Seats.IsValidIndex(SeatIndex)){bLobbyReady=V.Seats[SeatIndex].bReady;PublicHandCount=V.Seats[SeatIndex].HandCount;}
    if(V.bPrivateHandSynchronized)for(int32 Id:V.PrivateHand)PrivateHand.Add(FDominoTile(Id/7,Id%7));
}
void FDominoPresentationState::FromWorker(const FDominoRemoteMatchView& V, bool bCanInput)
{
    *this=FDominoPresentationState{}; bCloudflare=true; bInputSynchronized=bCanInput;
    SampleSeconds=FPlatformTime::Seconds(); ClockSeconds=V.ServerTime*.001+FMath::Max(0.,SampleSeconds-V.ReceivedSeconds);
    AuthoritativeMatchId=V.MatchId; AuthoritativeRevision=V.StateVersion;
    bSeatSelectionLobby=true; CurrentPlayerIndex=V.Turn; MatchTarget=V.Target;
    bHandActive=V.Status==TEXT("playing"); bMatchComplete=V.Status==TEXT("completed");
    bExtensionVoteActive=V.Status==TEXT("extension_vote"); ProposedMatchTarget=int32(FMath::Min(int64(MAX_int32),int64(V.Target)+1));
    GameplayPhase=bMatchComplete?EDominoGameplayPhase::MatchComplete:bExtensionVoteActive?EDominoGameplayPhase::ExtensionVote:
        V.Status==TEXT("round_completed")?EDominoGameplayPhase::ResolvingHand:
        bHandActive?(V.bOpening?EDominoGameplayPhase::WaitingForOpeningMove:EDominoGameplayPhase::TurnInProgress):EDominoGameplayPhase::WaitingForPlayers;
    WinningTeamIndex=V.Winner; RequiredStartingDoublePip=V.RequiredDoubleTileId>=0?V.RequiredDoubleTileId/8:INDEX_NONE;
    Initial13.bAvailable=V.bInitial13Available;Initial13.bActive=V.bInitial13Active;Initial13.bFirstOfficialScoreCommitted=V.bInitial13Committed;
    Initial13.PhantomTeam=V.PhantomTeam;Initial13.PhantomPoints=V.PhantomPoints;Initial13.ConsecutiveHands=V.PhantomHands;
    Initial13.LastHandAward=V.LastRoundAward;Initial13.LastOfficialAward=V.OfficialAward;
    if(V.SetScores.Num()==2){TeamASetScore=V.SetScores[0];TeamBSetScore=V.SetScores[1];}
    if(V.MatchWins.Num()==2){TeamAMatchWins=V.MatchWins[0];TeamBMatchWins=V.MatchWins[1];}
    bool Ready=true;
    for(int32 I=0;I<4;++I)
    {
        const bool Assigned=V.Seats.IsValidIndex(I)&&V.Seats[I].bAssigned;
        const bool R=Assigned&&V.Seats[I].bReady;
        if (Assigned) PublicSeatTableProps[I] = V.Seats[I].TableProps;
        PublicSeatOccupied.Add(Assigned);PublicSeatConnected.Add(Assigned);PublicSeatBotControlled.Add(V.BotSeats.Contains(I));
        PublicSeatTeamIndices.Add(I%2);PublicSeatHandCounts.Add(Assigned?V.Seats[I].HandCount:0);
        LobbySeatReady.Add(R);LobbySeatNames.Add(Assigned?V.Seats[I].DisplayName:FString());
        LobbyPlayerCount+=Assigned?1:0;Ready&=R;
    }
    const bool bReadyToStart = V.bFriendsVsBots ? V.Status == TEXT("lobby_ready") : Ready && LobbyPlayerCount == 4;
    bCanStartMatch = bReadyToStart && GameplayPhase == EDominoGameplayPhase::WaitingForPlayers && V.bLocalOwner && bCanInput;
    for(const auto& T:V.Board)
    {
        FDominoPublicBoardTile P;P.LeftPip=T.Id/7;P.RightPip=T.Id%7;P.OrientedLeft=T.Left;P.OrientedRight=T.Right;
        P.PlacementSequence=T.Sequence;P.PlacementSide=T.Sequence==0?INDEX_NONE:T.Side;PublicPlayedTiles.Add(P);
    }
    PlayedTileCount=PublicPlayedTiles.Num();
    if(PlayedTileCount){LeftOpenPip=PublicPlayedTiles[0].OrientedLeft;RightOpenPip=PublicPlayedTiles.Last().OrientedRight;}
    // Deadlines use a small relative clock, avoiding float precision loss at Unix epoch magnitudes.
    const double Remaining=V.Deadline>=0?V.Deadline*.001-ClockSeconds:0.;
    const double VoteRemaining=V.VoteDeadline>=0?V.VoteDeadline*.001-ClockSeconds:0.;
    ClockSeconds=0;ServerTimerEndTime=float(bExtensionVoteActive?VoteRemaining:Remaining);
    if(bHandActive)
    {
        bool Legal=false;
        if(V.Turn==V.LocalSeat)for(int32 Id:V.PrivateHand)
            Legal|=V.bOpening?(RequiredStartingDoublePip==INDEX_NONE||Id==V.RequiredDoubleTileId):
                Id/7==LeftOpenPip||Id%7==LeftOpenPip||Id/7==RightOpenPip||Id%7==RightOpenPip;
        CurrentTimerMode=V.Turn==V.LocalSeat&&!Legal?EDominoPublicTimerMode::Pass:EDominoPublicTimerMode::NormalMove;
    }
    if(!V.LastRoundKind.IsEmpty())
    {
        auto& R=LastHandResult;R.Serial=V.LastRoundNumber;R.WinningTeam=V.LastRoundWinner;R.Points=V.LastRoundAward;
        R.bAwaitingContinue=V.Status==TEXT("round_completed");R.FinalBoard=PublicPlayedTiles;R.RemainingCounts=PublicSeatHandCounts;
        R.ReviewDeadline=float(Remaining);for(int32 I=0;I<V.Continued.Num();++I)if(V.Continued[I])R.ContinuedSeats.Add(I);
        auto& S=R.Summary;S.bValid=true;S.WinningTeam=R.WinningTeam;S.LosingTeam=R.WinningTeam>=0?1-R.WinningTeam:INDEX_NONE;
        S.ResolvingSeat=V.LastRoundActor;S.AwardedPoints=R.Points;S.OfficialAwardedPoints=R.Points;S.BaseAward=V.LastRoundBase;
        S.CarryOut=V.LastRoundCarry;S.Team0SetScore=TeamASetScore;S.Team1SetScore=TeamBSetScore;
		S.CarryIn=V.LastRoundCarryIn;
        S.Team0MatchWins=TeamAMatchWins;S.Team1MatchWins=TeamBMatchWins;S.MatchTarget=MatchTarget;S.bMatchComplete=bMatchComplete;
        S.Reason=V.LastRoundKind==TEXT("normal")?EDominoHandEndReason::NormalFinish:V.LastRoundKind==TEXT("locked")?EDominoHandEndReason::BlockedWin:EDominoHandEndReason::EqualityCarry;
        S.bInitial13RuleApplied=V.bInitial13WasActive;S.bInitial13PhaseStillActive=V.bInitial13Active;
        if(V.bInitial13Available)S.OfficialAwardedPoints=V.OfficialAward;
        S.Initial13Explanation=V.bInitial13Active?TEXT("13 xal mərhələsi: rəsmi hesab hələ açılmayıb."):TEXT("İlkin 13 xal mərhələsi tamamlanıb.");
        for(const auto& H:V.ResolvedHands)
        {
            FDominoHandEndPlayer P;P.Seat=H.Seat;P.Team=H.Seat%2;P.HandPoints=H.Points;P.RemainingPips=H.Pips;
            // Cloud snapshots carry only resolved score summaries. Do not infer or
            // render an opponent's final tiles from public match state.
            P.bLoneDoubleBlank=false;
            if(P.Team==0)S.Team0Subtotal+=H.Points;else S.Team1Subtotal+=H.Points;
            S.Players.Add(MoveTemp(P));
        }
    }
}
