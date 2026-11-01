// Links real unchanged Unreal rule .cpp files. ADominoGameMode is NOT linked:
// this harness mirrors its selection-then-gate orchestration for the regression.
#include <iostream>
#include <sstream>
#include "DominoDealer.h"
#include "DominoHandRules.h"
#include "DominoHandStartRules.h"
#include "DominoFirstResponseRules.h"
#include "DominoAutoMoveRules.h"
#include "DominoAutoPassRules.h"
#include "DominoImmediateLockRules.h"
#include "DominoHandOutcomeRules.h"
#include "DominoSetScoreState.h"
#include "DominoSetResultRules.h"
#include "DominoMatchState.h"
#include "DominoInitial13PointRule.h"
FDominoTile tile(int32 id){return FDominoTile(id/7,id%7);} int32 id(const FDominoTile& t){return std::min(t.Left,t.Right)*7+std::max(t.Left,t.Right);}
void handsJson(const TArray<TArray<FDominoTile>>& h){std::cout<<"[";for(int s=0;s<h.Num();s++){if(s)std::cout<<",";std::cout<<"[";for(int j=0;j<h[s].Num();j++){if(j)std::cout<<",";std::cout<<id(h[s][j]);}std::cout<<"]";}std::cout<<"]";}
int main(){std::string line;while(std::getline(std::cin,line)){std::istringstream in(line);std::string op;in>>op;

 if(op=="INITIAL13"){
   int count;in>>count;FDominoInitial13PointRule gate;gate.ResetForNewMatch();FDominoSetScoreState scores;
   std::cout<<"[";
   for(int i=0;i<count;i++){
     int winner,award;in>>winner>>award;if(scores.IsSetComplete())scores.Reset();FDominoHandOutcome outcome;
     outcome.Type=winner<0?EDominoHandOutcomeType::LockedTie:EDominoHandOutcomeType::NormalWin;
     if(winner>=0)outcome.WinningTeam=static_cast<EDominoTeam>(winner);
     outcome.BaseAward=award;outcome.FinalAwardedPoints=award;
     auto result=gate.ApplyCompletedHand(outcome,i+1,scores);
     if(i)std::cout<<",";
     std::cout<<"{\"accepted\":"<<(result.IsSuccess()?"true":"false")<<",\"active\":"<<(gate.IsActive()?"true":"false")<<",\"points\":"<<gate.GetPhantomPoints()<<",\"hands\":"<<gate.GetConsecutiveHands()<<",\"phantomTeam\":"<<gate.GetPhantomTeam()<<",\"officialAward\":"<<gate.GetLastOfficialAward()<<",\"scores\":["<<scores.GetTeamAScore()<<","<<scores.GetTeamBScore()<<"]}";
   }
   std::cout<<"]\n";continue;
 }
 if(op=="DEAL"){uint32 seed;in>>seed;FRandomStream rng(seed);auto d=FDominoDealer::DealStandardSet(rng);FDominoHandStartState hs;auto start=FDominoHandStartRules::ResolveStart(hs,d.Hands);std::cout<<"{\"accepted\":"<<(d.IsSuccess()?"true":"false")<<",\"hands\":";handsJson(d.Hands);std::cout<<",\"starter\":"<<start.StartingPlayerIndex<<"}\n";continue;}
 if(op=="HAND"){int n,x;in>>n;TArray<FDominoTile> h;while(n--){in>>x;h.Add(tile(x));}auto r=FDominoHandRules::ValidateHand(h);std::cout<<"{\"redeal\":"<<(r.bRequiresRedeal?"true":"false")<<",\"score\":"<<FDominoLockRules::CalculateHandScore(h).Score<<"}\n";continue;}
 int actor,turn,carry,first,required,sa,sb,wa,wb,target,choice,bn;in>>actor>>turn>>carry>>first>>required>>sa>>sb>>wa>>wb>>target>>choice>>bn;
 FDominoBoard board;for(int i=0;i<bn;i++){int x,s;in>>x>>s;if(i==0)board.PlaceFirstTile(tile(x));else board.PlaceTile(tile(x),static_cast<EDominoBoardSide>(s));}
 TArray<TArray<FDominoTile>> hands;hands.SetNum(4);for(int s=0;s<4;s++){int n,x;in>>n;while(n--){in>>x;hands[s].Add(tile(x));}}
 int action,x,side;in>>action>>x>>side;FDominoTurnState turns;turns.Initialize(turn);FDominoTieCarryState ties;ties.ApplyTieCandidate(carry);
 FDominoSetScoreState scores;for(int s=0;s<2;s++){int v=s?sb:sa;if(v){FDominoHandOutcome o;o.Type=EDominoHandOutcomeType::NormalWin;o.WinningTeam=static_cast<EDominoTeam>(s);o.FinalAwardedPoints=v;scores.ApplyHandOutcome(o);}}
 FDominoMatchState match;match.Reset(target);for(int s=0;s<2;s++)for(int n=0;n<(s?wb:wa);n++){FDominoSetResult r;r.WinningTeam=static_cast<EDominoTeam>(s);r.MatchWinsAwarded=1;match.ApplySetResult(r);}
 auto nextBoard=board;auto nextHands=hands;auto nextTurn=turns;bool accepted=false,gateAllowed=true,redeal=false;int selected=-1,options=0;
 if(action==2){FRandomStream rng(1,choice);if(board.IsEmpty()&&first){int i=hands[actor].IndexOfByKey(FDominoTile(required,required));if(i>=0){accepted=nextTurn.TryPlayFirstTile(actor,i,hands[actor][i],nextHands[actor],nextBoard).IsSuccess();selected=i;}}
 else if(!board.HasAnyLegalMove(hands[actor]))accepted=FDominoAutoPassRules::Execute(nextTurn,board,hands,actor,true).IsSuccess();
 else{auto r=FDominoAutoMoveRules::Execute(nextTurn,nextBoard,nextHands,actor,true,rng,ties);accepted=r.IsSuccess();selected=r.SelectedTileIndex;options=r.LegalMoveOptionCount;side=static_cast<int>(r.SelectedSide);
 if(accepted&&!board.IsEmpty()){FDominoImmediateLockCandidate c;c.HandTileIndex=selected;c.Side=r.SelectedSide;auto g=FDominoImmediateLockRules::Evaluate(board,hands,actor,c,ties);gateAllowed=g.IsSuccess()&&g.bCandidateAllowed;accepted=gateAllowed;}}}
 else if(action==1)accepted=!board.IsEmpty()&&nextTurn.TryPass(actor,hands[actor],board).IsSuccess();
 else{int index=hands[actor].IndexOfByKey(tile(x));if(board.IsEmpty()){if(!first||x==required*7+required)accepted=nextTurn.TryPlayFirstTile(actor,index,tile(x),nextHands[actor],nextBoard).IsSuccess();}
 else{FDominoImmediateLockCandidate c;c.HandTileIndex=index;c.Side=static_cast<EDominoBoardSide>(side);auto g=FDominoImmediateLockRules::Evaluate(board,hands,actor,c,ties);gateAllowed=g.IsSuccess()&&g.bCandidateAllowed;if(gateAllowed)accepted=nextTurn.TryPlayTile(actor,index,tile(x),nextHands[actor],nextBoard,c.Side).IsSuccess();}}
 FDominoHandOutcome outcome;
 if(accepted){if(board.IsEmpty()){FDominoHandStartState handStart;if(!first)handStart.PrepareNextHand(actor);auto response=FDominoFirstResponseRules::Evaluate(nextBoard,nextHands,actor,handStart);redeal=response.IsSuccess()&&response.bSpecialRedealRequired;}
 if(!redeal){outcome=FDominoHandOutcomeRules::Resolve(nextBoard,nextHands,actor,ties);if(outcome.IsFinished())scores.ApplyHandOutcome(outcome);if(scores.IsSetComplete())match.ApplySetResult(FDominoSetResultRules::Resolve(scores));}
 board=nextBoard;hands=nextHands;turns=nextTurn;}
 int duration=FDominoTurnTimerRules::Evaluate(board,hands,turns.GetCurrentPlayerIndex()).DurationSeconds;
 std::cout<<"{\"accepted\":"<<(accepted?"true":"false")<<",\"gateAllowed\":"<<(gateAllowed?"true":"false")<<",\"redeal\":"<<(redeal?"true":"false")<<",\"selected\":"<<selected<<",\"options\":"<<options<<",\"ends\":";
 if(board.IsEmpty())std::cout<<"null";else std::cout<<"["<<board.GetLeftOpenPip()<<","<<board.GetRightOpenPip()<<"]";
 std::cout<<",\"turn\":"<<turns.GetCurrentPlayerIndex()<<",\"counts\":[";for(int s=0;s<4;s++){if(s)std::cout<<",";std::cout<<hands[s].Num();}
 std::cout<<"],\"kind\":"<<static_cast<int>(outcome.Type)<<",\"winner\":"<<(outcome.WinningTeam.IsSet()?static_cast<int>(outcome.WinningTeam.GetValue()):-1)<<",\"award\":"<<outcome.FinalAwardedPoints<<",\"carry\":"<<ties.GetPendingTiePoints()<<",\"setScores\":["<<scores.GetTeamAScore()<<","<<scores.GetTeamBScore()<<"],\"matchWins\":["<<match.GetTeamAMatchWins()<<","<<match.GetTeamBMatchWins()<<"],\"matchWinner\":"<<(match.GetWinningTeam().IsSet()?static_cast<int>(match.GetWinningTeam().GetValue()):-1)<<",\"duration\":"<<duration<<"}\n";
}}
