#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoTransportSubsystem.h"
#include "DominoMockMatch.h"
#include "DominonlineQAControlCenter.h"
#include "DominoPlayerController.h"
#include "DominoGameState.h"
#include "DominoTransportProtocol.h"
#include "DominonlineTournamentTypes.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "Components/TextBlock.h"

struct FDominonlineMaster6Accessor
{
    static void Closed(UDominoTransportSubsystem* T,int32 Code=4001){T->Mode=EDominoTransportMode::CloudflareWebSocket;T->bHasConnected=true;T->HandleWebSocketClosed(Code,TEXT("SECRET-PEER-REASON"),false);}
    static void ConfirmLobbyLeave(UDominoTransportSubsystem* T)
    {
        T->Mode=EDominoTransportMode::CloudflareWebSocket;
        T->bHasConnected=true;
        T->bOnlineFlow=true;
        T->bOnlineLobbyLeaveRequested=true;
        T->HandleWebSocketClosed(4003,TEXT("not_member"),true);
    }
    static void MemberClosedWithoutLeave(UDominoTransportSubsystem* T)
    {
        T->Mode=EDominoTransportMode::CloudflareWebSocket;
        T->bHasConnected=true;
        T->bOnlineFlow=true;
        T->HandleWebSocketClosed(4003,TEXT("not_member"),true);
    }
    static void WrongCloseDuringLobbyLeave(UDominoTransportSubsystem* T)
    {
        T->Mode=EDominoTransportMode::CloudflareWebSocket;
        T->bHasConnected=true;
        T->bOnlineFlow=true;
        T->bOnlineLobbyLeaveRequested=true;
        T->HandleWebSocketClosed(4003,TEXT("pilot_forbidden"),true);
    }
    static bool ConfirmLobbyLeaveFromServerError(UDominoTransportSubsystem* T)
    {
        T->Mode=EDominoTransportMode::CloudflareWebSocket;
        T->bOnlineFlow=true;
        T->bOnlineLobbyLeaveRequested=true;
        return T->ProcessInboundFrame(TEXT("{\"v\":1,\"type\":\"error\",\"error\":\"not_member\",\"serverTime\":0}"));
    }
    static void ProtocolViolation(UDominoTransportSubsystem* T)
    {
        T->Mode=EDominoTransportMode::CloudflareWebSocket;
        T->bOnlineFlow=true;
        T->bOnlineLobbyLeaveRequested=true;
        T->bOnlineLobbyLeaveConfirmed=true;
        T->FailClosedOnlineProtocolViolation();
    }
    static bool Safe(const FString& Url){return UDominoTransportSubsystem::IsSafeBaseUrl(Url);}
    static void Bind(UDominonlineQAControlCenter* QA,ADominoPlayerController* PC){QA->Controller=PC;}
    static FString Page(UDominonlineQAControlCenter* QA){QA->Initialize();QA->Build();QA->SelectMaster6Multiplayer();return QA->Master6LiveText?QA->Master6LiveText->GetText().ToString():FString();}
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster6SocketDiagnostics,"Dominonline.Master6.Unit.SocketDiagnostics",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster6SocketDiagnostics::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Owner(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominoTransportSubsystem> T(NewObject<UDominoTransportSubsystem>(Owner.Get()));
    FDominonlineMaster6Accessor::Closed(T.Get());
    TestEqual(TEXT("Expired websocket session is classified"),T->GetTransportState(),EDominoTransportState::AuthenticationExpired);
    TestEqual(TEXT("Diagnostic stores a canonical code without peer-supplied secrets"),T->GetLastNetworkErrorCode(),FString(TEXT("auth_expired")));
    T->DisconnectTransport();TestEqual(TEXT("Departure leaves no pending request"),T->GetPendingRequestCount(),0);
    TestFalse(TEXT("Other loopback origins cannot use the QA adapter"),FDominonlineMaster6Accessor::Safe(TEXT("http://localhost:18786")));
    TestFalse(TEXT("Default launches reject even the fixed local test origin"),FDominonlineMaster6Accessor::Safe(TEXT("http://127.0.0.1:18786")));
    TestFalse(TEXT("Non-loopback cleartext is always rejected"),FDominonlineMaster6Accessor::Safe(TEXT("http://example.invalid:18786")));
    TestFalse(TEXT("Loopback escape with userinfo is rejected"),FDominonlineMaster6Accessor::Safe(TEXT("http://127.0.0.1:18786@example.invalid")));
    TestTrue(TEXT("Production TLS URL validation is preserved"),FDominonlineMaster6Accessor::Safe(TEXT("https://fixture.invalid")));
    FDominonlineMaster6Accessor::Closed(T.Get(),4002);
    TestEqual(TEXT("Superseded account session is terminal, avoiding reconnect eviction loops"),T->GetTransportState(),EDominoTransportState::ConnectionFailed);
    TestEqual(TEXT("Superseded session uses a canonical code"),T->GetLastNetworkErrorCode(),FString(TEXT("session_superseded")));
    TestFalse(TEXT("Superseded session discards private match projection"),T->GetRemoteMatchView().bValid);
    T->DisconnectTransport();
    FDominonlineMaster6Accessor::Closed(T.Get(),4003);
    TestFalse(TEXT("An arbitrary peer close cannot confirm a lobby departure"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestEqual(TEXT("An arbitrary access close stays safely classified"),T->GetLastNetworkErrorCode(),FString(TEXT("online_access_unavailable")));
    T->DisconnectTransport();
    FDominonlineMaster6Accessor::MemberClosedWithoutLeave(T.Get());
    TestFalse(TEXT("A not-member close without a local leave cannot confirm departure"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestEqual(TEXT("A not-member close without a local leave stays terminal"),T->GetTransportState(),EDominoTransportState::ConnectionFailed);
    T->DisconnectTransport();
    FDominonlineMaster6Accessor::WrongCloseDuringLobbyLeave(T.Get());
    TestFalse(TEXT("A mismatched close reason cannot confirm departure"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestEqual(TEXT("A mismatched close reason stays terminal"),T->GetTransportState(),EDominoTransportState::ConnectionFailed);
    FDominonlineMaster6Accessor::ConfirmLobbyLeave(T.Get());
    TestEqual(TEXT("The documented leave close returns the transport to a neutral state"),T->GetTransportState(),EDominoTransportState::Disconnected);
    TestTrue(TEXT("The documented leave close confirms only a locally initiated lobby departure"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestFalse(TEXT("Lobby leave confirmation is consumed exactly once"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestFalse(TEXT("Lobby leave closes discard the match projection"),T->GetRemoteMatchView().bValid);
    TestTrue(TEXT("A verified not-member error completes a leave during a reconnect race"),FDominonlineMaster6Accessor::ConfirmLobbyLeaveFromServerError(T.Get()));
    TestEqual(TEXT("A verified leave error returns to neutral transport"),T->GetTransportMode(),EDominoTransportMode::Udp);
    TestTrue(TEXT("A verified leave error confirms departure once"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestTrue(TEXT("Expected leave has no residual network error"),T->GetLastNetworkErrorCode().IsEmpty());
    FDominonlineMaster6Accessor::ProtocolViolation(T.Get());
    TestEqual(TEXT("Protocol violations fail closed back to the neutral transport mode"),T->GetTransportMode(),EDominoTransportMode::Udp);
    TestEqual(TEXT("Protocol violations remain visibly failed"),T->GetTransportState(),EDominoTransportState::ConnectionFailed);
    TestFalse(TEXT("Protocol violations cannot confirm a lobby departure"),T->ConsumeOnlineLobbyLeaveConfirmed());
    TestTrue(TEXT("Protocol violations keep a user-visible transport status"),T->ShouldDisplayTransportStatus());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster6ReadOnlyDiagnostics,"Dominonline.Master6.Unit.ReadOnlyDiagnostics",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster6ReadOnlyDiagnostics::RunTest(const FString&)
{
    const FString Name=TEXT("Master6Diagnostics_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    auto* Package=CreatePackage(*(TEXT("/Engine/Transient/")+Name));Package->SetFlags(RF_Transient);
    auto* World=NewObject<UWorld>(Package,*Name);World->WorldType=EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(EWorldType::GamePreview).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false));
    auto* State=World->SpawnActor<ADominoGameState>();World->SetGameState(State);
    auto* PC=World->SpawnActor<ADominoPlayerController>();
    State->CurrentPlayerIndex=3;State->TeamASetScore=37;State->AuthoritativeRevision=42;State->GameplayPhase=EDominoGameplayPhase::TurnInProgress;
    TStrongObjectPtr<UDominonlineQAControlCenter> QA(NewObject<UDominonlineQAControlCenter>(World));FDominonlineMaster6Accessor::Bind(QA.Get(),PC);
    const auto Diagnostic=QA->GetMaster6Diagnostic();
    const auto Page=FDominonlineMaster6Accessor::Page(QA.Get());
    TestTrue(TEXT("Multiplayer page navigation builds actual read-only text with current turn"),Page.Contains(TEXT("MASTER 8.0 / CLOUDFLARE ONLINE"))&&Page.Contains(TEXT("Cari növbə: 3")));
    TestTrue(TEXT("Real public turn is projected"),Diagnostic.Contains(TEXT("Cari növbə: 3")));
    TestTrue(TEXT("UDP revision is exposed and blocked persistence is explicit"),Diagnostic.Contains(TEXT("Son təsdiqlənmiş reviziya: 42"))&&Diagnostic.Contains(TEXT("production provider inteqrasiyası BLOCKED")));
    TestEqual(TEXT("Repeated diagnostic reads cannot modify score"),State->TeamASetScore,37);
    QA->GetMaster6Diagnostic();TestEqual(TEXT("Diagnostic reads do not route controller actions"),PC->GetHUDRequestRevision(),0);
    QA.Reset();World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster6OpeningContract,"Dominonline.Master6.Unit.WorkerOpeningContract",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster6OpeningContract::RunTest(const FString&)
{
    const FString Match=TEXT("0123456789abcdef0123456789abcdef");
    for(int32 Pip=0;Pip<=6;++Pip)
    {
        FDominoMockMatch Fixture;Fixture.Reset();auto Frame=DominonlineTournamentProtocol::Object(Fixture.BuildSnapshot());
        auto Payload=Frame->GetObjectField(TEXT("payload"));auto Public=Payload->GetObjectField(TEXT("public"));
        Public->SetNumberField(TEXT("requiredDouble"),Pip); // Actual Worker publicState field is a PIP.
        TArray<TSharedPtr<FJsonValue>> Hand;Hand.Add(MakeShared<FJsonValueNumber>(Pip*8));
        for(int32 A=0;A<=6 && Hand.Num()<7;++A)for(int32 B=A;B<=6 && Hand.Num()<7;++B)if(A*7+B!=Pip*8)Hand.Add(MakeShared<FJsonValueNumber>(A*7+B));
        Payload->SetArrayField(TEXT("hand"),Hand);
        TSharedPtr<FJsonObject> Parsed;FString Type,Error;
        const bool Valid=DominoTransportProtocol::ValidateInboundMessage(DominonlineTournamentProtocol::Write(Frame.ToSharedRef()),Match,Parsed,Type,Error);
        TestTrue(FString::Printf(TEXT("Backend-shaped opening pip %d validates"),Pip),Valid);
        if(Valid)
        {
            FDominoMatchViewModel View;
            TestEqual(TEXT("Snapshot applies"),View.ApplySnapshot(Parsed,Match,Error),EDominoMatchViewApplyResult::Applied);
            TestEqual(TEXT("Opening pip maps to the exact canonical double ID"),View.GetView().RequiredDoubleTileId,Pip*8);
            TestTrue(TEXT("Selected real double can open"),View.SelectPlayTile(Pip*8,TEXT("right"),Error));
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster6SpatialBoardContract,"Dominonline.Master6.Unit.WorkerSpatialBoardContract",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster6SpatialBoardContract::RunTest(const FString&)
{
    const FString Match=TEXT("0123456789abcdef0123456789abcdef");
    FDominoMockMatch Fixture;Fixture.Reset();auto Frame=DominonlineTournamentProtocol::Object(Fixture.BuildSnapshot());
    auto Payload=Frame->GetObjectField(TEXT("payload"));auto Public=Payload->GetObjectField(TEXT("public"));
    Public->SetBoolField(TEXT("opening"),false);Public->SetField(TEXT("requiredDouble"),MakeShared<FJsonValueNull>());
    TArray<TSharedPtr<FJsonValue>> Board;
    for(const auto& Json:{TEXT("{\"id\":10,\"left\":3,\"right\":1,\"side\":\"left\",\"sequence\":1}"),TEXT("{\"id\":8,\"left\":1,\"right\":1,\"side\":\"left\",\"sequence\":0}"),TEXT("{\"id\":9,\"left\":1,\"right\":2,\"side\":\"right\",\"sequence\":2}")})
        Board.Add(MakeShared<FJsonValueObject>(DominonlineTournamentProtocol::Object(Json)));
    Public->SetArrayField(TEXT("board"),Board);
    TArray<TSharedPtr<FJsonValue>> Ends,Counts,Hand;
    for(int32 V:{3,2})Ends.Add(MakeShared<FJsonValueNumber>(V));
    for(int32 V:{7,6,6,6})Counts.Add(MakeShared<FJsonValueNumber>(V));
    for(int32 V:{26,20,0,1,2,3,4})Hand.Add(MakeShared<FJsonValueNumber>(V));
    Public->SetArrayField(TEXT("ends"),Ends);Public->SetArrayField(TEXT("handCounts"),Counts);Payload->SetArrayField(TEXT("hand"),Hand);
    FString Type,Error;TSharedPtr<FJsonObject> Parsed;
    if(!TestTrue(TEXT("Valid backend spatial board passes schema validation"),DominoTransportProtocol::ValidateInboundMessage(DominonlineTournamentProtocol::Write(Frame.ToSharedRef()),Match,Parsed,Type,Error)))return false;
    FDominoMatchViewModel View;View.ApplySnapshot(Parsed,Match,Error);
    TestTrue(TEXT("Reversed leftmost non-double preserves legal left endpoint"),View.SelectPlayTile(26,TEXT("left"),Error));
    View.CancelSelectedAction();
    TestTrue(TEXT("Chronological replay preserves legal right endpoint"),View.SelectPlayTile(20,TEXT("right"),Error));
    View.CancelSelectedAction();
    TestFalse(TEXT("Wrong endpoint remains illegal"),View.SelectPlayTile(26,TEXT("right"),Error));
    return true;
}
#endif
