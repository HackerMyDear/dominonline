#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoReconnect.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "Engine/World.h"
#include "DominonlineSecureGameInstance.h"
struct FDominoMaster7Accessor
{
    static void Lose(UDominonlineSecureGameInstance& GI){GI.bUdpRecovering=true;GI.UdpRecoveryEpoch=GI.UdpEpoch;}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUdpReconnectSecurity,"Dominonline.Master7.Reconnect.OwnershipSecurity",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FUdpReconnectSecurity::RunTest(const FString&)
{
    FDominoReconnectRegistry R;TArray<uint8> Private,Wrong;FString Public,WrongPublic;
    TestTrue(TEXT("CSPRNG identity"),DominoReconnect::NewKey(Private,Public));DominoReconnect::NewKey(Wrong,WrongPublic);
    const FString Id=R.Enroll(2,TEXT("original"),Public,TEXT("room"),TEXT("match"),TEXT("Player"));
    TestFalse(TEXT("enrolled"),Id.IsEmpty());
    TestTrue(TEXT("enrollment idempotent"),R.Enroll(2,TEXT("original"),Public,TEXT("room"),TEXT("match"),TEXT("Player"))==Id);
    TestTrue(TEXT("cannot change signing identity"),R.Enroll(2,TEXT("original"),WrongPublic,TEXT("room"),TEXT("match"),TEXT("Player")).IsEmpty());
    FString Challenge;int64 Epoch=0;
    TestFalse(TEXT("simultaneous owner rejected"),R.Begin(Id,TEXT("second"),TEXT("room"),TEXT("match"),0,Challenge,Epoch));
    R.Disconnect(TEXT("original"),10);
    TestFalse(TEXT("wrong room"),R.Begin(Id,TEXT("second"),TEXT("other"),TEXT("match"),11,Challenge,Epoch));
    TestFalse(TEXT("wrong match"),R.Begin(Id,TEXT("second"),TEXT("room"),TEXT("other"),11,Challenge,Epoch));
    TestFalse(TEXT("invented session"),R.Begin(TEXT("unknown"),TEXT("second"),TEXT("room"),TEXT("match"),11,Challenge,Epoch));
    TestTrue(TEXT("challenge before expiry"),R.Begin(Id,TEXT("second"),TEXT("room"),TEXT("match"),11,Challenge,Epoch));
    FString Again;int64 AgainEpoch=0;
    TestTrue(TEXT("idempotent challenge"),R.Begin(Id,TEXT("second"),TEXT("room"),TEXT("match"),12,Again,AgainEpoch)&&Again==Challenge);
    TestFalse(TEXT("two candidates cannot race one challenge"),R.Begin(Id,TEXT("third"),TEXT("room"),TEXT("match"),12,Again,AgainEpoch));
    const FString Signature=DominoReconnect::Sign(Private,Challenge);
    TestFalse(TEXT("stolen public enrollment cannot prove ownership"),R.Complete(Id,TEXT("second"),DominoReconnect::Sign(Wrong,Challenge),12));
    TestFalse(TEXT("proof bound to candidate"),R.Complete(Id,TEXT("third"),Signature,12));
    TestTrue(TEXT("owner restored"),R.Complete(Id,TEXT("second"),Signature,12));
    TestEqual(TEXT("original seat"),R.Find(Id)->Seat,2);
    TestEqual(TEXT("epoch incremented"),R.Find(Id)->Epoch,int64(2));
    TestFalse(TEXT("proof replay rejected"),R.Complete(Id,TEXT("second"),Signature,13));
    TestFalse(TEXT("old connection fenced"),R.AcceptAction(Id,TEXT("original"),1,1,5,5));
    TestFalse(TEXT("old epoch fenced"),R.AcceptAction(Id,TEXT("second"),1,1,5,5));
    TestFalse(TEXT("stale revision rejected"),R.AcceptAction(Id,TEXT("second"),2,1,4,5));
    TestTrue(TEXT("current action accepted once"),R.AcceptAction(Id,TEXT("second"),2,1,5,5));
    TestFalse(TEXT("duplicate action rejected"),R.AcceptAction(Id,TEXT("second"),2,1,5,5));
    R.Disconnect(TEXT("second"),20);
    TestTrue(TEXT("second cycle"),R.Begin(Id,TEXT("third"),TEXT("room"),TEXT("match"),21,Again,AgainEpoch));
    TestFalse(TEXT("previous proof cannot steal new challenge"),R.Complete(Id,TEXT("third"),Signature,22));
    TestFalse(TEXT("challenge expired"),R.Complete(Id,TEXT("third"),DominoReconnect::Sign(Private,Again),31));
    TestFalse(TEXT("reservation expired"),R.Begin(Id,TEXT("fourth"),TEXT("room"),TEXT("match"),110,Again,AgainEpoch));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUdpReconnectDigest,"Dominonline.Master7.Reconnect.SnapshotIntegrityPrivacy",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FUdpReconnectDigest::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false);auto* S=W->SpawnActor<ADominoGameState>();S->AuthoritativeMatchId=TEXT("match");S->ReconnectRoomId=TEXT("room");S->AuthoritativeRevision=10;
    TArray<FDominoTile> Hand{{1,2},{3,4}};
    const FString Digest=DominoReconnect::Digest(*S,2,Hand);
    TestEqual(TEXT("stable duplicate snapshot"),Digest,DominoReconnect::Digest(*S,2,Hand));
    S->AuthoritativeRevision=9;TestNotEqual(TEXT("stale snapshot digest differs"),Digest,DominoReconnect::Digest(*S,2,Hand));S->AuthoritativeRevision=10;
    TestNotEqual(TEXT("different seat cannot apply"),Digest,DominoReconnect::Digest(*S,1,Hand));
    Hand[0]={0,0};TestNotEqual(TEXT("hand corruption rejected"),Digest,DominoReconnect::Digest(*S,2,Hand));
    TestEqual(TEXT("hand owner only"),ADominoPlayerState::PrivateHandReplicationCondition,COND_OwnerOnly);
    S->TeamASetScore++;TestNotEqual(TEXT("score corruption rejected"),Digest,DominoReconnect::Digest(*S,2,Hand));
    W->DestroyWorld(false);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUdpReconnectClientBinding,"Dominonline.Master7.Reconnect.ClientProofBinding",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FUdpReconnectClientBinding::RunTest(const FString&)
{
    auto* GI=NewObject<UDominonlineSecureGameInstance>();const FString Public=GI->GetUdpPublicKey();
    const FString Session=TEXT("11111111111111111111111111111111"),Room=TEXT("22222222222222222222222222222222"),Match=TEXT("33333333333333333333333333333333");
    GI->AcceptUdpEnrollment(Session,Room,Match,1,TEXT("connection"));TestTrue(TEXT("valid enrollment accepted"),GI->HasUdpBinding());
    FDominoMaster7Accessor::Lose(*GI);GI->UdpSnapshotApplied(100);
    TestTrue(TEXT("old connection snapshot cannot complete recovery"),GI->IsUdpRecovering());
    TestFalse(TEXT("old epoch snapshot cannot reopen input"),GI->CanConfirmUdpSnapshot());
    FDominoReconnectRegistry::FSession S;S.Id=Session;S.Room=Room;S.Match=Match;S.Seat=2;S.Epoch=1;S.Candidate=FString::ChrN(32,'a');S.Nonce=FString::ChrN(64,'b');
    FString Challenge=FDominoReconnectRegistry::Message(S);
    TestTrue(TEXT("in-memory owner signs expected challenge"),DominoReconnect::Verify(Public,Challenge,GI->SignUdpChallenge(Challenge)));
    S.Epoch=2;TestTrue(TEXT("wrong epoch not signed"),GI->SignUdpChallenge(FDominoReconnectRegistry::Message(S)).IsEmpty());S.Epoch=1;
    S.Room=Match;TestTrue(TEXT("wrong room not signed"),GI->SignUdpChallenge(FDominoReconnectRegistry::Message(S)).IsEmpty());
    GI->AcceptUdpEnrollment(Session,Room,Match,2,TEXT("replacement"));GI->UdpSnapshotApplied(101);
    TestFalse(TEXT("new verified epoch completes recovery"),GI->IsUdpRecovering());
    GI->UdpSnapshotApplied(99);TestEqual(TEXT("older snapshot cannot regress recovery"),GI->GetUdpRevision(),int64(101));
    GI->ClearPlayerHostedRoom();TestFalse(TEXT("menu clears owner"),GI->HasUdpBinding());TestTrue(TEXT("discarded private key cannot sign"),GI->SignUdpChallenge(Challenge).IsEmpty());
    return true;
}
#endif
