#if !UE_BUILD_SHIPPING
#include "DominoDevActions.h"
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineMatchServerRuntime.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "TimerManager.h"

bool FDominoDevActions::Policy(bool Standalone,bool LocalAuthority,bool ExplicitBotMatch,bool Authenticated,bool Online,bool Managed)
{return Standalone&&LocalAuthority&&ExplicitBotMatch&&!Authenticated&&!Online&&!Managed;}
bool FDominoDevActions::CanMutate(ADominoPlayerController* C)
{
    if(!IsInGameThread()||!IsValid(C)||!C->GetWorld()||!C->GetGameInstance())return false;
    UWorld* W=C->GetWorld();auto* M=W->GetAuthGameMode<ADominoGameMode>();
    auto* A=C->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    auto* T=C->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    if(!M||!A||!T||C->IsShowingMainMenu()||W->GetGameInstance()->GetWorld()!=W)return false;
    int32 Bots=0;for(bool Seat:M->bIntentionalBotSeats)Bots+=Seat?1:0;
    const auto* Context=W->GetGameInstance()->GetWorldContext();
    return Policy(W->GetNetMode()==NM_Standalone&&!W->GetNetDriver()&&Context&&!Context->PendingNetGame,
        C->IsLocalController()&&C->HasAuthority()&&M->HasAuthority(),Bots==3&&M->GetLobbyPlayerCount()==1&&M->IsGameplayInputPhase(),
        A->HasSession()||A->IsReady()||A->IsBusy(),C->IsCloudOnline()||T->GetTransportMode()!=EDominoTransportMode::Udp,
        M->MatchServerRuntime&&M->MatchServerRuntime->IsManaged());
}
bool FDominoDevActions::Execute(ADominoPlayerController* C,EDominoDevAction Action)
{
    if(!CanMutate(C))return false; // Rechecked for every entry, independent of disabled UI.
    auto* M=C->GetWorld()->GetAuthGameMode<ADominoGameMode>();
    auto Step=[&]()
    {
        const int32 Seat=M->GetCurrentPlayerIndex();TArray<FDominoTile> Hand;
        if(!M->GetServerHandForSeat(Seat,Hand))return false;
        M->GetWorld()->GetTimerManager().ClearTimer(M->BotActionTimerHandle);
        // Use the ordinary move/pass pipeline. QA-added hands can exceed the
        // timeout evaluator's seven-tile limit; rules and scoring still apply.
        if(!M->Board.HasAnyLegalMove(Hand))return M->TryPass(Seat).IsSuccess();
        const int32 Start=M->DealRandomStream.RandHelper(Hand.Num());
        for(int32 I=0;I<Hand.Num();++I)
            for(auto Side:{EDominoBoardSide::Left,EDominoBoardSide::Right})
                if(M->TryPlayTile(Seat,(Start+I)%Hand.Num(),Side).IsSuccess())return true;
        return false;
    };
    if(Action==EDominoDevAction::EndRound)
    {
        auto* Public=M->ResolvePublicGameState();if(!Public)return false;
        const int32 Serial=Public->LastHandResult.Serial;
        // An opening can legally redeal without awarding a score. Continue
        // through it until a real round-end result has been published.
        for(int32 I=0;I<256&&CanMutate(C)&&Public->LastHandResult.Serial==Serial;++I)if(!Step())return false;
        return Public->LastHandResult.Serial>Serial;
    }
    if(Action==EDominoDevAction::AutoBots)
    {
        int32 Count=0;
        while(Count<64&&CanMutate(C)&&M->ShouldBotActForCurrentTurn(M->GetCurrentPlayerIndex())){if(!Step())return false;++Count;}
        return Count>0;
    }
    // Keep the mandatory opening double intact; perform its legal opening first.
    if(M->Board.IsEmpty())
    {
        if(!Step())return false;
        if(Action==EDominoDevAction::NextTurn)return true;
    }
    if(!CanMutate(C))return false;
    if(Action==EDominoDevAction::NextTurn)
    {
        M->ClearAllTimers();M->TurnState.Initialize((M->GetCurrentPlayerIndex()+1)%4);
        M->RefreshPublicGameState();M->OrchestrateTimers();return true;
    }
    if(Action==EDominoDevAction::AddTile)
    {
        const int32 Seat=M->ResolveSeatForController(C);
        if(!M->ServerHands.IsValidIndex(Seat)||M->ServerHands[Seat].Num()>=14)return false;
        for(int32 Donor=0;Donor<4;++Donor)if(M->bIntentionalBotSeats[Donor]&&M->ServerHands[Donor].Num()>1)
        {
            int32 Index=M->ServerHands[Donor].IndexOfByPredicate([&](const FDominoTile& Tile){return M->Board.CanPlace(Tile,EDominoBoardSide::Left)||M->Board.CanPlace(Tile,EDominoBoardSide::Right);});
            if(Index==INDEX_NONE)Index=M->ServerHands[Donor].Num()-1;
            M->ServerHands[Seat].Add(M->ServerHands[Donor][Index]);M->ServerHands[Donor].RemoveAt(Index);
            M->RefreshPublicGameState();M->OrchestrateTimers();return true;
        }
    }
    return false;
}
#endif
