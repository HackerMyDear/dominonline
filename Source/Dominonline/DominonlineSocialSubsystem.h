#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "DominoQuickReactionRules.h"
#include "DominonlineSocialTypes.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineSocialSubsystem.generated.h"

struct FDominoSocialBubble
{
    FString Caption;
    double Until = 0;
    uint8 ReactionId = 0;
    bool bGift = false;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineSocialChanged);

/** Friends list, room invites and table gifts. Codex owns this file (CODEX_SOCIAL_PROMPT.md). */
UCLASS()
class DOMINONLINE_API UDominonlineSocialSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	void Initialize(FSubsystemCollectionBase& Collection) override;
	void Deinitialize() override;
	/** Opens the friends sheet. Called from the main menu FRIENDS panel ("Dostlarım"). */
	UFUNCTION(BlueprintCallable) void ShowFriends();
	void HideFriends();
	bool IsAvailable() const;
	bool IsBusy() const { return bSocialBusy; }
	bool CanInvite() const;
	const TArray<FDominonlineSocialFriend>& GetFriends() const { return Friends; }
	const TArray<FDominonlineSocialInvite>& GetInvites() const { return Invites; }
	const FString& GetMessage() const { return SocialMessage; }
	void RefreshFriends();
	void AddFriend(const FString& DisplayName);
	void RespondFriend(const FString& Id, bool Accept);
	void RemoveFriend(const FString& Id);
	void InviteFriend(const FString& FriendUserId);
	void AcceptInvite(const FString& Id);
	UPROPERTY(BlueprintAssignable) FDominonlineSocialChanged OnChanged;
	bool SendReaction(uint8 Id);
	void ReceiveReaction(int32 Seat, uint8 Id);
	bool AreReactionsHidden() const { return bHideReactions; }
	void SetReactionsHidden(bool bHidden);
	void MuteSeat(int32 Seat);
	bool IsSeatMuted(int32 Seat) const { return Seat >= 0 && Seat < 4 && MutedSeats[Seat]; }
	const FDominoSocialBubble* GetBubble(int32 Seat) const;
	double GetReactionCooldown() const { return FMath::Max(0., NextReaction - FPlatformTime::Seconds()); }
	static const TCHAR* ReactionText(uint8 Id);
	void ObservePresentation();
	bool CanGiftSeat(int32 Seat) const;
	void SendTableGift(int32 Seat, const FString& Item);
	void RetryPendingTableGift();
	bool HasPendingTableGift() const { return !PendingGift.Request.IsEmpty(); }
	void ReceiveTableGift(int32 From, int32 To, const FString& Item, const FString& Receipt);
	void FillCloudPresentation(struct FDominoPresentationState& State) const;

private:
	void InitializeFriends(FSubsystemCollectionBase& Collection);
	void DeinitializeFriends();
	void TickFriends();
	void CancelSocialRequests();
	void FetchInvites();
	bool CanShowInvites() const;
	void Notify(const FString& Message = FString());
	void SendSocial(EDominonlineAccountRequest Kind, const TSharedRef<class FJsonObject>& Body, FDominonlineHttpCompletion Completion);
	UFUNCTION() void AccountChanged(EDominonlineAuthState State);
	void AppBackgrounded();
	void AppForegrounded();
	void LoadPendingGift();
	bool SavePendingGift(const FDominonlineTableGiftIntent& Intent);
	bool ClearPendingGift();
	bool AcknowledgeGift(const FString& Receipt, const FString& Match, const FString& From, const FString& To, const FString& Item);
	FDominonlineTableGiftIntent PendingGift;
	FString PendingGiftReceipt;
	bool bGiftIntentBlocked = false, bCloudGiftsEnabled = false;
	FString CloudSocialMatch, CloudUsers[4], CloudGiftKeys[4];
	TSet<FString> SeenGiftReceipts;
	UPROPERTY(Transient) TObjectPtr<class UDominonlineAccountSubsystem> Account;
	UPROPERTY(Transient) TObjectPtr<class UDominonlineSocialWidget> FriendsSheet;
	UPROPERTY(Transient) TObjectPtr<class UDominonlineSocialInviteWidget> InviteBanner;
	TArray<FDominonlineSocialFriend> Friends;
	TArray<FDominonlineSocialInvite> Invites;
	FString SocialOwner, SocialMessage;
	uint64 SocialGeneration = 0;
	TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> SocialRequest, PresenceRequest, InviteRequest;
	FDelegateHandle BackgroundHandle, ForegroundHandle;
	double NextPresence = 0, NextInvites = 0;
	bool bSocialBusy = false, bPresenceBusy = false, bInvitesBusy = false, bAppActive = true;
	bool Pulse(float DeltaSeconds);
	void HandleSocialFrame(const TSharedPtr<class FJsonObject>& Frame);
	void ResetMatchScope();
	void PlayCupTap();
	FTSTicker::FDelegateHandle Ticker;
	FDelegateHandle TransportHandle;
	UPROPERTY(Transient) TObjectPtr<class UDominoTransportSubsystem> Transport;
	UPROPERTY(Transient) TObjectPtr<class USoundWaveProcedural> CupSound;
	TWeakObjectPtr<UWorld> MatchWorld;
	FString MatchScope;
	FDominoSocialBubble Bubbles[4];
	DominoQuickReaction::BotObservation BotObservations[4];
	bool MutedSeats[4] = {};
	bool bHideReactions = false;
	double NextReaction = 0;
	int32 ObservedPass = 0, ObservedTurn = INDEX_NONE, ObservedResult = 0;
	bool bObserved = false;
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoSocialGiftTestAccessor;
#endif
};
