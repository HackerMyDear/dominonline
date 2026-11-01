#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoTransportSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineTournamentTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"

namespace Master6Worker
{
const FString Base=TEXT("http://127.0.0.1:18786"),User=TEXT("00000000-0000-4000-8000-000000000001");
struct FStore final:IDominonlineSessionStore
{bool Load(FString&)override{return false;}bool Save(const FString&)override{return true;}bool Clear()override{return true;}};
struct FAccountHttp final:IDominonlineAccountTransport
{
    TArray<FDominonlineHttpCompletion> Queue;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest,const FString&,const FString&,const FString&,FDominonlineHttpCompletion C)override{Queue.Add(MoveTemp(C));return nullptr;}
    void Reply(const FString& Json){auto C=MoveTemp(Queue[0]);Queue.RemoveAt(0);C({true,200,Json});}
};
struct FResponse{bool Done=false;int32 Status=0;FString Body;};
class FContract final:public IAutomationLatentCommand
{
    FAutomationTestBase* Test;FString Root,Match,Token;int32 Phase=0,Chosen=INDEX_NONE,BeforeBoard=0;int64 AfterVersion=0;
    double Deadline=FPlatformTime::Seconds()+100;TWeakObjectPtr<UDominonlineAccountSubsystem> Account;TWeakObjectPtr<UDominoTransportSubsystem> Transport;
    FHttpRequestPtr Request;TSharedPtr<FResponse> Response;TArray<int32> Expected;
    void Http(const FString& Path,const FString& Method,const FString& Body=FString())
    {
        Response=MakeShared<FResponse>();auto Result=Response;
        Request=FHttpModule::Get().CreateRequest();Request->SetURL(Base+Path);Request->SetVerb(Method);Request->SetTimeout(5.f);
        Request->SetHeader(TEXT("CF-Connecting-IP"),TEXT("127.0.0.1"));Request->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Token);
        if(Method==TEXT("POST")){Request->SetHeader(TEXT("Content-Type"),TEXT("application/json"));Request->SetContentAsString(Body);}
        Request->OnProcessRequestComplete().BindLambda([Result](FHttpRequestPtr,FHttpResponsePtr R,bool Ok){Result->Status=Ok&&R?R->GetResponseCode():0;if(R)Result->Body=R->GetContentAsString();Result->Done=true;});
        if(!Request->ProcessRequest())Response->Done=true;
    }
    bool Fail(const FString& Message){Test->AddError(FString::Printf(TEXT("Local Worker phase %d: %s"),Phase,*Message));return true;}
public:
    explicit FContract(FAutomationTestBase* T):Test(T){FParse::Value(FCommandLine::Get(),TEXT("DominoMaster6Root="),Root);Token=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_MASTER6_TOKEN"));}
    ~FContract(){if(Request){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();}if(Transport.IsValid())Transport->DisconnectTransport();if(Account.IsValid())Account->Logout();}
    bool Update()override
    {
        if(FPlatformTime::Seconds()>Deadline)return Fail(TEXT("deadline exceeded"));
        if(Phase==0)
        {
            if(Token.IsEmpty())return Fail(TEXT("missing ephemeral local ES256 fixture credential"));
            UGameInstance* GI=nullptr;
            for(const auto& C:GEngine->GetWorldContexts())if(C.World()&&C.World()->IsGameWorld()&&C.World()->GetNetMode()==NM_Standalone)GI=C.World()->GetGameInstance();
            if(!GI)return false;
            Account=GI->GetSubsystem<UDominonlineAccountSubsystem>();Transport=GI->GetSubsystem<UDominoTransportSubsystem>();
            if(!Account.IsValid()||!Transport.IsValid()||Account->HasSession())return Fail(TEXT("isolated account setup unavailable"));
            auto H=MakeShared<FAccountHttp>();Account->InstallTestServices(H,MakeShared<FStore>());
            Account->Login(TEXT("master6@example.invalid"),TEXT("fixture-password"));
            H->Reply(FString::Printf(TEXT("{\"access_token\":\"%s\",\"refresh_token\":\"fixture-refresh\",\"expires_in\":3600,\"token_type\":\"bearer\",\"user\":{\"id\":\"%s\"}}"),*Token,*User));
            H->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"fixture\",\"display_name\":\"QA\",\"level\":1,\"xp\":0,\"coins\":0}]"),*User));
            H->Reply(TEXT("\"player\""));H->Reply(TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
            if(!Account->IsReady())return Fail(TEXT("mock account not Ready"));
            Http(TEXT("/matches"),TEXT("POST"),TEXT("{}"));Phase=1;return false;
        }
        if(Phase==1)
        {
            if(!Response->Done)return false;if(Response->Status!=200)return Fail(TEXT("native create request failed"));
            auto O=DominonlineTournamentProtocol::Object(Response->Body);if(!O||!O->TryGetStringField(TEXT("matchId"),Match))return Fail(TEXT("created schema mismatch"));
            auto Signal=MakeShared<FJsonObject>();Signal->SetStringField(TEXT("matchId"),Match);
            FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Signal),*(Root/TEXT("created.json")));
            Http(TEXT("/matches/")+Match+TEXT("/result"),TEXT("GET"));Phase=10;return false;
        }
        if(Phase==10)
        {
            if(!Response->Done)return false;
            const auto O=DominonlineTournamentProtocol::Object(Response->Body);
            if(Response->Status!=409||!O||O->GetStringField(TEXT("error"))!=TEXT("result_not_ready"))return Fail(TEXT("uncompleted match must not issue a reward/result receipt"));
            Phase=2;return false;
        }
        if(Phase==2)
        {
            FString Data;if(!FFileHelper::LoadFileToString(Data,*(Root/TEXT("setup.json"))))return false;
            auto Setup=DominonlineTournamentProtocol::Object(Data);if(!Setup)return false;
            const TArray<TSharedPtr<FJsonValue>>* Hand=nullptr;if(!Setup->TryGetArrayField(TEXT("hand"),Hand))return Fail(TEXT("missing own expected hand"));
            for(auto V:*Hand)Expected.Add(static_cast<int32>(V->AsNumber()));
            if(!Transport->BeginCloudflareConnection(Base,Match,Token))return Fail(TEXT("native ticket/WS connection rejected"));Phase=3;return false;
        }
        if(Phase==3)
        {
            const auto& V=Transport->GetRemoteMatchView();if(!V.bValid)return false;
            if(V.PrivateHand!=Expected || V.LocalSeat!=0 || V.Turn!=0)return Fail(TEXT("private snapshot/identity mismatch"));
            FString Error;bool Selected=false;
            for(int32 Tile:V.PrivateHand)for(const FString Side:{FString(TEXT("left")),FString(TEXT("right"))})if(!Selected&&Transport->SelectRemotePlayTile(Tile,Side,Error)){Chosen=Tile;Selected=true;}
            if(!Selected)return Fail(FString::Printf(TEXT("no legal own action: %s; transport=%d ready=%d sync=%d board=%d"),*Error,static_cast<int32>(Transport->GetTransportState()),Account->IsReady(),V.bPrivateHandSynchronized,V.Board.Num()));BeforeBoard=V.Board.Num();
            if(!Transport->SubmitSelectedRemoteAction(Error))return Fail(Error);Phase=4;return false;
        }
        if(Phase==4)
        {
            const auto& V=Transport->GetRemoteMatchView();if(Transport->GetRemoteActionLifecycle()!=EDominoRemoteActionLifecycle::Accepted)return false;
            if(V.Board.Num()!=BeforeBoard+1 || V.PrivateHand.Contains(Chosen)||V.PrivateHand.Num()!=Expected.Num()-1)return Fail(TEXT("confirmed placement/hand mismatch"));
            AfterVersion=V.StateVersion;Http(TEXT("/matches/")+Match+TEXT("/snapshot"),TEXT("GET"));Phase=5;return false;
        }
        if(Phase==5)
        {
            if(!Response->Done)return false;if(Response->Status!=200)return Fail(TEXT("HTTP confirmation failed"));
            auto O=DominonlineTournamentProtocol::Object(Response->Body);if(!O)return Fail(TEXT("confirmation JSON invalid"));
            const auto Hand=O->GetObjectField(TEXT("payload"))->GetArrayField(TEXT("hand"));
            if(Hand.Num()!=Expected.Num()-1 || static_cast<int64>(O->GetNumberField(TEXT("stateVersion")))!=AfterVersion)return Fail(TEXT("Worker and native projection disagree"));
            for(auto Value:Hand)if(Value->AsNumber()==Chosen)return Fail(TEXT("selected tile remains owned at Worker"));
            Transport->DisconnectTransport();if(!Transport->BeginCloudflareConnection(Base,Match,Token))return Fail(TEXT("reconnect request failed"));Phase=6;return false;
        }
        if(Phase==6)
        {
            const auto& V=Transport->GetRemoteMatchView();if(!V.bValid)return false;
            if(V.StateVersion!=AfterVersion || V.PrivateHand.Num()!=Expected.Num()-1)return Fail(TEXT("recovery snapshot mismatch"));
            FFileHelper::SaveStringToFile(TEXT("stop"),*(Root/TEXT("stop-worker")));Phase=7;return false;
        }
        if(Phase==7)
        {
            if(Transport->GetTransportState()!=EDominoTransportState::MatchRecoveryPending)return false;
            if(Transport->GetLastNetworkErrorCode().IsEmpty())return Fail(TEXT("peer shutdown was not diagnosed"));
            if(!Transport->BeginCloudflareConnection(Base,Match,Token))return Fail(TEXT("explicit recovery request rejected"));Phase=8;return false;
        }
        if(Phase==8)
        {
            if(Transport->GetPendingRequestCount()>0 || Transport->GetLastNetworkErrorCode()!=TEXT("ticket_transport_failed"))return false;
            Account->Logout();if(Transport->GetRemoteMatchView().bValid || Transport->GetPendingRequestCount()!=0)return Fail(TEXT("logout retained private/pending state"));
            auto Summary=MakeShared<FJsonObject>();Summary->SetStringField(TEXT("status"),TEXT("PASS"));Summary->SetStringField(TEXT("auth"),TEXT("actual src/worker.ts verifies local ES256 JWT; login/profile and trusted JWKS are fixtures"));
            Summary->SetNumberField(TEXT("placed_tile"),Chosen);Summary->SetNumberField(TEXT("confirmed_version"),AfterVersion);
            Summary->SetBoolField(TEXT("native_http_ticket_websocket_move_reconnect_shutdown_unavailable_logout"),true);
            Summary->SetBoolField(TEXT("unfinished_match_result_rejected_409"),true);
            FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Summary),*(Root/TEXT("native-summary.json")));
            Test->AddInfo(TEXT("Real Unreal HTTP create/ticket and WebSocket snapshot/move/ack/reconnect; actual peer stop and unavailable ticket; synthetic auth only."));return true;
        }
        return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster6WorkerContract,"Dominonline.Master6.Worker.Contract",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster6WorkerContract::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Worker"))){AddError(TEXT("Requires the explicit loopback Worker orchestration script."));return false;}
    ADD_LATENT_AUTOMATION_COMMAND(Master6Worker::FContract(this));return true;
}
#endif
