#pragma once
#if !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
class ADominoPlayerController;
enum class EDominoDevAction : uint8 { EndRound, NextTurn, AutoBots, AddTile };
/** Native, local-only temporary bridge. No RPC, Exec or backend write API. */
class FDominoDevActions
{
public:
    static bool CanMutate(ADominoPlayerController* Controller);
    static bool Execute(ADominoPlayerController* Controller,EDominoDevAction Action);
    static bool Policy(bool Standalone,bool LocalAuthority,bool ExplicitBotMatch,bool Authenticated,bool Online,bool Managed);
};
#endif
