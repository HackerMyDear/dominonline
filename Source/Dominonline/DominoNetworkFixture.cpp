// Explicit opt-in local encrypted transport fixture. No Supabase account requests.
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
#include "DominonlineSecureGameInstance.h"
#include "DominonlineTournamentTypes.h"
#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoBranding.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Containers/Ticker.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonObject.h"
#include "DominoMaster6Network.h"

namespace
{
    FDominoTablePropLoadout FixtureTableProps(int32 Seat)
    {
        static const TCHAR* Drinks[] = {TEXT("drink_classic_tea"), TEXT("drink_cola"), TEXT("drink_energy"), TEXT("drink_ayran")};
        return {Drinks[Seat], TEXT("snack_nuts"), TEXT("prop_hookah_copper")};
    }

    bool ObserveTableProps(const ADominoPlayerController& Controller)
    {
        const auto* State = Controller.GetPresentationState();
        if (!State) return false;
        for (int32 Seat = 0; Seat < 4; ++Seat)
        {
            auto Expected = FixtureTableProps(Seat);
            if (Seat == 2) Expected.Snack.Reset();
            if (!(State->PublicSeatTableProps[Seat] == Expected)) return false;
        }
        return true;
    }

    struct FNetworkFixture : TSharedFromThis<FNetworkFixture>
    {
        TWeakObjectPtr<UDominonlineSecureGameInstance> Game;
        FString Root;
        int32 Seat=0;
        double Deadline=0;
        double StartAt=0;
        bool bTravelStarted=false;
        bool bLobbyObserved=false;
        bool bReadyObserved=false;
        bool bValidateBranding=false;
        bool bLobbyTransitionReleased=false;
        bool bGameplayTransitionReleased=false;
        bool bValidateReturn=false,bForwardVerified=false,bReturnStarted=false;
        int32 InitialMapLoads=0;
        int32 LobbyCompletedTransitions=0;
        int32 LastPlayCount=INDEX_NONE,LastPassSerial=INDEX_NONE;
        bool bMaster5TurnsObserved=false;
        bool bVerifyTableProps=false;
        bool bNetworkSeen=false;
        int32 Master7Drops=0;
        int32 Master7LastPlayed=INDEX_NONE;
        FDominoMaster6Network Master6;
        // Opt-in coverage drives the real owning controller RPC from its own
        // replicated hand. It never writes authoritative board/score/hand state.
        bool ObserveMaster5Turns(ADominoPlayerController* PC)
        {
            const auto* Public=PC->GetWorld()->GetGameState<ADominoGameState>();
            const auto* Player=PC->GetPlayerState<ADominoPlayerState>();
            if(!Public || !Player)return false;
            if(!bMaster5TurnsObserved && Public->PlayedTileCount<4)
            {
                if(Public->CurrentPlayerIndex!=Player->SeatIndex || !Public->bHandActive)return false;
                if(LastPlayCount==Public->PlayedTileCount && LastPassSerial==Public->ConfirmedPassSerial)return false;
                LastPlayCount=Public->PlayedTileCount;LastPassSerial=Public->ConfirmedPassSerial;
                for(int32 I=0;I<Player->PrivateHand.Num();++I)
                {
                    const auto Tile=Player->PrivateHand[I];
                    if(Public->PlayedTileCount==0)
                    {
                        if(Tile.Left==Public->RequiredStartingDoublePip && Tile.Right==Tile.Left)
                        {PC->RequestPlayTileFromHUD(I,1);return false;}
                    }
                    else for(int32 Side=0;Side<2;++Side)
                    {
                        const int32 Open=Side==0?Public->LeftOpenPip:Public->RightOpenPip;
                        if(Tile.Left==Open || Tile.Right==Open)
                        {PC->RequestPlayTileFromHUD(I,Side);return false;}
                    }
                }
                if(Public->PlayedTileCount>0)PC->RequestPassFromHUD();
                return false;
            }
            if(!bMaster5TurnsObserved)
            {
            FString Board;
            for(const auto& Tile:Public->PublicPlayedTiles)
                Board+=FString::Printf(TEXT("%d:%d:%d:%d:%d:%d;"),Tile.LeftPip,Tile.RightPip,Tile.OrientedLeft,Tile.OrientedRight,Tile.PlacementSequence,Tile.PlacementSide);
            auto Result=MakeShared<FJsonObject>();
            Result->SetNumberField(TEXT("seat"),Player->SeatIndex);
            Result->SetNumberField(TEXT("played_count"),Public->PlayedTileCount);
            Result->SetNumberField(TEXT("current_turn"),Public->CurrentPlayerIndex);
            Result->SetStringField(TEXT("board"),Board);
            Result->SetNumberField(TEXT("own_hand_count"),Player->PrivateHand.Num());
            Result->SetNumberField(TEXT("team_a_score"),Public->TeamASetScore);
            Result->SetNumberField(TEXT("team_b_score"),Public->TeamBSetScore);
            Result->SetBoolField(TEXT("authority"),PC->HasAuthority());
            FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Result),*(Root/FString::Printf(TEXT("played%d.json"),Seat)));
            bMaster5TurnsObserved=true;
            }
            for(int32 I=0;I<4;++I)if(!IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("played%d.json"),I))))return false;
            return true;
        }
        bool Tick(float)
        {
            if(!Game.IsValid())return false;
            if(FPlatformTime::Seconds()>Deadline)
            {
                if(bValidateBranding)UE_LOG(LogTemp,Error,TEXT("DOMINO_BRAND_NETWORK_FIXTURE_TIMEOUT seat=%d lobby_released=%d gameplay_released=%d"),Seat,bLobbyTransitionReleased,bGameplayTransitionReleased);
                return false;
            }
            auto* World=Game->GetWorld();auto* PC=World?Cast<ADominoPlayerController>(World->GetFirstPlayerController()):nullptr;
            if(!PC) return true;
            if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"))&&bTravelStarted&&!bReturnStarted)
            {
                const auto* S=World->GetGameState<ADominoGameState>();const auto* P=PC->GetPlayerState<ADominoPlayerState>();
                auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("seat"),P?P->SeatIndex:INDEX_NONE);
                O->SetNumberField(TEXT("epoch"),Game->GetUdpEpoch());O->SetNumberField(TEXT("revision"),S?S->AuthoritativeRevision:0);
                O->SetBoolField(TEXT("ready"),PC->IsUdpSnapshotReady());O->SetBoolField(TEXT("recovering"),Game->IsUdpRecovering());
                O->SetBoolField(TEXT("table_props_verified"),ObserveTableProps(*PC));
                O->SetNumberField(TEXT("netmode"),int32(World->GetNetMode()));O->SetNumberField(TEXT("connected"),S?S->LobbyPlayerCount:0);
                O->SetNumberField(TEXT("turn"),S?S->CurrentPlayerIndex:INDEX_NONE);O->SetNumberField(TEXT("played"),S?S->PlayedTileCount:0);
                O->SetNumberField(TEXT("hand_serial"),S?S->LastHandResult.Serial:0);O->SetNumberField(TEXT("phase"),S?int32(S->GameplayPhase):0);
                O->SetStringField(TEXT("connection"),PC->UdpConnectionId);O->SetNumberField(TEXT("drops"),Master7Drops);
                O->SetStringField(TEXT("status"),Game->GetUdpStatus());O->SetStringField(TEXT("error"),Game->GetUdpError());
                O->SetBoolField(TEXT("menu"),PC->IsShowingMainMenu());O->SetBoolField(TEXT("room_metadata"),Game->IsPlayerHostedRoom());
                const auto* RecoveryBrand=Game->GetSubsystem<UDominoBrandTransitionSubsystem>();
                O->SetBoolField(TEXT("overlay"),RecoveryBrand&&RecoveryBrand->IsActive());
                O->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
                O->SetStringField(TEXT("match"),S?S->AuthoritativeMatchId:FString());
                O->SetStringField(TEXT("digest"),P?P->OwnerRevision.Digest:FString());
                O->SetNumberField(TEXT("team_a_score"),S?S->TeamASetScore:0);O->SetNumberField(TEXT("team_b_score"),S?S->TeamBSetScore:0);
                O->SetNumberField(TEXT("team_a_wins"),S?S->TeamAMatchWins:0);O->SetNumberField(TEXT("team_b_wins"),S?S->TeamBMatchWins:0);
                O->SetBoolField(TEXT("match_complete"),S&&S->bMatchComplete);
                int32 OtherPrivate=0;if(S&&!PC->HasAuthority())for(const auto& Other:S->PlayerArray)if(const auto* PS=Cast<ADominoPlayerState>(Other);PS&&PS!=P)OtherPrivate+=PS->PrivateHand.Num();
                O->SetNumberField(TEXT("other_private_tiles"),OtherPrivate);
                FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*(Root/FString::Printf(TEXT("reconnect-state%d.json"),Seat)));
                const FString Trigger=Root/FString::Printf(TEXT("drop%d-cycle%d"),Seat,Master7Drops+1);
                FString Scenario;FFileHelper::LoadFileToString(Scenario,*Trigger);Scenario.TrimStartAndEndInline();
                const bool AtScenario=S&&((Scenario==TEXT("BeforeFirstMove")&&S->PlayedTileCount==0&&S->bHandActive)||
                    (Scenario==TEXT("OwnTurn")&&S->CurrentPlayerIndex==Seat&&S->bHandActive)||
                    (Scenario==TEXT("OtherTurn")&&S->CurrentPlayerIndex!=Seat&&S->bHandActive)||
                    (Scenario==TEXT("AfterTilePlacement")&&S->PlayedTileCount>0&&S->PlayedTileCount!=Master7LastPlayed&&S->bHandActive)||
                    (Scenario==TEXT("HandCompletion")&&S->GameplayPhase==EDominoGameplayPhase::ResolvingHand)||
                    (Scenario==TEXT("AfterMatchCompletion")&&S->bMatchComplete));
                Master7LastPlayed=S?S->PlayedTileCount:INDEX_NONE;
                if(Seat!=0&&PC->IsUdpSnapshotReady()&&AtScenario)
                {
                    ++Master7Drops;
                    FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*(Root/FString::Printf(TEXT("interrupted-seat%d-cycle%d.json"),Seat,Master7Drops)));
                    // The engine closes this real client's UDP transport and browses
                    // to its disconnected shell. No seat/hand/server mutation here.
                    GEngine->BroadcastNetworkFailure(World,World->GetNetDriver(),ENetworkFailure::ConnectionLost,TEXT("MASTER7 local transport interruption"));
                    return true;
                }
                if(Game->IsUdpRecovering()||World->GetNetMode()==NM_Standalone)return true;
            }
            auto* Brand=bValidateBranding?Game->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr;
            const bool FailureFixture=FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Failure"));
            if(FailureFixture && bTravelStarted)
            {
                bNetworkSeen|=World->GetNetMode()!=NM_Standalone;
                const auto* State=World->GetGameState<ADominoGameState>();
                auto Observed=MakeShared<FJsonObject>();
                Observed->SetBoolField(TEXT("menu"),PC->IsShowingMainMenu());Observed->SetBoolField(TEXT("room_metadata"),Game->IsPlayerHostedRoom());
                Observed->SetBoolField(TEXT("recovering"),Game->IsUdpRecovering());Observed->SetNumberField(TEXT("remaining"),Game->GetUdpRecoveryRemaining());
                Observed->SetNumberField(TEXT("attempts"),Game->GetUdpReconnectAttempts());Observed->SetNumberField(TEXT("epoch"),Game->GetUdpEpoch());
                Observed->SetStringField(TEXT("transport_error"),Game->GetUdpError());Observed->SetStringField(TEXT("transport_status"),Game->GetUdpStatus());
                Observed->SetBoolField(TEXT("overlay"),Brand&&Brand->IsActive());Observed->SetNumberField(TEXT("net_mode"),static_cast<int32>(World->GetNetMode()));
                Observed->SetNumberField(TEXT("connected"),State?State->LobbyPlayerCount:0);Observed->SetNumberField(TEXT("turn"),State?State->CurrentPlayerIndex:INDEX_NONE);
                Observed->SetBoolField(TEXT("hand_active"),State&&State->bHandActive);
                Observed->SetNumberField(TEXT("played"),State?State->PlayedTileCount:0);
                Observed->SetNumberField(TEXT("pass_serial"),State?State->ConfirmedPassSerial:0);
                TArray<TSharedPtr<FJsonValue>> Connections,Bots;
                if(State){for(bool V:State->PublicSeatConnected)Connections.Add(MakeShared<FJsonValueBoolean>(V));for(bool V:State->PublicSeatBotControlled)Bots.Add(MakeShared<FJsonValueBoolean>(V));}
                Observed->SetArrayField(TEXT("connections"),Connections);Observed->SetArrayField(TEXT("bots"),Bots);
                FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Observed),*(Root/FString::Printf(TEXT("failure-state%d.json"),Seat)));
                if(bNetworkSeen && World->GetNetMode()==NM_Standalone && PC->IsShowingMainMenu() && !Game->IsPlayerHostedRoom() && (!Brand || !Brand->IsActive()))
                {FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Observed),*(Root/FString::Printf(TEXT("recovered%d.json"),Seat)));return false;}
                if(!bReturnStarted && IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("leave-%d"),Seat))))
                {PC->ReturnToMainMenu();bReturnStarted=true;return true;}
            }
            if(bValidateReturn && bForwardVerified)
            {
                if(!bReturnStarted)
                {
                    // Freeze the four forward snapshots before clients leave;
                    // the host returns only after all three clients recovered.
                    for(int32 I=0;I<4;++I)
                    {
                        FString Json;
                        if(!FFileHelper::LoadFileToString(Json,*(Root/FString::Printf(TEXT("seat%d.json"),I))))return true;
                        auto Peer=DominonlineTournamentProtocol::Object(Json);
                        if(!Peer || !Peer->GetBoolField(TEXT("gameplay_transition_released")))return true;
                    }
                    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Network")) && !Master6.Tick(PC,Root,Seat))return true;
                    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster5Network")) && !ObserveMaster5Turns(PC))return true;
                    if(Seat==0)for(int32 I=1;I<4;++I)if(!IFileManager::Get().FileExists(*(Root/FString::Printf(TEXT("return%d.json"),I))))return true;
                    // Exercise the generic remote-client departure as well as
                    // the player-hosted metadata route, only in this local fixture.
                    if(Seat==3 && FParse::Param(FCommandLine::Get(),TEXT("DominoMaster5Network")))Game->ClearPlayerHostedRoom();
                    PC->ReturnToMainMenu();bReturnStarted=true;return true;
                }
                if(World->GetNetMode()!=NM_Standalone || !PC->IsShowingMainMenu() || !Brand || Brand->IsActive())return true;
                auto Returned=MakeShared<FJsonObject>();
                Returned->SetNumberField(TEXT("seat"),Seat);
                Returned->SetBoolField(TEXT("main_menu_ready"),true);
                Returned->SetBoolField(TEXT("transition_active"),false);
                Returned->SetBoolField(TEXT("room_metadata_cleared"),!Game->IsPlayerHostedRoom());
                Returned->SetNumberField(TEXT("map_load_count"),Brand->MapLoadCountForTest);
                Returned->SetNumberField(TEXT("completed_transition_count"),Brand->CompletedCountForTest);
                FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Returned),*(Root/FString::Printf(TEXT("return%d.json"),Seat)));
                UE_LOG(LogTemp,Display,TEXT("DOMINO_BRAND_RETURN_FIXTURE_SUCCESS seat=%d main_menu_ready=1 input_overlay_released=1"),Seat);
                return false;
            }
            if(!bTravelStarted)
            {
                if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Network")))
                {
                    if(!PC->IsShowingMainMenu())return true;
                    IFileManager::Get().MakeDirectory(*Root,true);
                    FFileHelper::SaveStringToFile(TEXT("{\"main_menu\":true}"),*(Root/FString::Printf(TEXT("started%d.json"),Seat)));
                }
                const FString GrantPath=Root/TEXT("grant.json");
                if(Seat==0)
                {
                    if(Brand)InitialMapLoads=Brand->MapLoadCountForTest;
                    if(!Game->CreatePlayerHostedRoom(TEXT("127.0.0.1"),19877)) return false;
                    Game->SetPlayerHostedRoomMetadata(TEXT("Local encrypted fixture"),TEXT("ABC234"));
                    auto Grant=MakeShared<FJsonObject>();Grant->SetStringField(TEXT("reference"),Game->GetPlayerHostedEncryptionReference());
                    Grant->SetStringField(TEXT("key"),Game->GetPlayerHostedEncryptionKeyHex());
                    Grant->SetStringField(TEXT("expires"),(FDateTime::UtcNow()+FTimespan::FromMinutes(10)).ToIso8601());
                    IFileManager::Get().MakeDirectory(*Root,true);
                    FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Grant),*GrantPath);
                    UGameplayStatics::OpenLevel(PC,TEXT("/Game/Maps/CafeGameplay_V2"),true,TEXT("listen?Port=19877?MaxPlayers=4"));
                }
                else
                {
                    FString Json;if(!FFileHelper::LoadFileToString(Json,*GrantPath))return true;
                    auto Grant=DominonlineTournamentProtocol::Object(Json);if(!Grant)return true;
                    FDateTime Expiry;FDateTime::ParseIso8601(*Grant->GetStringField(TEXT("expires")),Expiry);
                    FString Url,Error;
                    if(!Game->PreparePlayerHostedRoomJoin(TEXT("127.0.0.1"),19877,Grant->GetStringField(TEXT("reference")),Grant->GetStringField(TEXT("key")),Expiry,Url,Error))return false;
                    Game->SetPlayerHostedRoomMetadata(TEXT("Local encrypted fixture"),TEXT("ABC234"));
                    if(Brand)InitialMapLoads=Brand->MapLoadCountForTest;
                    PC->ClientTravel(Url,TRAVEL_Absolute);
                }
                bTravelStarted=true;return true;
            }
            const auto* Public=World->GetGameState<ADominoGameState>();auto* Player=PC->GetPlayerState<ADominoPlayerState>();
            if(!Public || !Player || !Public->bSeatSelectionLobby || World->GetNetMode()==NM_Standalone)return true;
            if(Public->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers)
            {
                bLobbyObserved=true;
                if(Player->SeatIndex!=Seat){PC->ServerRequestLobbySeat(Seat);return true;}
                if (bVerifyTableProps && Player->bSeatConnected)
                {
                    auto Loadout = FixtureTableProps(Seat);
                    if (Seat == 2) Loadout.Snack = TEXT("drink_cola");
                    Player->SubmitLocalTableProps(Loadout);
                }
                if(!Player->bLobbyReady){PC->ServerSetLobbyReady(true);return true;}
                bReadyObserved=true;
                if(Brand && !Brand->IsActive() && Brand->MapLoadCountForTest>InitialMapLoads && Brand->CompletedCountForTest>0)
                {
                    bLobbyTransitionReleased=true;
                    LobbyCompletedTransitions=Brand->CompletedCountForTest;
                }
                if(Seat==0 && Public->bCanStartMatch && Public->LobbyPlayerCount==4 &&
                    (!FailureFixture || IFileManager::Get().FileExists(*(Root/TEXT("start-match")))))
                {
                    if(StartAt==0)StartAt=FPlatformTime::Seconds()+3;
                    if(FPlatformTime::Seconds()>=StartAt && (!bValidateBranding || bLobbyTransitionReleased))PC->ServerRequestStartMatch(3);
                }
            }
            if(Brand && bLobbyTransitionReleased && Public->bHandActive && !Brand->IsActive() && Brand->CompletedCountForTest>LobbyCompletedTransitions)
                bGameplayTransitionReleased=true;
            auto Result=MakeShared<FJsonObject>();
            Result->SetNumberField(TEXT("seat"),Player->SeatIndex);Result->SetNumberField(TEXT("team"),Player->DominoTeamIndex);
            Result->SetNumberField(TEXT("connected"),Public->LobbyPlayerCount);Result->SetNumberField(TEXT("phase"),static_cast<int32>(Public->GameplayPhase));
            Result->SetBoolField(TEXT("lobby_observed"),bLobbyObserved);Result->SetBoolField(TEXT("ready_observed"),bReadyObserved);
            Result->SetNumberField(TEXT("private_hand_count"),Player->PrivateHand.Num());Result->SetNumberField(TEXT("current_turn"),Public->CurrentPlayerIndex);
            const bool bTablePropsVerified = bVerifyTableProps && ObserveTableProps(*PC);
            Result->SetBoolField(TEXT("table_props_verified"),bTablePropsVerified);
            if(bValidateBranding)
            {
                Result->SetBoolField(TEXT("transition_active"),Brand && Brand->IsActive());
                Result->SetNumberField(TEXT("map_load_count"),Brand?Brand->MapLoadCountForTest:0);
                Result->SetNumberField(TEXT("completed_transition_count"),Brand?Brand->CompletedCountForTest:0);
                Result->SetBoolField(TEXT("lobby_transition_released"),bLobbyTransitionReleased);
                Result->SetBoolField(TEXT("gameplay_transition_released"),bGameplayTransitionReleased);
            }
            TArray<TSharedPtr<FJsonValue>> Names,Ready,Occupied,Teams;
            for(int32 I=0;I<4;++I)
            {
                Names.Add(MakeShared<FJsonValueString>(Public->LobbySeatNames.IsValidIndex(I)?Public->LobbySeatNames[I]:FString()));
                Ready.Add(MakeShared<FJsonValueBoolean>(Public->LobbySeatReady.IsValidIndex(I)&&Public->LobbySeatReady[I]));
                Occupied.Add(MakeShared<FJsonValueBoolean>(Public->PublicSeatOccupied.IsValidIndex(I)&&Public->PublicSeatOccupied[I]));
                Teams.Add(MakeShared<FJsonValueNumber>(I%2));
            }
            Result->SetArrayField(TEXT("seat_names"),Names);Result->SetArrayField(TEXT("ready"),Ready);Result->SetArrayField(TEXT("occupied"),Occupied);Result->SetArrayField(TEXT("teams"),Teams);
            FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Result),*(Root/(FString::Printf(TEXT("seat%d.json"),Seat))));
            if(Public->bHandActive && Public->LobbyPlayerCount==4 && Player->PrivateHand.Num()==7 &&
                (!bVerifyTableProps || bTablePropsVerified) &&
                (!bValidateBranding || (bLobbyTransitionReleased && bGameplayTransitionReleased)))
            {
                UE_LOG(LogTemp,Display,TEXT("DOMINO_NETWORK_FIXTURE_SUCCESS seat=%d connected=4 private_hand=7"),Seat);
                if(bValidateBranding)UE_LOG(LogTemp,Display,TEXT("DOMINO_BRAND_NETWORK_FIXTURE_SUCCESS seat=%d map_loads=%d completed_transitions=%d input_overlay_released=1"),Seat,Brand->MapLoadCountForTest,Brand->CompletedCountForTest);
                if(FailureFixture)return true;
                if(bValidateReturn){bForwardVerified=true;return true;}
                return false;
            }
            return true;
        }
    };
    FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Domino.TestEncryptedRoom"),TEXT("Opt-in local four-process fixture; requires -DominoNetworkFixture."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* World)
        {
            if(!FParse::Param(FCommandLine::Get(),TEXT("DominoNetworkFixture")) || Args.Num()!=1 || !World || !World->IsGameWorld())return;
            const int32 Seat=FCString::Atoi(*Args[0]);if(Seat<0||Seat>3)return;
            auto* Secure=Cast<UDominonlineSecureGameInstance>(World->GetGameInstance());if(!Secure)return;
            auto Fixture=MakeShared<FNetworkFixture>();Fixture->Game=Secure;Fixture->Seat=Seat;
            Fixture->bVerifyTableProps=FParse::Param(FCommandLine::Get(),TEXT("DominoMaster5Network")) ||
                FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7Network"));
            Fixture->bValidateBranding=FParse::Param(FCommandLine::Get(),TEXT("DominoBrandNetworkValidation"));
            Fixture->bValidateReturn=Fixture->bValidateBranding && FParse::Param(FCommandLine::Get(),TEXT("DominoBrandReturnValidation"));
            Fixture->Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("UsabilityValidation/Network"));
            FString SharedRoot;
            if(FParse::Value(FCommandLine::Get(),TEXT("DominoNetworkRoot="),SharedRoot))Fixture->Root=SharedRoot;
            const bool FullMatch=FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Network"));
            Fixture->Deadline=FPlatformTime::Seconds()+(FullMatch?900:150);
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Fixture](float Delta){return Fixture->Tick(Delta);}),FullMatch?.1f:.5f);
        }));
}
#endif
