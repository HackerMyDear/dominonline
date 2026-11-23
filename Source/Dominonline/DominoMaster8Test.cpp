#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoPresentationState.h"
#include "DominoMatchViewModel.h"
#include "DominoMockMatch.h"
#include "DominoTransportProtocol.h"
#include "DominonlineTournamentTypes.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster8Presentation,"Dominonline.Master8.Unit.WorkerPresentation",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster8Presentation::RunTest(const FString&)
{
    FDominoRemoteMatchView V;V.bValid=V.bPrivateHandSynchronized=true;V.LocalSeat=2;V.OwnerSeat=0;V.Turn=2;
    V.Status=TEXT("playing");V.MatchId=TEXT("0123456789abcdef0123456789abcdef");V.StateVersion=19;
    V.SetScores={12,21};V.MatchWins={1,2};V.Target=3;V.PrivateHand={0,8,48};V.Seats.SetNum(4);
    for(int32 I=0;I<4;++I){V.Seats[I].bAssigned=true;V.Seats[I].HandCount=I==2?3:7;}
    // Spatial board order differs from chronological sequence and canonical pips.
    V.Board={{9,2,1,0,1},{8,1,1,0,0},{10,1,3,1,2}};
    FDominoPresentationState S;S.FromWorker(V,true);FDominoPresentationPlayer P;P.FromWorker(V);
    TestEqual(TEXT("Worker revision"),S.AuthoritativeRevision,int64(19));TestEqual(TEXT("Worker seat"),P.SeatIndex,2);
    TestEqual(TEXT("Only owner's exact hand"),P.PrivateHand.Num(),3);TestEqual(TEXT("Opponent count only"),S.PublicSeatHandCounts[0],7);
    TestEqual(TEXT("Left oriented endpoint"),S.LeftOpenPip,2);TestEqual(TEXT("Right oriented endpoint"),S.RightOpenPip,3);
    TestEqual(TEXT("Chronological identity retained"),S.PublicPlayedTiles[0].PlacementSequence,1);
    TestEqual(TEXT("Opening identity retained"),S.PublicPlayedTiles[1].PlacementSide,INDEX_NONE);
    TestEqual(TEXT("Physical tile stays canonical"),S.PublicPlayedTiles[0].LeftPip,1);
    V.PrivateHand={1,16,32};P.FromWorker(V);TestEqual(TEXT("Same-count correction replaces identity"),P.PrivateHand[0].Right,1);
    V.bPrivateHandSynchronized=false;P.FromWorker(V);S.FromWorker(V,false);
    TestTrue(TEXT("Recovery clears unverified exact hand"),P.PrivateHand.IsEmpty());TestFalse(TEXT("Recovery fences input"),S.bInputSynchronized);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster8Clock,"Dominonline.Master8.Unit.RemoteDeadlinePrecision",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster8Clock::RunTest(const FString&)
{
    FDominoRemoteMatchView V;V.ServerTime=1792310400123;V.ReceivedSeconds=FPlatformTime::Seconds();V.Deadline=V.ServerTime+15000;
    V.Status=TEXT("playing");V.Turn=V.LocalSeat=0;V.PrivateHand={8};V.bOpening=true;V.RequiredDoubleTileId=8;
    FDominoPresentationState S;S.FromWorker(V,true);
    const float Remaining=S.ServerTimerEndTime-S.GetServerWorldTimeSeconds();
    TestTrue(TEXT("Epoch milliseconds preserve subsecond turn deadline"),Remaining>14.9f&&Remaining<=15.01f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster8Resolved,"Dominonline.Master8.Unit.ResolvedHandAndInitial13",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster8Resolved::RunTest(const FString&)
{
    FDominoRemoteMatchView V;V.Status=TEXT("round_completed");V.LastRoundNumber=3;V.LastRoundKind=TEXT("locked");V.LastRoundWinner=0;
    V.LastRoundAward=10;V.LastRoundBase=10;V.bInitial13Available=V.bInitial13Active=V.bInitial13WasActive=true;V.PhantomPoints=10;V.PhantomTeam=0;V.PhantomHands=1;V.OfficialAward=0;
    V.ResolvedHands={{0,1,1},{1,3,3},{2,5,5},{3,7,7}};
    FDominoPresentationState S;S.FromWorker(V,true);
    TestEqual(TEXT("Stable round serial"),S.LastHandResult.Serial,3);TestEqual(TEXT("All resolved players"),S.LastHandResult.Summary.Players.Num(),4);
    TestTrue(TEXT("Public round summaries never retain exact tiles"),S.LastHandResult.Summary.Players[1].RemainingTiles.IsEmpty());
    TestEqual(TEXT("Phantom award is not an official score"),S.LastHandResult.Summary.OfficialAwardedPoints,0);
    TestTrue(TEXT("GAME-003 remains active"),S.Initial13.bActive);TestEqual(TEXT("Phantom points presented"),S.Initial13.PhantomPoints,10);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster8DealBarrier,"Dominonline.Master8.Unit.SameCountDealBarrier",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster8DealBarrier::RunTest(const FString&)
{
    FDominoMockMatch Mock;Mock.Reset();FDominoMatchViewModel Model;FString Error;
    const auto Initial=DominonlineTournamentProtocol::Object(Mock.BuildSnapshot());
    TestEqual(TEXT("Initial authenticated snapshot"),Model.ApplySnapshot(Initial,TEXT("0123456789abcdef0123456789abcdef"),Error),EDominoMatchViewApplyResult::Applied);
    const auto Public=Initial->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));
    auto Patch=MakeShared<FJsonObject>();Patch->Values=Public->Values;Patch->Values.Remove(TEXT("id"));
    Patch->SetNumberField(TEXT("round"),2);Patch->SetNumberField(TEXT("version"),2);
    auto Event=MakeShared<FJsonObject>();Event->SetNumberField(TEXT("v"),1);Event->SetStringField(TEXT("type"),TEXT("event"));
    Event->SetStringField(TEXT("matchId"),Model.GetView().MatchId);Event->SetNumberField(TEXT("stateVersion"),2);
    Event->SetField(TEXT("moveId"),MakeShared<FJsonValueNull>());Event->SetNumberField(TEXT("serverTime"),Model.GetView().ServerTime);Event->SetObjectField(TEXT("patch"),Patch);
    TestEqual(TEXT("Public next deal applies"),Model.ApplyEvent(Event,Error),EDominoMatchViewApplyResult::Applied);
    TestFalse(TEXT("Seven old tiles cannot satisfy a new seven-tile private deal"),Model.GetView().bPrivateHandSynchronized);
    FDominoPresentationPlayer Player;Player.FromWorker(Model.GetView());TestTrue(TEXT("Old exact hand hidden at deal barrier"),Player.PrivateHand.IsEmpty());
    auto Fresh=DominonlineTournamentProtocol::Object(Mock.BuildSnapshot());Fresh->SetNumberField(TEXT("stateVersion"),2);
    const auto Payload=Fresh->GetObjectField(TEXT("payload"));const auto Next=Payload->GetObjectField(TEXT("public"));Next->SetNumberField(TEXT("version"),2);Next->SetNumberField(TEXT("round"),2);
    TestEqual(TEXT("Fresh private deal applies at same revision"),Model.ApplySnapshot(Fresh,Model.GetView().MatchId,Error),EDominoMatchViewApplyResult::Applied);
    TestTrue(TEXT("Fresh authenticated hand reopens barrier"),Model.GetView().bPrivateHandSynchronized);
    // A settled first-response deadlock can redeal within this same round.
    auto Placed=DominonlineTournamentProtocol::Object(Mock.BuildSnapshot());Placed->SetNumberField(TEXT("stateVersion"),3);
    auto PlacedPublic=Placed->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));
    PlacedPublic->SetNumberField(TEXT("version"),3);PlacedPublic->SetNumberField(TEXT("round"),2);
    PlacedPublic->SetBoolField(TEXT("opening"),false);PlacedPublic->SetField(TEXT("requiredDouble"),MakeShared<FJsonValueNull>());
    auto Tile=MakeShared<FJsonObject>();Tile->SetNumberField(TEXT("id"),8);Tile->SetNumberField(TEXT("left"),1);Tile->SetNumberField(TEXT("right"),1);
    Tile->SetNumberField(TEXT("sequence"),0);Tile->SetStringField(TEXT("side"),TEXT("left"));
    PlacedPublic->SetArrayField(TEXT("board"),{MakeShared<FJsonValueObject>(Tile)});
    PlacedPublic->SetArrayField(TEXT("ends"),{MakeShared<FJsonValueNumber>(1),MakeShared<FJsonValueNumber>(1)});
    TArray<TSharedPtr<FJsonValue>> Counts;for(int32 N:{7,6,7,7})Counts.Add(MakeShared<FJsonValueNumber>(N));PlacedPublic->SetArrayField(TEXT("handCounts"),Counts);
    TestEqual(TEXT("Opponent opening snapshot"),Model.ApplySnapshot(Placed,Model.GetView().MatchId,Error),EDominoMatchViewApplyResult::Applied);
    auto Redeal=DominonlineTournamentProtocol::Object(Mock.BuildSnapshot());auto RedealPublic=Redeal->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));
    RedealPublic->SetNumberField(TEXT("round"),2);RedealPublic->SetNumberField(TEXT("version"),4);
    auto RedealPatch=MakeShared<FJsonObject>();RedealPatch->Values=RedealPublic->Values;RedealPatch->Values.Remove(TEXT("id"));
    Event->SetNumberField(TEXT("stateVersion"),4);Event->SetObjectField(TEXT("patch"),RedealPatch);
    TestEqual(TEXT("Same-round board reset applies"),Model.ApplyEvent(Event,Error),EDominoMatchViewApplyResult::Applied);
    TestFalse(TEXT("Same-count same-round redeal also fences obsolete private identities"),Model.GetView().bPrivateHandSynchronized);
    Redeal->SetNumberField(TEXT("stateVersion"),4);
    TestEqual(TEXT("Redeal private snapshot applies"),Model.ApplySnapshot(Redeal,Model.GetView().MatchId,Error),EDominoMatchViewApplyResult::Applied);
    TestTrue(TEXT("Only fresh private snapshot reopens redeal input"),Model.GetView().bPrivateHandSynchronized);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster8ExtendedTarget,"Dominonline.Master8.Unit.ExtendedTargetSnapshots",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster8ExtendedTarget::RunTest(const FString&)
{
    for(int32 Target:{4,7})
    {
        FDominoMockMatch Mock;Mock.Reset();FDominoMatchViewModel Model;FString Error;
        auto Frame=DominonlineTournamentProtocol::Object(Mock.BuildSnapshot());
        auto Public=Frame->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));Public->SetNumberField(TEXT("target"),Target);
        TestEqual(TEXT("Authorized extended target snapshot applies"),Model.ApplySnapshot(Frame,TEXT("0123456789abcdef0123456789abcdef"),Error),EDominoMatchViewApplyResult::Applied);
        FDominoPresentationState S;S.FromWorker(Model.GetView(),true);
        TestEqual(TEXT("Extended target reaches existing HUD"),S.MatchTarget,Target);TestEqual(TEXT("Next extension target"),S.ProposedMatchTarget,Target+1);
        auto Patch=MakeShared<FJsonObject>();Patch->SetNumberField(TEXT("target"),Target+1);Patch->SetNumberField(TEXT("version"),2);
        auto Event=MakeShared<FJsonObject>();Event->SetNumberField(TEXT("v"),1);Event->SetStringField(TEXT("type"),TEXT("event"));Event->SetStringField(TEXT("matchId"),Model.GetView().MatchId);
        Event->SetNumberField(TEXT("stateVersion"),2);Event->SetNumberField(TEXT("serverTime"),Model.GetView().ServerTime);Event->SetField(TEXT("moveId"),MakeShared<FJsonValueNull>());Event->SetObjectField(TEXT("patch"),Patch);
        TestEqual(TEXT("Authorized extended target event applies"),Model.ApplyEvent(Event,Error),EDominoMatchViewApplyResult::Applied);
        TestEqual(TEXT("Event preserves dynamic target"),Model.GetView().Target,Target+1);
        auto Start=MakeShared<FJsonObject>();Start->SetStringField(TEXT("type"),TEXT("start_match"));Start->SetNumberField(TEXT("target"),Target);FString Envelope;
        TestFalse(TEXT("Room start choices remain 3, 5 or 6"),DominoTransportProtocol::BuildActionEnvelope(Model.GetView().MatchId,2,FGuid::NewGuid().ToString(EGuidFormats::Digits),Start,Envelope,Error));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendsVsBotsProjectionTest, "Dominonline.Worker.Wave6.FriendsVsBotsProjection",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendsVsBotsProjectionTest::RunTest(const FString&)
{
    FDominoRemoteMatchView View;
    View.bFriendsVsBots = true;
    View.bLocalOwner = true;
    View.Status = TEXT("waiting");
    View.Seats.SetNum(4);
    View.Seats[0].bAssigned = View.Seats[0].bReady = true;
    FDominoPresentationState State;
    State.FromWorker(View, true);
    TestFalse(TEXT("Host waits for a partner"), State.bCanStartMatch);
    View.Seats[2].bAssigned = View.Seats[2].bReady = true;
    View.Status = TEXT("lobby_ready");
    State.FromWorker(View, true);
    TestTrue(TEXT("Host can start with two partners seated"), State.bCanStartMatch);
    View.bLocalOwner = false;
    State.FromWorker(View, true);
    TestFalse(TEXT("Only the host can start"), State.bCanStartMatch);
    View.BotSeats = {1, 3};
    View.Status = TEXT("playing");
    State.FromWorker(View, true);
    TestTrue(TEXT("Both opponent seats are marked as bots"), State.PublicSeatBotControlled[1] && State.PublicSeatBotControlled[3]);
    return true;
}

#endif
