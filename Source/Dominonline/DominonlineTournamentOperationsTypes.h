#pragma once
#include "CoreMinimal.h"
struct FDomTournamentMember{FString UserId,Username,DisplayName;bool Captain=false,CheckedIn=false;};
struct FDomTournamentTeam{FString Id,Name,Status,CaptainId;TArray<FDomTournamentMember> Members;int32 CheckedInCount=0;bool IsCaptain(const FString& ForUser)const{return CaptainId==ForUser;}bool CanTransfer(const FString& ForUser)const{return IsCaptain(ForUser)&&Members.Num()==2&&(Status==TEXT("forming")||Status==TEXT("ready")||Status==TEXT("registered"));}bool CanRegister(const FString& ForUser)const{return IsCaptain(ForUser)&&Status==TEXT("ready")&&Members.Num()==2;}};
struct FDomTournamentInvite{FString Id,TeamId,Inviter,Invitee,TeamName,Username,Status,ExpiresAt;bool Incoming(const FString& ForUser)const{return Invitee==ForUser&&Status==TEXT("pending");}};
struct FDomTournamentScheduledMatch{FString SessionStatus,SessionId,Heartbeat;int32 Connected=0;FString Id,State,ScheduledAt,OpensAt,DeadlineAt,GraceAt;int32 Round=0,Number=0,ReadyCount=0,RequiredPlayers=0,TeamReadyCount=0,Revision=0;bool PlayerReady=false,CanMarkReady=false,CanLaunch=false;};
struct FDomTournamentNotification{FString Id,UserId,Type,Title,Body,ReferenceType,ReferenceId,TournamentId,CreatedAt;bool Read=false;};
struct FDomTournamentOperations{FString TournamentId,TeamMode,FeePolicy,CheckInState,CheckInOpensAt,CheckInClosesAt,NoShowPolicy,ServerTime;bool Enabled=false,CheckInRequired=false;int64 EntryFee=0;FDomTournamentTeam OwnTeam;TArray<FDomTournamentTeam> Teams;TArray<FDomTournamentInvite> Invitations;TArray<FDomTournamentScheduledMatch> Matches;};
namespace DominonlineTournamentOperationsProtocol{
 DOMINONLINE_API bool Team(const TSharedPtr<class FJsonObject>& Object,FDomTournamentTeam& Out);
 DOMINONLINE_API bool Parse(const FString& Json,const FString& Tournament,const FString& User,FDomTournamentOperations& Out);
 DOMINONLINE_API bool Notifications(const FString& Json,const FString& User,TArray<FDomTournamentNotification>& Out,int32& Unread,bool& More);
 DOMINONLINE_API int64 SecondsUntil(const FString& Date,const FDateTime& Now);
 DOMINONLINE_API FString NotificationLabel(const FString& Type);
 DOMINONLINE_API FString StateLabel(const FString& State);
}
