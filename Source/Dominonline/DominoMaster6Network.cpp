#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
#include "DominoMaster6Network.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoHandEndWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominonlineSecureGameInstance.h"
#include "DominonlineTournamentTypes.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/DateTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "UObject/UObjectIterator.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

bool FDominoMaster6Network::Tick(ADominoPlayerController* PC,const FString& Root,int32 Seat)
{
    // Completion observations are immutable once captured. A peer may now leave;
    // do not demand a fresh four-replica barrier after its disconnect changes state.
    if(bCompleted)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"))&&!IFileManager::Get().FileExists(*(Root/TEXT("allow-return"))))return false;
        for(int32 I=0;I<4;++I)if(!IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("completed%d.json"),I))))return false;
        return true;
    }
    const auto* S=PC->GetWorld()->GetGameState<ADominoGameState>();
    const auto* P=PC->GetPlayerState<ADominoPlayerState>();
    const auto* Game=Cast<UDominonlineSecureGameInstance>(PC->GetGameInstance());
    if(!S || !P || !Game || P->SeatIndex!=Seat)return false;
    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"))&&!PC->IsUdpSnapshotReady())return false;
    // NullRHI has no Slate paint loop. Exercise the real HUD projection path
    // explicitly; this observes a widget model, not a rendered screenshot.
    if(auto* HUD=PC->GetPrototypeHUDWidget()){HUD->TakeWidget();HUD->RefreshFromReplicatedState();}
    if(S->bHandActive && (!S->PublicSeatHandCounts.IsValidIndex(Seat) || P->PrivateHand.Num()!=S->PublicSeatHandCounts[Seat]))return false;
    FString Signature=FString::Printf(TEXT("%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%s;"),
        static_cast<int32>(S->GameplayPhase),S->CurrentPlayerIndex,S->PlayedTileCount,S->ConfirmedPassSerial,
        S->LastHandResult.Serial,S->TeamASetScore,S->TeamBSetScore,S->TeamAMatchWins,S->TeamBMatchWins,
        S->WinningTeamIndex,S->bMatchComplete,S->LastHandResult.Points,S->LastHandResult.WinningTeam,
        S->Initial13.PhantomTeam,S->Initial13.PhantomPoints,*Game->GetPlayerHostedRoomCode());
    for(const auto& N:S->LobbySeatNames)Signature+=N+TEXT(";");
    for(int32 Count:S->PublicSeatHandCounts)Signature+=FString::Printf(TEXT("h%d;"),Count);
    for(const auto& T:S->PublicPlayedTiles)Signature+=FString::Printf(TEXT("%d:%d:%d:%d:%d:%d;"),T.LeftPip,T.RightPip,T.OrientedLeft,T.OrientedRight,T.PlacementSequence,T.PlacementSide);
    auto Record=MakeShared<FJsonObject>();
    Record->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Record->SetStringField(TEXT("signature"),Signature);
    Record->SetStringField(TEXT("room"),Game->GetPlayerHostedRoomCode());
    Record->SetNumberField(TEXT("seat"),Seat);Record->SetNumberField(TEXT("team"),P->DominoTeamIndex);
    Record->SetNumberField(TEXT("phase"),static_cast<int32>(S->GameplayPhase));
    Record->SetNumberField(TEXT("turn"),S->CurrentPlayerIndex);Record->SetNumberField(TEXT("played"),S->PlayedTileCount);
    Record->SetNumberField(TEXT("pass_serial"),S->ConfirmedPassSerial);Record->SetNumberField(TEXT("hand_serial"),S->LastHandResult.Serial);
    Record->SetNumberField(TEXT("team_a_score"),S->TeamASetScore);Record->SetNumberField(TEXT("team_b_score"),S->TeamBSetScore);
    Record->SetNumberField(TEXT("team_a_wins"),S->TeamAMatchWins);Record->SetNumberField(TEXT("team_b_wins"),S->TeamBMatchWins);
    Record->SetNumberField(TEXT("winner"),S->WinningTeamIndex);Record->SetNumberField(TEXT("hand_points"),S->LastHandResult.Points);
    Record->SetBoolField(TEXT("match_complete"),S->bMatchComplete);
    Record->SetBoolField(TEXT("authority"),PC->HasAuthority());
    Record->SetNumberField(TEXT("revision"),S->AuthoritativeRevision);
    Record->SetNumberField(TEXT("snapshot_revision"),P->OwnerRevision.Revision);
    Record->SetNumberField(TEXT("epoch"),Game->GetUdpEpoch());
    Record->SetStringField(TEXT("digest"),P->OwnerRevision.Digest);
    Record->SetStringField(TEXT("match"),S->AuthoritativeMatchId);
    int32 OtherPrivateHands=0;
    if(!PC->HasAuthority())for(const auto& Other:S->PlayerArray)
        if(const auto* PS=Cast<ADominoPlayerState>(Other);PS&&PS!=P)OtherPrivateHands+=PS->PrivateHand.Num();
    Record->SetNumberField(TEXT("other_private_tiles"),OtherPrivateHands);
    TArray<TSharedPtr<FJsonValue>> BoardIds;
    for(const auto& T:S->PublicPlayedTiles)BoardIds.Add(MakeShared<FJsonValueNumber>(FMath::Min(T.LeftPip,T.RightPip)*7+FMath::Max(T.LeftPip,T.RightPip)));
    Record->SetArrayField(TEXT("board_ids"),BoardIds);
    TArray<TSharedPtr<FJsonValue>> Own;
    for(const auto T:P->PrivateHand)Own.Add(MakeShared<FJsonValueNumber>(FMath::Min(T.Left,T.Right)*7+FMath::Max(T.Left,T.Right)));
    Record->SetArrayField(TEXT("own_hand"),Own);
    bool bResultVisible=false;
    for(TObjectIterator<UDominoHandEndWidget> It;It;++It)
        if(It->GetWorld()==PC->GetWorld() && It->IsReviewVisible() && It->GetRenderedPlayerCount()==4 && !It->GetHeaderText().IsEmpty())
        {bResultVisible=true;Record->SetStringField(TEXT("result_header"),It->GetHeaderText());break;}
    Record->SetBoolField(TEXT("result_visible"),bResultVisible);
    FString Json;FJsonSerializer::Serialize(Record,TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json));
    if(LastSignature!=Signature)
    {
        LastSignature=Signature;
        FFileHelper::SaveStringToFile(Json+TEXT("\n"),*(Root/FString::Printf(TEXT("states%d.jsonl"),Seat)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    }
    // Each barrier is written by the process reading its own real replicated state.
    FFileHelper::SaveStringToFile(Json,*(Root/FString::Printf(TEXT("observed%d.json"),Seat)));
    for(int32 I=0;I<4;++I)
    {
        FString PeerJson;
        if(!FFileHelper::LoadFileToString(PeerJson,*(Root/FString::Printf(TEXT("observed%d.json"),I))))return false;
        auto Peer=DominonlineTournamentProtocol::Object(PeerJson);
        if(!Peer || Peer->GetStringField(TEXT("signature"))!=Signature)return false;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"))&&!IFileManager::Get().FileExists(*(Root/TEXT("resume-gameplay"))))return false;
    if(S->LastHandResult.bAwaitingContinue && bResultVisible)
    {
        FFileHelper::SaveStringToFile(Json,*(Root/FString::Printf(TEXT("hand%d-seat%d.json"),S->LastHandResult.Serial,Seat)));
        // Every process must save its own actual result before any process
        // requests Continue. The observation barrier above only proves the
        // state was sampled, not that every result widget/file was captured.
        // Without this barrier a fast peer advances the next hand while a
        // reconnecting/slower peer still needs to record the previous result.
        for(int32 I=0;I<4;++I)
            if(!IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("hand%d-seat%d.json"),S->LastHandResult.Serial,I))))return false;
        if(S->bMatchComplete)
        {
            if(!bCompleted){FFileHelper::SaveStringToFile(Json,*(Root/FString::Printf(TEXT("completed%d.json"),Seat)));bCompleted=true;}
            for(int32 I=0;I<4;++I)if(!IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("completed%d.json"),I))))return false;
            if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"))&&!IFileManager::Get().FileExists(*(Root/TEXT("allow-return"))))return false;
            return true;
        }
        if(ContinueSerial!=S->LastHandResult.Serial)
        {ContinueSerial=S->LastHandResult.Serial;PC->RequestContinueHandFromHUD(ContinueSerial);}
        return false;
    }
    if(S->GameplayPhase==EDominoGameplayPhase::ExtensionVote)
    {
        if(VotedHand!=S->LastHandResult.Serial){VotedHand=S->LastHandResult.Serial;PC->RequestExtensionVoteFromHUD(2);}
        return false;
    }
    if(!S->bHandActive || S->CurrentPlayerIndex!=Seat || PC->IsGameplayPresentationBusy())return false;
    if(RequestSignature!=Signature){RequestSignature=Signature;Candidate=0;bPending=false;}
    if(bPending)
    {
        if(PC->GetActionFeedbackRevision()==FeedbackRevision || PC->WasLatestActionSuccessful())return false;
        bPending=false;
        if(!PC->GetLatestActionFeedback().Contains(TEXT("Köhnə")))++Candidate;
    }
    TArray<TPair<int32,int32>> Options;
    for(int32 I=0;I<P->PrivateHand.Num();++I)
    {
        const auto T=P->PrivateHand[I];
        if(S->PlayedTileCount==0)
        {if(S->RequiredStartingDoublePip==INDEX_NONE || (T.Left==S->RequiredStartingDoublePip && T.Right==T.Left))Options.Add({I,1});}
        else for(int32 Side=0;Side<2;++Side)
        {const int32 Open=Side==0?S->LeftOpenPip:S->RightOpenPip;if(T.Left==Open || T.Right==Open)Options.Add({I,Side});}
    }
    FeedbackRevision=PC->GetActionFeedbackRevision();bPending=true;
    if(Options.IsValidIndex(Candidate))PC->RequestPlayTileFromHUD(Options[Candidate].Key,Options[Candidate].Value);
    else if(S->PlayedTileCount>0)PC->RequestPassFromHUD();
    return false;
}
#endif
