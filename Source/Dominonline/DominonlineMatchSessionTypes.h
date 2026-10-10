#pragma once
#include "CoreMinimal.h"
#include "DominonlineTournamentMatchTypes.h"

struct DOMINONLINE_API FDomSessionPlayer
{
 FString UserId,ParticipantId,TeamId,Status; int32 Seat=INDEX_NONE,Team=INDEX_NONE;
};
struct DOMINONLINE_API FDomMatchSession
{
 FString Id,MatchId,TournamentId,Status,Host,Build,Heartbeat; int32 Port=0,Expected=0,Connected=0,Protocol=0;
 bool Joinable() const;
};
/** Memory only. Never serialize a join credential to disk or diagnostic output. */
struct DOMINONLINE_API FDomJoinAuthorization
{
 FString SessionId,UserId,Host,Token,Build,EncryptionReference,EncryptionKey; FDateTime Expiry; int32 Port=0,Seat=INDEX_NONE,Team=INDEX_NONE,Protocol=0;
 FString TravelUrl() const;
};
struct DOMINONLINE_API FDomServerStartup
{
 bool Requested=false; FString TournamentId,MatchId,SessionId,InstanceId,Nonce,Host; int32 Port=0;
};
namespace DomSessionProtocol
{
 inline constexpr int32 Version=2;
 inline constexpr const TCHAR* Build=TEXT("dominonline-2");
 DOMINONLINE_API bool EncryptionReference(const FString& Value,const FString& SessionId);
 DOMINONLINE_API bool Startup(const TCHAR* CommandLine,FDomServerStartup& Out);
 DOMINONLINE_API bool Session(const TSharedPtr<FJsonObject>& O,FDomMatchSession& Out);
 DOMINONLINE_API bool Player(const TSharedPtr<FJsonObject>& O,FDomSessionPlayer& Out);
 DOMINONLINE_API bool Join(const FString& Json,const FString& ExpectedSession,const FString& ExpectedUser,FDomJoinAuthorization& Out);
 DOMINONLINE_API bool Token(const FString& Value);
 DOMINONLINE_API bool Host(const FString& Value);
 DOMINONLINE_API FString StateLabel(const FString& Status);
 /** Stock UE logs travel/login URLs in these categories. Lock them down before constructing any credential URL. */
 DOMINONLINE_API void ProtectTravelLogs();
}
