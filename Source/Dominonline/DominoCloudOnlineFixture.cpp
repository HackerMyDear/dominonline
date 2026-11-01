// Local-only four-native-client acceptance driver. No shipping entry point or external account access.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoPlayerController.h"
#include "DominoBranding.h"
#include "DominoTransportSubsystem.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoMainMenuWidget.h"
#include "Components/EditableTextBox.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "ImageUtils.h"
#include "DominoPlayerState.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineTournamentTypes.h"
#include "Domino3DPrototype.h"
#include "DominoCafeEnvironmentV2.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

namespace CloudOnlineFixture
{
struct FStore final:IDominonlineSessionStore
{bool Load(FString&)override{return false;}bool Save(const FString&)override{return true;}bool Clear()override{return true;}};
struct FAuth final:IDominonlineAccountTransport
{
    bool bLocalReceiptRead=false;
    TArray<FDominonlineHttpCompletion> Queue;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString&,const FString& Token,const FString&,FDominonlineHttpCompletion C)override
    {
        if(bLocalReceiptRead&&(Kind==EDominonlineAccountRequest::Profile||Kind==EDominonlineAccountRequest::Role||Kind==EDominonlineAccountRequest::Progression))
        {
            auto R=FHttpModule::Get().CreateRequest();
            const FString Endpoint=Kind==EDominonlineAccountRequest::Profile?TEXT("profile"):Kind==EDominonlineAccountRequest::Role?TEXT("role"):TEXT("progression");
            R->SetURL(TEXT("http://127.0.0.1:18787/account/")+Endpoint);R->SetVerb(TEXT("GET"));R->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Token);R->SetTimeout(5);
            R->OnProcessRequestComplete().BindLambda([C=MoveTemp(C)](FHttpRequestPtr,FHttpResponsePtr Response,bool Ok){C({Ok,Response?Response->GetResponseCode():0,Response?Response->GetContentAsString():FString()});});
            R->ProcessRequest();return R;
        }
        Queue.Add(MoveTemp(C));return nullptr;
    }
    bool Reply(const FString& Json){if(Queue.IsEmpty())return false;auto C=MoveTemp(Queue[0]);Queue.RemoveAt(0);C({true,200,Json});return true;}
};
struct FFixture
{
    TWeakObjectPtr<UGameInstance> Game;FString Root,Match;int32 Seat=0,Phase=0,Drops=0,Choice=0;
    int64 LastVersion=-1,ActionVersion=-1;double Deadline=FPlatformTime::Seconds()+900,NextAction=0,CompletedAt=0;
    bool CapturedLobby=false,CapturedLobbyFull=false,CapturedPlaying=false,CapturedResult=false;
    TSharedPtr<FAuth> Auth;bool ProfileRequested=false,ProfileVerified=false;
    FString LastDiagnostic;int32 LastSubmittedHandCount=-1;
    FString Path(const FString& Name)const{return Root/(FString::Printf(TEXT("client%d-"),Seat)+Name);}
    void Save(const FString& Name,const TSharedRef<FJsonObject>& O)
    {
        const FString Temp=Path(Name+TEXT(".tmp"));
        if(FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*Temp))IFileManager::Get().Move(*Path(Name),*Temp,true,true);
    }
    void RecordSubmission(UDominoTransportSubsystem* T,const FString& Kind)
    {
        if(T->GetPendingOnlineMoveId().IsEmpty())return;
        auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("type"),Kind);O->SetStringField(TEXT("moveId"),T->GetPendingOnlineMoveId());
        O->SetNumberField(TEXT("revision"),T->GetRemoteMatchView().StateVersion);
        FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O)+TEXT("\n"),*Path(TEXT("submissions.jsonl")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    }
    bool Fail(const FString& Code)
    {auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("status"),TEXT("FAIL"));O->SetStringField(TEXT("error"),Code);Save(TEXT("summary.json"),O);UE_LOG(LogTemp,Error,TEXT("MASTER8_CLIENT_FAILURE seat=%d code=%s"),Seat,*Code);return false;}
    void RecordDrop(UDominoTransportSubsystem* T,const FDominoRemoteMatchView& V,const FString& Scenario)
    {
        auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("cycle"),Drops);O->SetNumberField(TEXT("revision"),V.StateVersion);
        O->SetStringField(TEXT("scenario"),Scenario);O->SetStringField(TEXT("matchId"),V.MatchId);O->SetNumberField(TEXT("seat"),V.LocalSeat);
        O->SetNumberField(TEXT("turn"),V.Turn);O->SetNumberField(TEXT("round"),V.Round);O->SetStringField(TEXT("matchStatus"),V.Status);
        O->SetNumberField(TEXT("boardCount"),V.Board.Num());O->SetNumberField(TEXT("ownHandCount"),V.PrivateHand.Num());
        O->SetBoolField(TEXT("inputBlocked"),!T->CanSubmitOnlineAction());
        TArray<TSharedPtr<FJsonValue>> Wins;for(int32 W:V.MatchWins)Wins.Add(MakeShared<FJsonValueNumber>(W));O->SetArrayField(TEXT("wins"),Wins);
        Save(FString::Printf(TEXT("drop%d.json"),Drops),O);
    }
    void Capture(const FString& Name)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("NullRHI")))return;
        auto* PC=Game.IsValid()?Cast<ADominoPlayerController>(Game->GetFirstLocalPlayerController()):nullptr;
        UUserWidget* Surface=PC?(PC->GetMainMenuWidget()?static_cast<UUserWidget*>(PC->GetMainMenuWidget()):PC->GetPrototypeHUDWidget()):nullptr;
        if(!Surface||!Surface->GetCachedWidget().IsValid())return;
        const auto Window=FSlateApplication::Get().FindWidgetWindow(Surface->GetCachedWidget().ToSharedRef());
        if(!Window)return;
        TArray<FColor> Pixels;FIntVector Size;
        if(FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(),Pixels,Size)&&Size.X>0&&Size.Y>0)
        {
            TArray64<uint8> Png;FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Png);
            FFileHelper::SaveArrayToFile(Png,*Path(Name+TEXT(".png")));
        }
    }
    void Observe(ADominoPlayerController* PC,UDominoTransportSubsystem* T)
    {
        const auto& V=T->GetRemoteMatchView();if(!V.bValid||!V.bPrivateHandSynchronized)return;
        const FString Diagnostic=FString::Printf(TEXT("%lld:%d:%d:%d:%d"),V.StateVersion,int32(T->GetTransportState()),int32(T->GetRemoteActionLifecycle()),T->CanSubmitOnlineAction(),T->GetPendingRequestCount());
        if(Diagnostic==LastDiagnostic)return;LastDiagnostic=Diagnostic;
        LastVersion=V.StateVersion;
        auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());O->SetNumberField(TEXT("seat"),V.LocalSeat);
        O->SetNumberField(TEXT("revision"),V.StateVersion);O->SetStringField(TEXT("matchId"),V.MatchId);O->SetStringField(TEXT("status"),V.Status);
        O->SetNumberField(TEXT("turn"),V.Turn);O->SetNumberField(TEXT("round"),V.Round);O->SetNumberField(TEXT("winner"),V.Winner);
        O->SetNumberField(TEXT("transportState"),int32(T->GetTransportState()));O->SetNumberField(TEXT("actionState"),int32(T->GetRemoteActionLifecycle()));
        O->SetNumberField(TEXT("pending"),T->GetPendingRequestCount());O->SetBoolField(TEXT("canSubmit"),T->CanSubmitOnlineAction());O->SetStringField(TEXT("lastError"),T->GetLastNetworkErrorCode());
        TArray<TSharedPtr<FJsonValue>> Hand,Board,Counts,Scores,Wins;
        for(int32 Id:V.PrivateHand)Hand.Add(MakeShared<FJsonValueNumber>(Id));
        for(const auto& B:V.Board){auto E=MakeShared<FJsonObject>();E->SetNumberField(TEXT("id"),B.Id);E->SetNumberField(TEXT("left"),B.Left);E->SetNumberField(TEXT("right"),B.Right);E->SetNumberField(TEXT("sequence"),B.Sequence);E->SetNumberField(TEXT("side"),B.Side);Board.Add(MakeShared<FJsonValueObject>(E));}
        for(const auto& S:V.Seats)Counts.Add(MakeShared<FJsonValueNumber>(S.HandCount));
        for(int32 N:V.SetScores)Scores.Add(MakeShared<FJsonValueNumber>(N));for(int32 N:V.MatchWins)Wins.Add(MakeShared<FJsonValueNumber>(N));
        O->SetArrayField(TEXT("ownHand"),Hand);O->SetArrayField(TEXT("board"),Board);O->SetArrayField(TEXT("counts"),Counts);O->SetArrayField(TEXT("scores"),Scores);O->SetArrayField(TEXT("wins"),Wins);
        const auto* P=PC->GetPresentationPlayer();const auto* S=PC->GetPresentationState();
        O->SetBoolField(TEXT("presentationAgrees"),P&&S&&P->PrivateHand.Num()==V.PrivateHand.Num()&&S->PublicPlayedTiles.Num()==V.Board.Num()&&S->AuthoritativeRevision==V.StateVersion);
        O->SetBoolField(TEXT("udpIdle"),!PC->GetWorld()->GetNetDriver()&&PC->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles.IsEmpty()&&!PC->GetWorld()->GetGameState<ADominoGameState>()->bHandActive);
        int32 Tiles=0,Cafes=0;for(TActorIterator<ADominoTileActor> It(PC->GetWorld());It;++It)++Tiles;for(TActorIterator<ADominoCafeEnvironmentV2> It(PC->GetWorld());It;++It)++Cafes;
        O->SetNumberField(TEXT("tileActors"),Tiles);O->SetNumberField(TEXT("cafeActors"),Cafes);
        const FString Line=DominonlineTournamentProtocol::Write(O)+TEXT("\n");FFileHelper::SaveStringToFile(Line,*Path(TEXT("states.jsonl")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
        Save(TEXT("latest.json"),O);
    }
    bool Tick()
    {
        if(!Game.IsValid())return false;
        if(FPlatformTime::Seconds()>Deadline)return Fail(TEXT("deadline"));
        auto* PC=Cast<ADominoPlayerController>(Game->GetFirstLocalPlayerController());if(!PC)return true;
        auto* A=Game->GetSubsystem<UDominonlineAccountSubsystem>();auto* T=Game->GetSubsystem<UDominoTransportSubsystem>();
        if(Phase==0)
        {
            FFileHelper::SaveStringToFile(TEXT("account_setup"),*Path(TEXT("checkpoint.txt")));
            if(A->HasSession())return Fail(TEXT("real_account_must_not_be_restored"));
            const FString Token=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_MASTER8_TOKEN"));if(Token.IsEmpty())return Fail(TEXT("missing_fixture_token"));
            const FString User=FString::Printf(TEXT("00000000-0000-4000-8000-%012d"),Seat+1);
            auto H=MakeShared<FAuth>();Auth=H;A->InstallTestServices(H,MakeShared<FStore>());A->Login(TEXT("master8@example.invalid"),TEXT("local-fixture-password"));
            if(H->Queue.IsEmpty())return Fail(TEXT("fixture_login_not_queued"));
            H->Reply(FString::Printf(TEXT("{\"access_token\":\"%s\",\"refresh_token\":\"fixture-refresh\",\"expires_in\":3600,\"token_type\":\"bearer\",\"user\":{\"id\":\"%s\"}}"),*Token,*User));
            FFileHelper::SaveStringToFile(TEXT("session_replied"),*Path(TEXT("checkpoint.txt")));if(H->Queue.IsEmpty())return Fail(TEXT("fixture_profile_not_queued"));
            H->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"QA%d\",\"display_name\":\"Oyunçu %d\",\"level\":1,\"xp\":0,\"coins\":0}]"),*User,Seat,Seat+1));
            FFileHelper::SaveStringToFile(TEXT("profile_replied"),*Path(TEXT("checkpoint.txt")));if(H->Queue.IsEmpty())return Fail(TEXT("fixture_role_not_queued"));
            H->Reply(TEXT("\"player\""));if(H->Queue.IsEmpty())return Fail(TEXT("fixture_progression_not_queued"));H->Reply(TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
            FFileHelper::SaveStringToFile(TEXT("account_ready"),*Path(TEXT("checkpoint.txt")));
            if(!A->IsReady())return Fail(TEXT("fixture_account_not_ready"));Phase=1;
            const FString AckPath=Path(TEXT("acks.jsonl"));
            T->OnProtocolMessageReceived.AddLambda([AckPath](const TSharedPtr<FJsonObject>& Frame)
            {
                FString Type;if(!Frame||!Frame->TryGetStringField(TEXT("type"),Type)||Type!=TEXT("ack"))return;
                FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Frame.ToSharedRef())+TEXT("\n"),*AckPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
            });
        }
        if(Phase==1)
        {
            if(Seat>0&&!FFileHelper::LoadFileToString(Match,*(Root/TEXT("match.txt"))))return true;
            auto* Menu=PC->GetMainMenuWidget();if(!Menu)return Fail(TEXT("missing_premium_menu"));
            auto* Online=Cast<UButton>(Menu->GetWidgetFromName(TEXT("PlayOnlineMode")));
            auto* Input=Cast<UEditableTextBox>(Menu->GetWidgetFromName(TEXT("OnlineMatchCode")));
            if(!Online||!Input)return Fail(TEXT("missing_online_controls"));
            Online->OnClicked.Broadcast();Input->SetText(FText::FromString(Match));
            if(Menu->GetLastPanelName()!=TEXT("ONLAYN OYUN"))return Fail(TEXT("online_panel_navigation"));
            Phase=10;NextAction=FPlatformTime::Seconds()+.6;return true;
        }
        if(Phase==10)
        {
            if(FPlatformTime::Seconds()<NextAction)return true;
            auto* Menu=PC->GetMainMenuWidget();if(!Menu)return Fail(TEXT("online_menu_disappeared"));
            Capture(TEXT("online-panel"));
            auto* Button=Cast<UButton>(Menu->GetWidgetFromName(Seat==0?TEXT("OnlineCreate"):TEXT("OnlineJoin")));
            if(!Button||!Button->GetIsEnabled())return Fail(TEXT("online_button_not_ready"));
            Button->OnClicked.Broadcast();
            if(T->GetTransportMode()!=EDominoTransportMode::CloudflareWebSocket)return Fail(TEXT("menu_create_join_failed"));
            auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("status"),TEXT("PASS"));O->SetStringField(TEXT("route"),Seat==0?TEXT("premium menu → online → create"):TEXT("premium menu → online → join"));Save(TEXT("menu-entry.json"),O);
            Phase=2;return true;
        }
        const auto& V=T->GetRemoteMatchView();Observe(PC,T);
        if(Phase==9)
        {
            if(!PC->IsShowingMainMenu())return true;
            const auto* Brand=Game->GetSubsystem<UDominoBrandTransitionSubsystem>();
            if((Brand&&Brand->IsActive())||!PC->GetMainMenuWidget()->IsMenuSurfaceVisibleForTest())return true;
            if(T->GetRemoteMatchView().bValid||T->GetPendingRequestCount()!=0||T->GetTransportMode()!=EDominoTransportMode::Udp)return Fail(TEXT("menu_cleanup"));
            Capture(TEXT("menu"));auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("status"),TEXT("PASS"));O->SetBoolField(TEXT("cleanMenu"),true);O->SetBoolField(TEXT("overlayReleased"),true);O->SetBoolField(TEXT("menuSurfaceVisible"),true);Save(TEXT("summary.json"),O);return false;
        }
        if(T->GetTransportState()==EDominoTransportState::ConnectionFailed||T->GetTransportState()==EDominoTransportState::AuthenticationExpired)return Fail(TEXT("terminal_transport"));
        if(!V.bValid)return true;
        if(Seat==0&&Match.IsEmpty()){Match=V.MatchId;FFileHelper::SaveStringToFile(Match,*(Root/TEXT("match.txt")));}
        if(!CapturedLobby && V.Status==TEXT("waiting")&&!PC->IsShowingMainMenu()){CapturedLobby=true;Capture(TEXT("lobby"));}
        if(V.Status==TEXT("completed"))
        {
            if(Seat==2&&Drops==6)
            {++Drops;T->ReconnectOnline();RecordDrop(T,V,TEXT("AfterMatchCompletion"));return true;}
            if(Seat==2&&!T->CanSubmitOnlineAction())return true;
            if(CompletedAt==0)
            {
                CompletedAt=FPlatformTime::Seconds();CapturedResult=true;Capture(TEXT("result"));
                auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("status"),TEXT("PASS"));O->SetStringField(TEXT("matchId"),V.MatchId);O->SetNumberField(TEXT("winner"),V.Winner);O->SetNumberField(TEXT("rounds"),V.Round);O->SetNumberField(TEXT("reconnects"),Drops);O->SetNumberField(TEXT("revision"),V.StateVersion);Save(TEXT("result.json"),O);
            }
            if(FPaths::FileExists(Root/TEXT("reward-ready"))&&!ProfileRequested)
            {ProfileRequested=true;Auth->bLocalReceiptRead=true;A->FetchOwnProfile();return true;}
            if(ProfileRequested&&!ProfileVerified&&A->IsReady())
            {
                const int64 Expected=Seat%2==V.Winner?15:10;
                if(A->GetProfile().XP!=Expected||A->GetProfile().Coins!=0)return Fail(TEXT("local_trusted_profile_projection"));
                ProfileVerified=true;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("status"),TEXT("PASS"));O->SetNumberField(TEXT("xp"),A->GetProfile().XP);O->SetNumberField(TEXT("coins"),A->GetProfile().Coins);
                O->SetStringField(TEXT("scope"),TEXT("isolated local receipt profile; provider integration BLOCKED"));Save(TEXT("reward.json"),O);
            }
            if(!FPaths::FileExists(Root/TEXT("return-menu"))||FPlatformTime::Seconds()-CompletedAt<3)return true;
            PC->ReturnToMainMenu();Phase=9;return true;
        }
        if(!T->CanSubmitOnlineAction())return true;
        // Each client controls only its own identity. Node has no gameplay action path.
        if(V.LocalSeat!=Seat){PC->ServerRequestLobbySeat(Seat);NextAction=FPlatformTime::Seconds()+.4;return true;}
        if(V.Status==TEXT("waiting")||V.Status==TEXT("lobby_ready"))
        {
            if(FPlatformTime::Seconds()<NextAction)return true;
            if(!V.Seats[Seat].bReady)PC->ServerSetLobbyReady(true);
            else if(Seat==0&&V.Status==TEXT("lobby_ready"))
            {
                if(!CapturedLobbyFull){CapturedLobbyFull=true;NextAction=FPlatformTime::Seconds()+.6;return true;}
                Capture(TEXT("lobby-ready"));PC->RequestStartMatchFromHUD(3);
            }
            NextAction=FPlatformTime::Seconds()+.4;return true;
        }
        // Real WebSocket closure at distinct live-match stages. Input remains fenced until a fresh snapshot.
        const bool Drop=Seat==2&&((Drops==0&&V.Status==TEXT("playing")&&V.Board.IsEmpty())||
            (Drops==1&&V.Status==TEXT("playing")&&V.Turn==Seat&&!V.Board.IsEmpty())||
            (Drops==2&&V.Status==TEXT("playing")&&V.Turn!=Seat&&V.Board.Num()>3)||
            (Drops==3&&V.Status==TEXT("playing")&&V.Turn!=Seat&&LastSubmittedHandCount>0&&V.PrivateHand.Num()==LastSubmittedHandCount-1)||
            (Drops==4&&V.Status==TEXT("round_completed"))||
            // A 101-to-zero set awards two wins: target-2 can already be the final set.
            (Drops==5&&V.Status==TEXT("playing")&&V.MatchWins.Num()==2&&FMath::Max(V.MatchWins[0],V.MatchWins[1])>=V.Target-2));
        if(Drop)
        {
            ++Drops;T->ReconnectOnline();
            const TCHAR* Scenarios[]={TEXT("BeforeFirstMove"),TEXT("OwnTurn"),TEXT("OtherTurn"),TEXT("AfterOwnPlacement"),TEXT("HandCompletion"),TEXT("PotentialFinalSet")};
            RecordDrop(T,V,Scenarios[Drops-1]);return true;
        }
        // Recovery observations must not wait behind the synthetic input cadence:
        // the other three native clients can finish their turns within that delay.
        if(FPlatformTime::Seconds()<NextAction)return true;
        auto* HUD=PC->GetPrototypeHUDWidget();if(!HUD)return Fail(TEXT("missing_premium_hud"));HUD->RefreshFromReplicatedState();
        if(V.Status==TEXT("round_completed"))
        {
            if(!V.Continued.IsValidIndex(Seat)||!V.Continued[Seat])PC->RequestContinueHandFromHUD(V.LastRoundNumber);
            NextAction=FPlatformTime::Seconds()+.45;return true;
        }
        if(V.Status==TEXT("extension_vote")){PC->RequestExtensionVoteFromHUD(1);NextAction=FPlatformTime::Seconds()+.6;return true;}
        if(V.Status!=TEXT("playing")||V.Turn!=Seat)return true;
        if(!CapturedPlaying && V.Board.Num()>5){CapturedPlaying=true;Capture(TEXT("playing"));}
        if(ActionVersion!=V.StateVersion){ActionVersion=V.StateVersion;Choice=0;}
        TArray<TPair<int32,int32>> Options;
        for(int32 I=0;I<V.PrivateHand.Num();++I)for(int32 Side=0;Side<2;++Side)
        {
            const int32 Id=V.PrivateHand[I],Open=Side==0?(V.Board.IsEmpty()?-1:V.Board[0].Left):(V.Board.IsEmpty()?-1:V.Board.Last().Right);
            if(V.Board.IsEmpty()?(V.RequiredDoubleTileId<0||Id==V.RequiredDoubleTileId):(Id/7==Open||Id%7==Open))Options.Add({I,Side});
        }
        if(Options.IsEmpty()){PC->RequestPassFromHUD();RecordSubmission(T,TEXT("pass_turn"));}
        else
        {
            // A reproducible legal user strategy keeps this bounded acceptance
            // match useful: try low-pip candidates first, never alter authority.
            Options.StableSort([&V](const TPair<int32,int32>& A,const TPair<int32,int32>& B)
            {const int32 X=V.PrivateHand[A.Key],Y=V.PrivateHand[B.Key];return X/7+X%7<Y/7+Y%7;});
            const auto Selected=Options[Choice++%Options.Num()];
            if(!HUD->TrySelectHandIndex(Selected.Key))return true;
            const bool Sent=Selected.Value==0?HUD->RequestPlayLeft():HUD->RequestPlayRight();
            if(Sent){LastSubmittedHandCount=V.PrivateHand.Num();RecordSubmission(T,TEXT("play_tile"));}
        }
        NextAction=FPlatformTime::Seconds()+.55;return true;
    }
};
FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Domino.TestCloudOnline"),TEXT("Local four-native-client Worker acceptance; requires -DominoMaster8Worker."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* World)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("DominoMaster8Worker"))||Args.Num()!=1||!World||!World->IsGameWorld()||World->GetNetMode()!=NM_Standalone)return;
        const int32 Seat=FCString::Atoi(*Args[0]);if(Seat<0||Seat>3)return;
        auto F=MakeShared<FFixture>();F->Game=World->GetGameInstance();F->Seat=Seat;
        if(!FParse::Value(FCommandLine::Get(),TEXT("DominoMaster8Root="),F->Root))return;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([F](float){return F->Tick();}),.1f);
    }));
}
#endif
