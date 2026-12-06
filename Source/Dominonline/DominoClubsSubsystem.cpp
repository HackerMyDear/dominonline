#include "DominoClubsSubsystem.h"

#include "DominoClubsWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"

void UDominoClubsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UDominonlineAccountSubsystem>();
    Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &ThisClass::AccountChanged);
}

void UDominoClubsSubsystem::Deinitialize()
{
    Cancel();
    HideClubs();
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &ThisClass::AccountChanged);
    OnChanged.Clear();
    Account = nullptr;
    Super::Deinitialize();
}

bool UDominoClubsSubsystem::IsAvailable() const
{
    return Account && Account->IsReady() && !Account->IsOfflineGuest() && Account->HasSession();
}

void UDominoClubsSubsystem::AccountChanged(EDominonlineAuthState)
{
    const FString NewOwner = IsAvailable() ? Account->GetProfile().UserId : FString();
    if (NewOwner == Owner) return;
    Cancel();
    Owner = NewOwner;
    Home = {}; Memories = {}; List.Reset(); Message.Empty();
    if (Owner.IsEmpty()) HideClubs();
    OnChanged.Broadcast();
}

void UDominoClubsSubsystem::ShowClubs()
{
    if (!GetGameInstance()) return;
    if (!Sheet) Sheet = CreateWidget<UDominoClubsWidget>(GetGameInstance(), UDominoClubsWidget::StaticClass());
    if (!Sheet) return;
    Sheet->Configure(this);
    if (!Sheet->IsInViewport()) Sheet->AddToViewport(180);
    Message.Empty();
    Refresh();
}

void UDominoClubsSubsystem::HideClubs()
{
    if (Sheet) Sheet->RemoveFromParent();
    Sheet = nullptr;
}

void UDominoClubsSubsystem::Cancel()
{
    ++Generation;
    if (Request.IsValid()) { Request->OnProcessRequestComplete().Unbind(); Request->CancelRequest(); Request.Reset(); }
    bBusy = false;
}

void UDominoClubsSubsystem::Send(EDominonlineAccountRequest Kind, const FString& Body, TFunction<void(const FDominonlineHttpResult&)> Done)
{
    if (!IsAvailable())
    {
        Message = DominoClubsProtocol::ErrorMessage(TEXT("club_auth_required"));
        OnChanged.Broadcast();
        return;
    }
    if (bBusy) return;
    const uint64 Stamp = Generation;
    const TWeakObjectPtr<UDominoClubsSubsystem> Weak(this);
    bBusy = true;
    OnChanged.Broadcast();
    Request = Account->SendClubRequest(Kind, Body, [Weak, Stamp, Complete = MoveTemp(Done)](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->Request.Reset();
        Weak->bBusy = false;
        Complete(Result);
        Weak->OnChanged.Broadcast();
    });
    // A refusing bridge completes synchronously, which already cleared the busy flag.
}

void UDominoClubsSubsystem::ApplyHome(const FString& Json)
{
    FDominoClubHome Parsed;
    if (DominoClubsProtocol::ParseHome(Json, Parsed)) Home = MoveTemp(Parsed);
    else Message = DominoClubsProtocol::ErrorMessage(DominoClubsProtocol::ErrorCode(Json));
}

void UDominoClubsSubsystem::ApplyList(const FString& Json)
{
    TArray<FDominoClubCard> Parsed;
    if (DominoClubsProtocol::ParseList(Json, Parsed)) List = MoveTemp(Parsed);
    else Message = DominoClubsProtocol::ErrorMessage(DominoClubsProtocol::ErrorCode(Json));
}

void UDominoClubsSubsystem::Refresh()
{
    Send(EDominonlineAccountRequest::ClubHome, TEXT("{}"), [this](const FDominonlineHttpResult& R)
    {
        if (R.bConnected && R.Status == 200) ApplyHome(R.Json);
        else Message = DominoClubsProtocol::ErrorMessage(FString());
    });
}

void UDominoClubsSubsystem::LoadMemories()
{
    Send(EDominonlineAccountRequest::ClubMemories, TEXT("{}"), [this](const FDominonlineHttpResult& R)
    {
        FDominoClubMemories Parsed;
        if (R.bConnected && R.Status == 200 && DominoClubsProtocol::ParseMemories(R.Json, Parsed)) Memories = MoveTemp(Parsed);
        else Message = DominoClubsProtocol::ErrorMessage(DominoClubsProtocol::ErrorCode(R.Json));
    });
}

void UDominoClubsSubsystem::LoadList(const FString& City, const FString& Search)
{
    ListCity = City; ListSearch = Search;
    Send(EDominonlineAccountRequest::ClubList, DominoClubsProtocol::ListBody(City, Search), [this](const FDominonlineHttpResult& R)
    {
        if (R.bConnected && R.Status == 200) ApplyList(R.Json);
        else Message = DominoClubsProtocol::ErrorMessage(FString());
    });
}

void UDominoClubsSubsystem::Mutate(EDominonlineAccountRequest Kind, const FString& Body, const FString& SuccessMessage)
{
    Send(Kind, Body, [this, SuccessMessage](const FDominonlineHttpResult& R)
    {
        const FString Code = DominoClubsProtocol::ErrorCode(R.Json);
        if (!R.bConnected || R.Status < 200 || R.Status >= 300 || !Code.IsEmpty())
        {
            Message = DominoClubsProtocol::ErrorMessage(Code);
            return;
        }
        Message = SuccessMessage;
        // Send() has already released the busy flag, so the home refresh can chain directly.
        Refresh();
    });
}

void UDominoClubsSubsystem::Create(const FString& Name, const FString& City, int32 Emblem, int32 Color, int32 Motto)
{
    if (!DominoClubsProtocol::IsValidName(Name))
    {
        Message = DominoClubsProtocol::ErrorMessage(TEXT("club_name_invalid"));
        OnChanged.Broadcast();
        return;
    }
    Mutate(EDominonlineAccountRequest::ClubCreate, DominoClubsProtocol::CreateBody(Name, City, Emblem, Color, Motto),
        TEXT("Your club is open. Invite your neighbours!"));
}

void UDominoClubsSubsystem::Join(const FString& ClubId)
{
    Mutate(EDominonlineAccountRequest::ClubJoin, DominoClubsProtocol::IdBody(TEXT("p_club_id"), ClubId), TEXT("Welcome to the club!"));
}

void UDominoClubsSubsystem::Leave()
{
    Mutate(EDominonlineAccountRequest::ClubLeave, TEXT("{}"), TEXT("You left the club."));
}

void UDominoClubsSubsystem::Kick(const FString& UserId)
{
    Mutate(EDominonlineAccountRequest::ClubKick, DominoClubsProtocol::IdBody(TEXT("p_user_id"), UserId), TEXT("Member removed."));
}
