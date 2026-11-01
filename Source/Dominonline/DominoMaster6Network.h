#pragma once
#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
class ADominoPlayerController;
/** Observes actual replicas and sends ordinary owning-controller requests. */
struct FDominoMaster6Network
{
    FString LastSignature,RequestSignature;
    int32 Candidate=0,FeedbackRevision=0,ContinueSerial=INDEX_NONE,VotedHand=INDEX_NONE;
    bool bPending=false,bCompleted=false;
    bool Tick(ADominoPlayerController* PC,const FString& Root,int32 Seat);
};
#endif
