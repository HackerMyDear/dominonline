#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoClubsTypes.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominoClubsSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominoClubsChanged);

/** Məhəllə klubları: my club, the weekly club war table, create/join/leave/kick. */
UCLASS()
class DOMINONLINE_API UDominoClubsSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;

    UFUNCTION(BlueprintCallable) void ShowClubs();
    UFUNCTION(BlueprintCallable) void HideClubs();
    /** Signed-in, non-guest account with a live session. */
    bool IsAvailable() const;
    bool IsBusy() const { return bBusy; }
    const FDominoClubHome& GetHome() const { return Home; }
    const TArray<FDominoClubCard>& GetList() const { return List; }
    const FString& GetMessage() const { return Message; }
    const FString& GetListCity() const { return ListCity; }

    void Refresh();
    void LoadList(const FString& City, const FString& Search = FString());
    void Create(const FString& Name, const FString& City, int32 Emblem, int32 Color, int32 Motto);
    void Join(const FString& ClubId);
    void Leave();
    void Kick(const FString& UserId);
    /** "Kafe xatırlayır": loads the club souvenirs. */
    void LoadMemories();
    const FDominoClubMemories& GetMemories() const { return Memories; }
    void ClearMessage() { Message.Empty(); OnChanged.Broadcast(); }

    UPROPERTY(BlueprintAssignable) FDominoClubsChanged OnChanged;

#if WITH_DEV_AUTOMATION_TESTS
    void SetStateForTest(const FDominoClubHome& InHome, const TArray<FDominoClubCard>& InList) { Home = InHome; List = InList; OnChanged.Broadcast(); }
    /** Applies a server reply exactly as a completed request would. */
    void ApplyHomeForTest(const FString& Json) { ApplyHome(Json); }
    void ApplyListForTest(const FString& Json) { ApplyList(Json); }
    void ApplyMemoriesForTest(const FString& Json) { DominoClubsProtocol::ParseMemories(Json, Memories); OnChanged.Broadcast(); }
#endif
private:
    UPROPERTY(Transient) TObjectPtr<class UDominonlineAccountSubsystem> Account;
    UPROPERTY(Transient) TObjectPtr<class UDominoClubsWidget> Sheet;
    TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Request;
    FDominoClubHome Home;
    FDominoClubMemories Memories;
    TArray<FDominoClubCard> List;
    FString Message;
    FString Owner;
    FString ListCity;
    FString ListSearch;
    uint64 Generation = 0;
    bool bBusy = false;
    void Send(EDominonlineAccountRequest Kind, const FString& Body, TFunction<void(const FDominonlineHttpResult&)> Done);
    void Cancel();
    void ApplyHome(const FString& Json);
    void ApplyList(const FString& Json);
    /** Mutations: success -> message + refresh home; error -> server message. */
    void Mutate(EDominonlineAccountRequest Kind, const FString& Body, const FString& SuccessMessage);
    UFUNCTION() void AccountChanged(EDominonlineAuthState State);
};
