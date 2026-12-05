#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardTypes.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
#include "Dom/JsonObject.h"
void UDominonlineTournamentSubsystem::Initialize(FSubsystemCollectionBase& C)
{C.InitializeDependency<UDominonlineAccountSubsystem>();Super::Initialize(C);Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineTournamentSubsystem::HandleAccount);Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineTournamentSubsystem::HandleProfileRefreshed);if(Account->IsReady())HandleAccount(Account->GetAuthState());}
void UDominonlineTournamentSubsystem::Deinitialize(){Cancel();Hide();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineTournamentSubsystem::HandleAccount);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineTournamentSubsystem::HandleProfileRefreshed);}OnTournamentChanged.Clear();Super::Deinitialize();}
void UDominonlineTournamentSubsystem::Cancel(){++Generation;if(Request){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request.Reset();}bBusy=false;}
void UDominonlineTournamentSubsystem::Notify(const FString& T){Message=T;OnTournamentChanged.Broadcast();}
bool UDominonlineTournamentSubsystem::CanRequest() const{return Account&&Account->IsReady()&&!Account->IsBusy()&&!bBusy;}
bool UDominonlineTournamentSubsystem::CanAdmin() const{return CanRequest()&&Account->CanOpenAdminPanel();}
bool UDominonlineTournamentSubsystem::CanJoin() const{return CanRequest()&&(Details.Tournament.TeamMode==TEXT("solo_1v1")||DominonlineWeeklyCupProtocol::IsWeeklyCupKey(Details.Tournament.Key))&&!HasPendingJoin()&&!Details.bRegistered&&DominonlineTournamentProtocol::Eligible(Details.Tournament,Account->GetProfile().Level,Account->GetProfile().Coins,FDateTime::UtcNow());}
void UDominonlineTournamentSubsystem::Send(EDominonlineAccountRequest K,const FString& Body,FDominonlineHttpCompletion Completion)
{Cancel();const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineTournamentSubsystem> Weak(this);bBusy=true;OnTournamentChanged.Broadcast();Request=Account->SendTournamentRequest(K,Body,[Weak,Stamp,C=MoveTemp(Completion)](const auto& R){if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* S=Weak.Get();S->Request.Reset();S->bBusy=false;C(R);});}
void UDominonlineTournamentSubsystem::FetchList(bool AdminView,int32 InOffset)
{
 if(!CanRequest())return;if(AdminView&&!CanAdmin()){Notify(TEXT("Admin rolu təsdiqlənməyib."));return;}bAdminList=AdminView;Offset=FMath::Max(0,InOffset);auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("list_offset"),Offset);O->SetBoolField(TEXT("admin_view"),AdminView);
 Send(EDominonlineAccountRequest::TournamentList,DominonlineTournamentProtocol::Write(O),[this](const auto& R){TArray<FDominonlineTournament> Rows;TArray<FString> F,M,P;bool More=false;if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}if(!DominonlineTournamentProtocol::ParseList(R.Json,Rows,F,M,P,More)){Notify(TEXT("Turnir siyahısı təsdiqlənmədi."));return;}Tournaments=MoveTemp(Rows);Formats=MoveTemp(F);Modes=MoveTemp(M);Refunds=MoveTemp(P);bMore=More;FDominonlineWeeklyCup Cup;if(DominonlineWeeklyCupProtocol::ParseFromList(R.Json,Cup))WeeklyCup=MoveTemp(Cup);Notify();});
}
void UDominonlineTournamentSubsystem::FetchDetails(const FString& Id,int32 Page)
{
 if(!CanRequest()||!DominonlineRewardProtocol::ValidId(Id))return;SelectedId=Id;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Id);O->SetNumberField(TEXT("page_offset"),FMath::Max(0,Page));const FString Own=Account->GetProfile().UserId;
 Send(EDominonlineAccountRequest::TournamentDetails,DominonlineTournamentProtocol::Write(O),[this,Id,Own](const auto& R){FDominonlineTournamentDetails D;if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}if(!DominonlineTournamentProtocol::ParseDetails(R.Json,Id,Own,D)){Notify(TEXT("Turnir məlumatları təsdiqlənmədi."));return;}const bool RefreshProfile=D.Tournament.BracketVersion==2&&!D.OwnRewards.IsEmpty()&&(Details.Tournament.Id!=D.Tournament.Id||Details.OwnRewards.Num()!=D.OwnRewards.Num());Details=MoveTemp(D);Notify();if(RefreshProfile)Account->RefreshOwnProfileSilently();});
}
void UDominonlineTournamentSubsystem::Join()
{
 if(!CanJoin())return;Pending={Account->GetProfile().UserId,Details.Tournament.Id,FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens)};
 if(!DominonlineTournamentProtocol::SaveIntent(Pending)){Pending={};Notify(TEXT("Sorğu saxlanmadı; Coin xərclənmədi."));return;}RetryJoin();
}
void UDominonlineTournamentSubsystem::RetryJoin()
{
 if(!CanRequest()||Pending.Request.IsEmpty()||Pending.Owner!=Account->GetProfile().UserId)return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Pending.Tournament);O->SetStringField(TEXT("request_id"),Pending.Request);const auto Intent=Pending;
 Send(EDominonlineAccountRequest::TournamentJoin,DominonlineTournamentProtocol::Write(O),[this,Intent](const auto& R){
  if(!R.bConnected||R.Status<200||R.Status>=300){if(R.bConnected&&R.Status>=400&&R.Status<500&&R.Status!=408&&R.Status!=429){if(DominonlineTournamentProtocol::ClearIntent(Intent.Owner))Pending={};else bIntentBlocked=true;}Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}
  FDominonlineTournamentRegistrationResult Parsed;if(!DominonlineTournamentProtocol::ParseReceipt(R.Json,Intent,Parsed)){Notify(TEXT("Qeydiyyat cavabı təsdiqlənmədi. Eyni sorğunu təkrar yoxlayın."));return;}Receipt=MoveTemp(Parsed);SelectedId=Receipt.TournamentId;
  if(DominonlineTournamentProtocol::ClearIntent(Intent.Owner))Pending={};else bIntentBlocked=true;
  const bool Cup=Receipt.TournamentId.Equals(WeeklyCup.Next.TournamentId,ESearchCase::IgnoreCase);
  if(Cup){WeeklyCup.Next.MyState=TEXT("registered_solo");WeeklyCup.Next.ParticipantCount=FMath::Max(WeeklyCup.Next.ParticipantCount,Receipt.ParticipantCount);}
  bRefreshDetails=true;Notify(Cup?DominoText::String(TEXT("You are in the tea cup.")):TEXT("Qeydiyyat tamamlandı."));Account->RefreshOwnProfileSilently();
 });
}
void UDominonlineTournamentSubsystem::Withdraw()
{
 if(!CanRequest()||!Details.bRegistered)return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Details.Tournament.Id);
 Send(EDominonlineAccountRequest::TournamentWithdraw,DominonlineTournamentProtocol::Write(O),[this](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}bRefreshDetails=true;Notify(TEXT("Turnirdən çıxış təsdiqləndi."));Account->RefreshOwnProfileSilently();});
}
bool UDominonlineTournamentSubsystem::CanJoinWeeklyCup() const{return CanRequest()&&!HasPendingJoin()&&DominonlineWeeklyCupProtocol::CanJoin(WeeklyCup,FDateTime::UtcNow());}
bool UDominonlineTournamentSubsystem::CanLeaveWeeklyCup() const{return CanRequest()&&DominonlineWeeklyCupProtocol::CanLeave(WeeklyCup,FDateTime::UtcNow());}
bool UDominonlineTournamentSubsystem::ShouldHighlightWeeklyCup() const{return DominonlineWeeklyCupProtocol::ShouldHighlight(WeeklyCup,FDateTime::UtcNow());}
FString UDominonlineTournamentSubsystem::GetWeeklyCupHeadline() const{return DominonlineWeeklyCupProtocol::Headline(WeeklyCup,FDateTime::UtcNow());}
FString UDominonlineTournamentSubsystem::GetWeeklyCupStateLine() const{const auto* C=DominonlineWeeklyCupProtocol::Featured(WeeklyCup);return C?DominonlineWeeklyCupProtocol::StateLine(*C,FDateTime::UtcNow()):FString();}
void UDominonlineTournamentSubsystem::JoinWeeklyCup()
{
 // Same durable intent + idempotent request id as Join(); the server routes a weekly cup to its free solo entry.
 if(!CanJoinWeeklyCup())return;Pending={Account->GetProfile().UserId,WeeklyCup.Next.TournamentId,FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens)};
 if(!DominonlineTournamentProtocol::SaveIntent(Pending)){Pending={};Notify(TEXT("Sorğu saxlanmadı; Coin xərclənmədi."));return;}RetryJoin();
}
void UDominonlineTournamentSubsystem::LeaveWeeklyCup()
{
 if(!CanLeaveWeeklyCup())return;const FString Id=WeeklyCup.Next.TournamentId;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Id);
 Send(EDominonlineAccountRequest::TournamentWithdraw,DominonlineTournamentProtocol::Write(O),[this,Id](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}
  if(WeeklyCup.Next.TournamentId==Id){WeeklyCup.Next.MyState=TEXT("none");WeeklyCup.Next.ParticipantCount=FMath::Max(0,WeeklyCup.Next.ParticipantCount-1);}
  if(Details.Tournament.Id==Id)bRefreshDetails=true;Notify(DominoText::String(TEXT("You left the tea cup. You can come back until the draw.")));});
}
void UDominonlineTournamentSubsystem::AdminAction(const FString& Action,const FString& Payload)
{
 if(!CanAdmin()){Notify(TEXT("Bu əməliyyat üçün təsdiqlənmiş Admin rolu tələb olunur."));return;}
 auto P=DominonlineTournamentProtocol::Object(Payload);if(!P){Notify(TEXT("Formanı yoxlayın."));return;}auto O=MakeShared<FJsonObject>();if(Action==TEXT("create")){O->SetField(TEXT("tournament_id"),MakeShared<FJsonValueNull>());Details={};SelectedId.Empty();}else O->SetStringField(TEXT("tournament_id"),Details.Tournament.Id);O->SetStringField(TEXT("action"),Action);O->SetObjectField(TEXT("payload"),P.ToSharedRef());
 Send(EDominonlineAccountRequest::TournamentAdmin,DominonlineTournamentProtocol::Write(O),[this](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}FDominonlineTournament T;if(!DominonlineTournamentProtocol::ParseTournament(DominonlineTournamentProtocol::Object(R.Json),T)){Notify(TEXT("Admin cavabı təsdiqlənmədi."));return;}Details.Tournament=MoveTemp(T);FetchDetails(Details.Tournament.Id);});
}
void UDominonlineTournamentSubsystem::FinalizeRewards()
{if(!CanAdmin())return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Details.Tournament.Id);Send(Details.Tournament.BracketVersion==2?EDominonlineAccountRequest::TournamentRewardRetry:EDominonlineAccountRequest::TournamentFinalize,DominonlineTournamentProtocol::Write(O),[this](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}const auto O=DominonlineTournamentProtocol::Object(R.Json);FString Id;if(!O||!O->TryGetStringField(TEXT("tournament_id"),Id)||!Id.Equals(Details.Tournament.Id,ESearchCase::IgnoreCase)){Notify(TEXT("Mükafat cavabı təsdiqlənmədi."));return;}FetchDetails(Details.Tournament.Id);});}
void UDominonlineTournamentSubsystem::GenerateBracket()
{if(!CanAdmin())return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Details.Tournament.Id);Send(EDominonlineAccountRequest::TournamentGenerate,DominonlineTournamentProtocol::Write(O),[this](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}FetchDetails(Details.Tournament.Id);});}
void UDominonlineTournamentSubsystem::ReportDispute(const FString& MatchId,const FString& Reason)
{if(!CanAdmin()||Reason.TrimStartAndEnd().Len()<10||Reason.Len()>1000)return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_match_id"),MatchId);O->SetStringField(TEXT("reason"),Reason.TrimStartAndEnd());Send(EDominonlineAccountRequest::TournamentDispute,DominonlineTournamentProtocol::Write(O),[this](const auto& R){if(!R.bConnected||R.Status<200||R.Status>=300){Notify(DominonlineTournamentProtocol::SafeError(R.Status,R.Json));return;}FetchDetails(Details.Tournament.Id);});}
FDominonlineTournamentGameContext UDominonlineTournamentSubsystem::GetNextMatchContext() const
{if(const auto* M=DominonlineTournamentMatchProtocol::NextMatch(Details))return DominonlineTournamentMatchProtocol::Context(Details.Tournament,*M);return {};}
void UDominonlineTournamentSubsystem::RequestAssignedMatchLaunch()
{if(!CanRequest())return;auto C=GetNextMatchContext();if(!C.IsValid()||!OnTournamentMatchLaunchRequested.IsBound()){Notify(TEXT("Oyun serverinin təyinatı gözlənilir."));return;}OnTournamentMatchLaunchRequested.Broadcast(C);Notify(TEXT("Oyun serverinə qoşulma gözlənilir."));}
void UDominonlineTournamentSubsystem::HandleAccount(EDominonlineAuthState State)
{
 if(!Account||!Account->HasSession()||State==EDominonlineAuthState::Unauthenticated){Cancel();Hide();Tournaments.Empty();Details={};Receipt={};Pending={};WeeklyCup={};Owner.Empty();SelectedId.Empty();Formats.Empty();Modes.Empty();Refunds.Empty();bIntentBlocked=false;bRefreshDetails=false;Notify();return;}
 if(!Account->IsReady()){if(bBusy){Cancel();bRefreshDetails=!SelectedId.IsEmpty();Notify(TEXT("Sessiya dəyişdi. Nəticəni yeniləyib yoxlayın."));}return;}
 const FString Id=Account->GetProfile().UserId;if(Owner!=Id){Cancel();Owner=Id;bIntentBlocked=!DominonlineTournamentProtocol::LoadIntent(Id,Pending);}
 HandleProfileRefreshed();
}
void UDominonlineTournamentSubsystem::HandleProfileRefreshed()
{
 if (CanRequest() && bRefreshDetails && !SelectedId.IsEmpty())
 {
  bRefreshDetails = false;
  FetchDetails(SelectedId);
 }
 else if (CanRequest() && Tournaments.IsEmpty()) FetchList(bAdminList && Account->CanOpenAdminPanel(), Offset);
 else OnTournamentChanged.Broadcast();
}
void UDominonlineTournamentSubsystem::Show(bool AdminView)
{if(!Account||!Account->IsReady()||(AdminView&&!Account->CanOpenAdminPanel())||!GetWorld())return;if(!Presentation)Presentation=CreateWidget<UDominonlineTournamentWidget>(GetGameInstance(),UDominonlineTournamentWidget::StaticClass());Presentation->Configure(AdminView);if(!Presentation->IsInViewport())Presentation->AddToViewport(180);if(CanRequest())FetchList(AdminView);}
void UDominonlineTournamentSubsystem::Hide(){if(Presentation)Presentation->RemoveFromParent();Presentation=nullptr;}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineTournamentSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* In){Cancel();Hide();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineTournamentSubsystem::HandleAccount);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineTournamentSubsystem::HandleProfileRefreshed);}Account=In;Owner.Empty();Tournaments.Empty();Details={};Receipt={};Pending={};bIntentBlocked=false;bRefreshDetails=false;Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineTournamentSubsystem::HandleAccount);Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineTournamentSubsystem::HandleProfileRefreshed);if(Account->IsReady())HandleAccount(Account->GetAuthState());}
#endif
