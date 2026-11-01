#include "DominoReconnect.h"
#include "DominoGameState.h"
#include "DominoTile.h"
#include "Misc/SecureHash.h"
#define UI UI_ST
THIRD_PARTY_INCLUDES_START
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
THIRD_PARTY_INCLUDES_END
#undef UI

bool DominoReconnect::Hex(const FString& Value, int32 Length)
{
    if(Value.Len()!=Length)return false;
    for(TCHAR C:Value)if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')))return false;
    return true;
}
bool DominoReconnect::NewKey(TArray<uint8>& Private,FString& Public)
{
    Private.SetNumUninitialized(32); Public.Empty();
    if(RAND_bytes(Private.GetData(),32)!=1){FMemory::Memzero(Private.GetData(),32);Private.Empty();return false;}
    EVP_PKEY* Key=EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519,nullptr,Private.GetData(),32);
    uint8 Bytes[32];size_t Size=32;
    const bool Ok=Key&&EVP_PKEY_get_raw_public_key(Key,Bytes,&Size)==1&&Size==32;
    if(Key)EVP_PKEY_free(Key);
    if(Ok)Public=BytesToHexLower(Bytes,32);
    else {FMemory::Memzero(Private.GetData(),Private.Num());Private.Empty();}
    return Ok;
}
FString DominoReconnect::Sign(const TArray<uint8>& Private,const FString& Message)
{
    if(Private.Num()!=32 || Message.Len()>2048)return FString();
    auto* Key=EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519,nullptr,Private.GetData(),32);
    auto* Context=EVP_MD_CTX_new();FTCHARToUTF8 Utf8(*Message);uint8 Signature[64];size_t Size=64;
    const bool Ok=Key&&Context&&EVP_DigestSignInit(Context,nullptr,nullptr,nullptr,Key)==1&&
        EVP_DigestSign(Context,Signature,&Size,reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length())==1&&Size==64;
    if(Context)EVP_MD_CTX_free(Context);if(Key)EVP_PKEY_free(Key);
    return Ok?BytesToHexLower(Signature,64):FString();
}
bool DominoReconnect::Verify(const FString& Public,const FString& Message,const FString& Signature)
{
    if(!Hex(Public,64)||!Hex(Signature,128)||Message.Len()>2048)return false;
    uint8 Bytes[32],Sig[64];HexToBytes(Public,Bytes);HexToBytes(Signature,Sig);
    auto* Key=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,Bytes,32);
    auto* Context=EVP_MD_CTX_new();FTCHARToUTF8 Utf8(*Message);
    const bool Ok=Key&&Context&&EVP_DigestVerifyInit(Context,nullptr,nullptr,nullptr,Key)==1&&
        EVP_DigestVerify(Context,Sig,64,reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length())==1;
    if(Context)EVP_MD_CTX_free(Context);if(Key)EVP_PKEY_free(Key);return Ok;
}
FString DominoReconnect::Digest(const ADominoGameState& S,int32 Seat,const TArray<FDominoTile>& Hand)
{
    FString Value=FString::Printf(TEXT("1/%s/%s/%lld;"),*S.ReconnectRoomId,*S.AuthoritativeMatchId,S.AuthoritativeRevision);
    const TArray<int64> Fields{Seat,int32(S.GameplayPhase),S.CurrentPlayerIndex,
        S.PlayedTileCount,S.ConfirmedPassSerial,S.LeftOpenPip,S.RightOpenPip,S.RequiredStartingDoublePip,
        S.TeamASetScore,S.TeamBSetScore,S.TeamAMatchWins,S.TeamBMatchWins,S.MatchTarget,S.WinningTeamIndex,
        S.bHandActive,S.bSetComplete,S.bMatchComplete,S.LastHandResult.Serial,S.LastHandResult.WinningTeam,S.LastHandResult.Points,
        S.Initial13.PhantomTeam,S.Initial13.PhantomPoints,S.Initial13.ConsecutiveHands};
    for(int64 Field:Fields)Value+=FString::Printf(TEXT("%lld/"),Field);
    for(const auto& T:S.PublicPlayedTiles)Value+=FString::Printf(TEXT("b%d,%d,%d,%d,%d,%d;"),T.LeftPip,T.RightPip,T.OrientedLeft,T.OrientedRight,T.PlacementSequence,T.PlacementSide);
    for(int32 C:S.PublicSeatHandCounts)Value+=FString::Printf(TEXT("c%d;"),C);
    for(bool C:S.PublicSeatConnected)Value+=C?TEXT("y;"):TEXT("n;");
    for(const auto& T:Hand)Value+=FString::Printf(TEXT("h%d,%d;"),T.Left,T.Right);
    FTCHARToUTF8 Utf8(*Value);uint8 Hash[32];SHA256(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length(),Hash);
    return BytesToHexLower(Hash,32);
}
FString FDominoReconnectRegistry::Enroll(int32 Seat,const FString& Connection,const FString& Key,const FString& Room,const FString& Match,const FString& Name)
{
    if(Seat<0||Seat>3||Connection.IsEmpty()||!DominoReconnect::Hex(Key,64)||Room.IsEmpty()||Match.IsEmpty())return FString();
    for(const auto& Pair:Sessions)if(Pair.Value.Seat==Seat||Pair.Value.ActiveConnection==Connection)
        return Pair.Value.ActiveConnection==Connection&&Pair.Value.PublicKey==Key?Pair.Key:FString();
    FSession S;S.Id=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();S.PublicKey=Key;S.Room=Room;S.Match=Match;
    S.Seat=Seat;S.ActiveConnection=Connection;S.Name=Name;Sessions.Add(S.Id,S);return S.Id;
}
void FDominoReconnectRegistry::Disconnect(const FString& Connection,double Now)
{
    for(auto& Pair:Sessions)if(Pair.Value.ActiveConnection==Connection)
    {auto& S=Pair.Value;S.ActiveConnection.Empty();S.ReservedUntil=Now+DominoReconnect::ReservationSeconds;S.Candidate.Empty();S.Nonce.Empty();}
}
bool FDominoReconnectRegistry::CanResume(const FString& Id,const FString& Room,const FString& Match,double Now)const
{
    const auto* S=Sessions.Find(Id);
    return S&&S->Room==Room&&S->Match==Match&&S->ActiveConnection.IsEmpty()&&Now<S->ReservedUntil;
}
FString FDominoReconnectRegistry::Message(const FSession& S)
{
    return FString::Printf(TEXT("DOMINONLINE-UDP-RECONNECT/1\n%s\n%s\n%s\n%d\n%lld\n%s\n%s"),*S.Id,*S.Room,*S.Match,S.Seat,S.Epoch,*S.Candidate,*S.Nonce);
}
bool FDominoReconnectRegistry::Begin(const FString& Id,const FString& Connection,const FString& Room,const FString& Match,double Now,FString& Challenge,int64& Epoch)
{
    if(Connection.IsEmpty()||!CanResume(Id,Room,Match,Now))return false;
    auto& S=Sessions.FindChecked(Id);
    if(!S.Candidate.IsEmpty()&&S.Candidate!=Connection&&Now<S.ChallengeUntil)return false;
    if(S.Candidate!=Connection||Now>=S.ChallengeUntil)
    {
        uint8 Bytes[32];if(RAND_bytes(Bytes,32)!=1)return false;
        S.Candidate=Connection;S.Nonce=BytesToHexLower(Bytes,32);S.ChallengeUntil=Now+DominoReconnect::ChallengeSeconds;
    }
    Epoch=S.Epoch;Challenge=Message(S);return true;
}
bool FDominoReconnectRegistry::Complete(const FString& Id,const FString& Connection,const FString& Signature,double Now)
{
    auto* S=Sessions.Find(Id);
    if(!S||!CanResume(Id,S->Room,S->Match,Now)||S->Candidate!=Connection||S->Nonce.IsEmpty()||Now>=S->ChallengeUntil||
        !DominoReconnect::Verify(S->PublicKey,Message(*S),Signature))return false;
    S->ActiveConnection=Connection;S->Epoch++;S->LastAction=0;S->ReservedUntil=0;S->Candidate.Empty();S->Nonce.Empty();return true;
}
bool FDominoReconnectRegistry::AcceptAction(const FString& Id,const FString& Connection,int64 Epoch,int64 Sequence,int64 Revision,int64 CurrentRevision)
{
    auto* S=Sessions.Find(Id);
    if(!S||S->ActiveConnection!=Connection||S->Epoch!=Epoch||Sequence<=S->LastAction||Sequence<=0||Revision!=CurrentRevision)return false;
    S->LastAction=Sequence;return true;
}
const FDominoReconnectRegistry::FSession* FDominoReconnectRegistry::ForConnection(const FString& Connection)const
{for(const auto& Pair:Sessions)if(!Connection.IsEmpty()&&Pair.Value.ActiveConnection==Connection)return &Pair.Value;return nullptr;}
