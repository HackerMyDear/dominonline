#pragma once
#include "CoreMinimal.h"
#include "DominonlineTournamentTypes.generated.h"
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentReward
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString Id;
 UPROPERTY(BlueprintReadOnly) FString CosmeticId;
 UPROPERTY(BlueprintReadOnly) FString CosmeticKey;
 UPROPERTY(BlueprintReadOnly) FString CosmeticName;
 UPROPERTY(BlueprintReadOnly) FString TitleKey;
 UPROPERTY(BlueprintReadOnly) FString BadgeKey;
 UPROPERTY(BlueprintReadOnly) int32 From=1;
 UPROPERTY(BlueprintReadOnly) int32 To=1;
 UPROPERTY(BlueprintReadOnly) int64 Coins=0;
 UPROPERTY(BlueprintReadOnly) int64 XP=0;
 FString Summary() const;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournament
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString Id;
 UPROPERTY(BlueprintReadOnly) FString Key;
 UPROPERTY(BlueprintReadOnly) FString Name;
 UPROPERTY(BlueprintReadOnly) FString Description;
 UPROPERTY(BlueprintReadOnly) FString Status;
 UPROPERTY(BlueprintReadOnly) FString Format;
 UPROPERTY(BlueprintReadOnly) FString TeamMode;
 UPROPERTY(BlueprintReadOnly) FString RegistrationStart;
 UPROPERTY(BlueprintReadOnly) FString RegistrationEnd;
 UPROPERTY(BlueprintReadOnly) FString StartAt;
 UPROPERTY(BlueprintReadOnly) FString RefundPolicy;
 UPROPERTY(BlueprintReadOnly) int32 MinimumLevel=1;
 UPROPERTY(BlueprintReadOnly) int32 MaximumLevel=0;
 UPROPERTY(BlueprintReadOnly) int32 MaxParticipants=2;
 UPROPERTY(BlueprintReadOnly) int32 ParticipantCount=0;
 UPROPERTY(BlueprintReadOnly) int64 EntryCost=0;
 UPROPERTY(BlueprintReadOnly) bool bVisible=true;
 UPROPERTY(BlueprintReadOnly) bool bAllowWithdrawal=true;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineTournamentReward> Rewards;
 UPROPERTY(BlueprintReadOnly) int32 BracketVersion=0;
 UPROPERTY(BlueprintReadOnly) FString ChampionParticipant;
 UPROPERTY(BlueprintReadOnly) FString ChampionTeam;
 UPROPERTY(BlueprintReadOnly) FString RewardStatus;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentParticipant
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString Id;
 UPROPERTY(BlueprintReadOnly) FString UserId;
 UPROPERTY(BlueprintReadOnly) FString Username;
 UPROPERTY(BlueprintReadOnly) FString DisplayName;
 UPROPERTY(BlueprintReadOnly) FString TeamId;
 UPROPERTY(BlueprintReadOnly) FString Status;
 UPROPERTY(BlueprintReadOnly) int32 Rank=0;
 UPROPERTY(BlueprintReadOnly) int32 PlacementFrom=0;
 UPROPERTY(BlueprintReadOnly) int32 PlacementTo=0;
 UPROPERTY(BlueprintReadOnly) int32 Wins=0;
 UPROPERTY(BlueprintReadOnly) int32 Losses=0;
 UPROPERTY(BlueprintReadOnly) int32 Seed=0;
 UPROPERTY(BlueprintReadOnly) int64 Score=0;
 UPROPERTY(BlueprintReadOnly) int64 FeePaid=0;
 UPROPERTY(BlueprintReadOnly) int64 RefundPaid=0;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentStanding:public FDominonlineTournamentParticipant { GENERATED_BODY() };
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentMatch
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString Id;
 UPROPERTY(BlueprintReadOnly) FString Status;
 UPROPERTY(BlueprintReadOnly) FString ParticipantA;
 UPROPERTY(BlueprintReadOnly) FString ParticipantB;
 UPROPERTY(BlueprintReadOnly) FString TeamA;
 UPROPERTY(BlueprintReadOnly) FString TeamB;
 UPROPERTY(BlueprintReadOnly) FString WinnerParticipant;
 UPROPERTY(BlueprintReadOnly) FString WinnerTeam;
 UPROPERTY(BlueprintReadOnly) int32 Round=1;
 UPROPERTY(BlueprintReadOnly) int32 Number=1;
 UPROPERTY(BlueprintReadOnly) FString GameSession;
 UPROPERTY(BlueprintReadOnly) FString Instance;
 UPROPERTY(BlueprintReadOnly) FString ResultReference;
 UPROPERTY(BlueprintReadOnly) FString Reason;
 UPROPERTY(BlueprintReadOnly) FString ScheduledAt;
 UPROPERTY(BlueprintReadOnly) bool bBye=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentRegistrationResult
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString TournamentId;
 UPROPERTY(BlueprintReadOnly) FString ParticipantId;
 UPROPERTY(BlueprintReadOnly) FString UserId;
 UPROPERTY(BlueprintReadOnly) FString RequestId;
 UPROPERTY(BlueprintReadOnly) FString Status;
 UPROPERTY(BlueprintReadOnly) int64 FeePaid=0;
 UPROPERTY(BlueprintReadOnly) int64 BalanceAfter=0;
 UPROPERTY(BlueprintReadOnly) int32 ParticipantCount=0;
 UPROPERTY(BlueprintReadOnly) bool bDuplicate=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentDetails
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FDominonlineTournament Tournament;
 UPROPERTY(BlueprintReadOnly) FDominonlineTournamentParticipant OwnRegistration;
 UPROPERTY(BlueprintReadOnly) bool bRegistered=false;
 UPROPERTY(BlueprintReadOnly) bool bMoreParticipants=false;
 UPROPERTY(BlueprintReadOnly) int32 Offset=0;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineTournamentStanding> Standings;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineTournamentMatch> Matches;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineTournamentReward> OwnRewards;
 UPROPERTY(BlueprintReadOnly) TMap<FString,FString> TeamNames;
 UPROPERTY(BlueprintReadOnly) TMap<FString,FString> ParticipantLabels;
 UPROPERTY(BlueprintReadOnly) TArray<FString> MatchAudit;
};
struct FDominonlineTournamentJoinIntent {FString Owner,Tournament,Request;};
namespace DominonlineTournamentProtocol
{
 DOMINONLINE_API bool ParseTournament(const TSharedPtr<class FJsonObject>& Object,FDominonlineTournament& Out);
 DOMINONLINE_API bool ParseList(const FString& Json,TArray<FDominonlineTournament>& Out,TArray<FString>& Formats,TArray<FString>& Modes,TArray<FString>& Refunds,bool& More);
 DOMINONLINE_API bool ParseDetails(const FString& Json,const FString& Tournament,const FString& Owner,FDominonlineTournamentDetails& Out);
 DOMINONLINE_API bool ParseReceipt(const FString& Json,const FDominonlineTournamentJoinIntent& Intent,FDominonlineTournamentRegistrationResult& Out);
 DOMINONLINE_API bool Status(const FString& Value);
 DOMINONLINE_API bool Format(const FString& Value);
 DOMINONLINE_API bool Eligible(const FDominonlineTournament& T,int32 Level,int64 Balance,const FDateTime& Now);
 DOMINONLINE_API bool BalanceAfter(int64 Balance,int64 Fee,int64& After);
 DOMINONLINE_API FString Date(const FString& UTC);
 DOMINONLINE_API FString SafeError(int32 Http,const FString& Json);
 DOMINONLINE_API FString Write(const TSharedRef<class FJsonObject>& Object);
 DOMINONLINE_API TSharedPtr<class FJsonObject> Object(const FString& Json);
 DOMINONLINE_API bool LoadIntent(const FString& Owner,FDominonlineTournamentJoinIntent& Out);
 DOMINONLINE_API bool SaveIntent(const FDominonlineTournamentJoinIntent& Intent);
 DOMINONLINE_API bool ClearIntent(const FString& Owner);
}
