#include "DominonlineTournamentWidget.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominoPresentationStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"
#include "Dom/JsonObject.h"
#include "Components/Border.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
namespace DominonlineTournamentUI
{
 const FLinearColor Walnut=DominoPresentationStyle::Walnut,Gold=DominoPresentationStyle::AntiqueGold,Ivory=DominoPresentationStyle::Ivory;
 FString StatusName(const FString& S){if(S==TEXT("draft"))return TEXT("Qaralama");if(S==TEXT("registration_open"))return TEXT("Qeydiyyat açıqdır");if(S==TEXT("registration_closed"))return TEXT("Qeydiyyat bağlanıb");if(S==TEXT("in_progress"))return TEXT("Davam edir");if(S==TEXT("completed"))return TEXT("Tamamlanıb");return TEXT("Ləğv edilib");}
 FString FormatName(const FString& F){return F==TEXT("league")?TEXT("Liqa · xal sistemi"):TEXT("Tək eliminasiya");}
 FString Coin(int64 N){return FString::Printf(TEXT("%lld Coin"),static_cast<long long>(N));}
 FString OptionName(const FString& Key,const FString& V){if(Key==TEXT("format"))return FormatName(V);if(Key==TEXT("team_mode"))return V==TEXT("team_2v2")?TEXT("Komanda 2v2"):TEXT("Solo 1v1");if(Key==TEXT("team_entry_fee_policy"))return V==TEXT("per_team")?TEXT("Yalnız kapitan ödəyir"):TEXT("Hər oyunçu ödəyir");if(Key==TEXT("is_visible")||Key==TEXT("allow_withdrawal")||Key==TEXT("check_in_required"))return V==TEXT("true")?TEXT("Bəli"):TEXT("Xeyr");if(Key==TEXT("refund_policy")){if(V==TEXT("full_before_close"))return TEXT("Qeydiyyat bağlanmadan tam geri ödəniş");if(V==TEXT("admin_only"))return TEXT("Yalnız Admin əməliyyatı");return TEXT("Geri ödəniş yoxdur");}return V;}
 FString ParticipantStatus(const FString& S){if(S==TEXT("registered"))return TEXT("Qeydiyyatlı");if(S==TEXT("checked_in"))return TEXT("İştirak təsdiqlənib");if(S==TEXT("active"))return TEXT("Aktiv");if(S==TEXT("eliminated"))return TEXT("Məğlub olub");if(S==TEXT("disqualified"))return TEXT("Diskvalifikasiya");return TEXT("Qeydiyyatdan çıxıb");}
 bool UnsignedNumber(const FString& V){if(V.IsEmpty()||V.Len()>19)return false;int64 N=0;for(TCHAR C:V){if(C<'0'||C>'9'||N>(MAX_int64-(C-'0'))/10)return false;N=N*10+C-'0';}return true;}
 UTextBlock* Label(UWidgetTree* Tree,const FString& S,int32 Size){auto* L=Tree->ConstructWidget<UTextBlock>();DominoPresentationStyle::BrandText(L,Size);L->SetText(FText::FromString(S));L->SetColorAndOpacity(Ivory);L->SetAutoWrapText(true);return L;}
 FString ParticipantName(const FDominonlineTournamentDetails& D,const FString& Id){for(const auto& P:D.Standings)if(P.Id==Id)return P.DisplayName;return Id.IsEmpty()?TEXT("Növbəti mərhələ / boş yer"):TEXT("İştirakçı");}
 FString TeamName(const FDominonlineTournamentDetails& D,const FString& Id){if(const auto* Name=D.TeamNames.Find(Id))return *Name;return Id.IsEmpty()?TEXT("Növbəti mərhələ / boş yer"):TEXT("Komanda");}
}
void UDominonlineTournamentActionButton::Configure(UDominonlineTournamentWidget* O,const FString& A,const FString& V){Owner=O;Action=A;Value=V;OnClicked.AddUniqueDynamic(this,&UDominonlineTournamentActionButton::Click);}
void UDominonlineTournamentActionButton::Click(){if(Owner)Owner->Act(Action,Value);}
TSharedRef<SWidget> UDominonlineTournamentWidget::RebuildWidget(){if(WidgetTree&&!WidgetTree->RootWidget)Build();return Super::RebuildWidget();}
void UDominonlineTournamentWidget::NativeConstruct(){Super::NativeConstruct();Routing=GetGameInstance()->GetSubsystem<UDominonlineMatchRoutingSubsystem>();Routing->OnRoutingChanged.AddUniqueDynamic(this,&UDominonlineTournamentWidget::Refresh);Tournaments=GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>();Tournaments->OnTournamentChanged.AddUniqueDynamic(this,&UDominonlineTournamentWidget::Refresh);Operations=GetGameInstance()->GetSubsystem<UDominonlineTournamentOperationsSubsystem>();Operations->OnOperationsChanged.AddUniqueDynamic(this,&UDominonlineTournamentWidget::Refresh);Refresh();if(Operations&&!Operations->IsBusy())Operations->FetchNotifications();}
void UDominonlineTournamentWidget::NativeDestruct(){if(Routing)Routing->OnRoutingChanged.RemoveDynamic(this,&UDominonlineTournamentWidget::Refresh);if(Tournaments)Tournaments->OnTournamentChanged.RemoveDynamic(this,&UDominonlineTournamentWidget::Refresh);if(Operations)Operations->OnOperationsChanged.RemoveDynamic(this,&UDominonlineTournamentWidget::Refresh);Operations=nullptr;Tournaments=nullptr;Super::NativeDestruct();}
void UDominonlineTournamentWidget::Configure(bool Admin){bAdmin=Admin;View=TEXT("list");Selected.Empty();Filter.Empty();if(Rows&&Tournaments)Refresh();}
void UDominonlineTournamentWidget::Build()
{
 using namespace DominonlineTournamentUI;auto* Back=WidgetTree->ConstructWidget<UBorder>();Back->SetBrushColor(Walnut);Back->SetPadding(FMargin(0));WidgetTree->RootWidget=Back;
 auto* Scale=WidgetTree->ConstructWidget<UScaleBox>();Scale->SetStretch(EStretch::ScaleToFit);Back->SetContent(Scale);auto* Design=WidgetTree->ConstructWidget<USizeBox>();Design->SetWidthOverride(1100);Design->SetHeightOverride(680);Scale->AddChild(Design);
 auto* Panel=WidgetTree->ConstructWidget<UBorder>();DominoPresentationStyle::Panel(Panel,DominoPresentationStyle::Charcoal);Panel->SetPadding(FMargin(26));Design->AddChild(Panel);auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Panel->SetContent(Content);
 Heading=Label(WidgetTree,TEXT("ÇEMPİONATLAR · TURNİRLƏR"),30);Heading->SetColorAndOpacity(Gold);Content->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0,0,0,14));
 Scroll=WidgetTree->ConstructWidget<UScrollBox>();Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);Scroll->SetAnimateWheelScrolling(false);Scroll->SetAlwaysShowScrollbar(true);Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));Rows=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Rows);
 Status=Label(WidgetTree,FString(),18);Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0,12));
 auto* Footer=WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();Footer->Configure(this,TEXT("back"),FString());auto* FooterLabel=Label(WidgetTree,TEXT("GERİ"),20);Footer->SetContent(FooterLabel);DominoPresentationStyle::Button(Footer);auto Style=Footer->GetStyle();Style.SetNormalPadding(FMargin(14)).SetPressedPadding(FMargin(14));Footer->SetStyle(Style);Content->AddChildToVerticalBox(Footer);
}
void UDominonlineTournamentWidget::Text(const FString& S,int32 Size){auto* L=DominonlineTournamentUI::Label(WidgetTree,S,Size);if(Size>=24)L->SetColorAndOpacity(DominoPresentationStyle::AntiqueGold);Rows->AddChildToVerticalBox(L)->SetPadding(FMargin(0,5));}
void UDominonlineTournamentWidget::Button(const FString& Label,const FString& Action,const FString& Val,bool Enabled)
{auto* B=WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();B->Configure(this,Action,Val);DominoPresentationStyle::Button(B,Action==TEXT("confirm_join")||Action==TEXT("routing_join")||Action==TEXT("op_ready"));auto S=B->GetStyle();S.SetNormalPadding(FMargin(12)).SetPressedPadding(FMargin(12));B->SetStyle(S);auto* L=DominonlineTournamentUI::Label(WidgetTree,Label,19);L->SetAutoWrapText(false);L->SetColorAndOpacity(FSlateColor::UseForeground());B->SetContent(L);const bool Busy=View==TEXT("routing")?(!Routing||Routing->Busy()):(Tournaments->IsBusy()||(Operations&&Operations->IsBusy()));B->SetIsEnabled(Enabled&&!Busy);Rows->AddChildToVerticalBox(B)->SetPadding(FMargin(0,4));}
void UDominonlineTournamentWidget::Field(const FString& Key,const FString& Label,const FString& Initial)
{Text(Label,17);auto* E=WidgetTree->ConstructWidget<UEditableTextBox>();auto Style=E->GetWidgetStyle();auto* Sample=DominonlineTournamentUI::Label(WidgetTree,FString(),19);Style.SetFont(Sample->GetFont());const FSlateColor Ink(DominoPresentationStyle::InputInk);Style.SetForegroundColor(Ink).SetFocusedForegroundColor(Ink);Style.TextStyle.SetColorAndOpacity(Ink);E->SetWidgetStyle(Style);E->SetText(FText::FromString(Initial));auto* Box=WidgetTree->ConstructWidget<USizeBox>();Box->SetHeightOverride(48);Box->AddChild(E);Rows->AddChildToVerticalBox(Box)->SetPadding(FMargin(0,0,0,8));Inputs.Add(Key,E);}
void UDominonlineTournamentWidget::Choice(const FString& Key,const FString& Label,const TArray<FString>& Options,const FString& Initial)
{Text(Label,17);auto* C=WidgetTree->ConstructWidget<UDominonlineTournamentChoice>();auto* Sample=DominonlineTournamentUI::Label(WidgetTree,FString(),19);C->ConfigureFont(Sample->GetFont());for(const auto& O:Options){const FString Caption=DominonlineTournamentUI::OptionName(Key,O);C->AddOption(Caption);ChoiceValues.Add(Key+TEXT("|")+Caption,O);}C->SetSelectedOption(DominonlineTournamentUI::OptionName(Key,Options.Contains(Initial)?Initial:(Options.IsEmpty()?FString():Options[0])));auto* Box=WidgetTree->ConstructWidget<USizeBox>();Box->SetHeightOverride(48);Box->AddChild(C);Rows->AddChildToVerticalBox(Box)->SetPadding(FMargin(0,0,0,8));Choices.Add(Key,C);}
FString UDominonlineTournamentWidget::Value(const FString& K) const{if(const auto* E=Inputs.Find(K))return (*E)->GetText().ToString();if(const auto* C=Choices.Find(K)){const auto* V=ChoiceValues.Find(K+TEXT("|")+(*C)->GetSelectedOption());return V?*V:FString();}return FString();}
void UDominonlineTournamentWidget::Refresh()
{
 if(View==TEXT("routing")&&Routing&&Rows){Rows->ClearChildren();auto* A=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();if(!A->IsReady()||(bAdmin&&!A->CanOpenAdminPanel())){Text(TEXT("Hesab və rol təsdiqlənməlidir."));return;}Status->SetText(FText::GetEmpty());Rows->SetIsEnabled(!Routing->Busy());Text(bAdmin?TEXT("MATÇ SERVERİ"):TEXT("MATÇA QOŞULMA"),26);Text(Routing->Label(),24);Text(Routing->Summary(),18);if(!bAdmin&&Routing->CanJoin())Button(Routing->Label(),TEXT("routing_join"));Button(TEXT("YENİLƏ"),TEXT("routing_refresh"));Button(TEXT("TURNİRƏ QAYIT"),TEXT("routing_back"));return;}
 using namespace DominonlineTournamentUI;if(!Rows||!Tournaments)return;auto* Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();const bool Busy=Tournaments->IsBusy()||(Operations&&Operations->IsBusy())||!Account->IsReady();Status->SetText(FText::FromString(Busy?TEXT("Məlumatlar yoxlanılır…"):(Operations&&!Operations->Message().IsEmpty()?Operations->Message():Tournaments->GetMessage())));
 if(bSaving&&!Busy){bSaving=false;if(Tournaments->GetMessage().IsEmpty()){Selected=Tournaments->GetDetails().Tournament.Id;View=Selected.IsEmpty()?TEXT("list"):TEXT("details");Inputs.Empty();Choices.Empty();}}
 if(bAdmin&&!Account->CanOpenAdminPanel()){Rows->ClearChildren();Text(TEXT("Admin rolu təsdiqlənməlidir."));return;}
 if((View==TEXT("create")||View==TEXT("edit")||View==TEXT("reward")||View==TEXT("placement")||View==TEXT("team")||View==TEXT("dispute")||View==TEXT("op_create")||View==TEXT("op_search")||View==TEXT("op_schedule")||View==TEXT("op_config")||View==TEXT("op_check_open"))&&Inputs.Num()>0){Rows->SetIsEnabled(!Busy);return;}
 // Keep the verified current detail rows visible while polling; rebuild only when the reply arrives.
 if(Busy&&Account->IsReady()&&!bSaving&&(View==TEXT("bracket")||View==TEXT("details")||View==TEXT("op_operations")||View==TEXT("op_admin_teams")||View==TEXT("op_notifications"))&&Rows->GetChildrenCount()>0&&Tournaments->GetDetails().Tournament.Id==Selected){Rows->SetIsEnabled(false);return;}
 Rows->ClearChildren();Inputs.Empty();Choices.Empty();ChoiceValues.Empty();Rows->SetIsEnabled(!Busy);Heading->SetText(FText::FromString(bAdmin?TEXT("ADMİN · TURNİRLƏR"):TEXT("ÇEMPİONATLAR · TURNİRLƏR")));
 if(View==TEXT("details")&&Selected.IsEmpty()&&!Busy)Selected=Tournaments->GetDetails().Tournament.Id;
 if(OperationsView())return;
 if(View==TEXT("list")){
  if(Operations)Button(FString::Printf(TEXT("BİLDİRİŞLƏR · %d YENİ"),Operations->UnreadCount()),TEXT("op_notifications"));
  if(bAdmin)Button(TEXT("YENİ TURNİR YARAT"),TEXT("create"),FString(),!Tournaments->GetFormats().IsEmpty());
  const TArray<FString> Names={TEXT("YAXINLAŞAN"),TEXT("QEYDİYYAT AÇIQ"),TEXT("DAVAM EDİR"),TEXT("TAMAMLANMIŞ")};const TArray<FString> Filters={TEXT("upcoming"),TEXT("registration_open"),TEXT("in_progress"),TEXT("completed")};
  if(!bAdmin){auto* Tabs=WidgetTree->ConstructWidget<UHorizontalBox>();Rows->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0,0,0,8));for(int32 I=0;I<Names.Num();++I){auto* B=WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();B->Configure(this,TEXT("filter"),Filters[I]);DominoPresentationStyle::Button(B,Filter==Filters[I]);auto S=B->GetStyle();S.SetNormalPadding(FMargin(10)).SetPressedPadding(FMargin(10));B->SetStyle(S);auto* TabLabel=Label(WidgetTree,Names[I],18);B->SetContent(TabLabel);auto* TabSlot=Tabs->AddChildToHorizontalBox(B);TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));TabSlot->SetPadding(FMargin(3,0));}}
  Button(TEXT("SİYAHINI YENİLƏ"),TEXT("reload"));if(Tournaments->HasPendingJoin())Button(TEXT("GÖZLƏYƏN QEYDİYYATI YOXLA"),TEXT("retry"));
  if(Tournaments->GetList().IsEmpty())Text(TEXT("Hazırda göstəriləcək turnir yoxdur."));
  for(const auto& T:Tournaments->GetList()){
   if(!Filter.IsEmpty()&&!(Filter==TEXT("upcoming")?(T.Status==TEXT("registration_closed")||T.Status==TEXT("registration_open")):T.Status==Filter))continue;
   Text(T.Name,26);Text(StatusName(T.Status)+TEXT(" · ")+FormatName(T.Format)+TEXT(" · ")+(T.TeamMode==TEXT("team_2v2")?TEXT("2v2"):TEXT("1v1")));
   Text(FString::Printf(TEXT("Səviyyə %d+  ·  %s  ·  %d / %d iştirakçı"),T.MinimumLevel,*Coin(T.EntryCost),T.ParticipantCount,T.MaxParticipants));
   Text(TEXT("Son qeydiyyat: ")+DominonlineTournamentProtocol::Date(T.RegistrationEnd)+TEXT("\nBaşlama: ")+DominonlineTournamentProtocol::Date(T.StartAt),18);
   for(const auto& R:T.Rewards)Text(FString::Printf(TEXT("%d–%d yer: %s"),R.From,R.To,*R.Summary()),18);Button(TEXT("ƏTRAFLI BAX"),TEXT("details"),T.Id);
  }
  if(Tournaments->ListOffset()>0)Button(TEXT("ƏVVƏLKİ TURNİRLƏR"),TEXT("listprev"));if(Tournaments->HasMore())Button(TEXT("NÖVBƏTİ TURNİRLƏR"),TEXT("listnext"));return;
 }
 if(View==TEXT("dispute")){Text(TEXT("NƏTİCƏ MÜBAHİSƏSİ · AUDİT"),26);Text(TEXT("Bu əməliyyat nəticəni və sonrakı matçları dəyişmir. Orijinal nəticə saxlanır."),18);Field(TEXT("reason"),TEXT("Səbəb · ən azı 10 simvol"),FString());Button(TEXT("AUDİT QEYDİNİ SAXLA"),TEXT("save_dispute"));Button(TEXT("GERİ"),TEXT("bracket"));return;}if(View==TEXT("create")||View==TEXT("edit")){Form();return;}if(View==TEXT("reward")){RewardForm();return;}if(View==TEXT("placement")||View==TEXT("team")){ParticipantForm();return;}
 if(View==TEXT("confirm")){
  const int64 Balance=Account->GetProfile().Coins;int64 After=0;Text(TEXT("TURNİRƏ QOŞULMAĞI TƏSDİQLƏ"),27);Text(Tournaments->GetDetails().Tournament.Name,24);Text(TEXT("Giriş haqqı: ")+Coin(QuotedFee));Text(TEXT("Cari balans: ")+Coin(Balance));const bool Enough=DominonlineTournamentProtocol::BalanceAfter(Balance,QuotedFee,After);Text(TEXT("Qalan balans: ")+(Enough?Coin(After):TEXT("Kifayət etmir")));Button(TEXT("QOŞUL"),TEXT("confirm_join"),FString(),Enough&&Tournaments->CanJoin());Button(TEXT("LƏĞV ET"),TEXT("details_local"));return;
 }
 if(View==TEXT("admin_confirm")){Text(TEXT("ƏMƏLİYYATI TƏSDİQLƏ"),27);Text(ConfirmationAction==TEXT("cancel")?TEXT("Turnir ləğv ediləcək. Giriş haqqı avtomatik qaytarılmır."):TEXT("Yekun yerlərə uyğun mükafatlar veriləcək. Əməliyyat geri çevrilmir."));Button(TEXT("TƏSDİQLƏ"),TEXT("admin_confirmed"));Button(TEXT("GERİ"),TEXT("details_local"));return;}
 Details();
}
void UDominonlineTournamentWidget::Details()
{
 using namespace DominonlineTournamentUI;const auto& D=Tournaments->GetDetails();const auto& T=D.Tournament;if(T.Id!=Selected){Text(TEXT("Turnir məlumatları yüklənir…"));return;}Text(T.Name,28);Text(StatusName(T.Status),23);if(View!=TEXT("bracket")){Text(T.Description);Text(FormatName(T.Format)+TEXT(" · ")+(T.TeamMode==TEXT("team_2v2")?TEXT("Komandalar 2v2"):TEXT("Solo 1v1")));
 Text(FString::Printf(TEXT("Səviyyə: %d+  ·  %s  ·  %d / %d iştirakçı"),T.MinimumLevel,*Coin(T.EntryCost),T.ParticipantCount,T.MaxParticipants));if(T.MaximumLevel>0)Text(FString::Printf(TEXT("Maksimum səviyyə: %d"),T.MaximumLevel));
 Text(TEXT("Qeydiyyat: ")+DominonlineTournamentProtocol::Date(T.RegistrationStart)+TEXT(" — ")+DominonlineTournamentProtocol::Date(T.RegistrationEnd),18);Text(TEXT("Başlama: ")+DominonlineTournamentProtocol::Date(T.StartAt),18);
 Text(T.RefundPolicy==TEXT("full_before_close")?TEXT("Qayda: qeydiyyat bağlanmadan çıxışda giriş haqqı tam qaytarılır."):TEXT("Qayda: çıxışda avtomatik geri ödəniş yoxdur."),18);}
 if(View==TEXT("participants")||View==TEXT("standings")){
  Text(bAdmin?TEXT("İŞTİRAKÇILAR VƏ YEKUN YERLƏR"):TEXT("XAL CƏDVƏLİ"),24);
  for(const auto& P:D.Standings){Text(FString::Printf(TEXT("%s · @%s\nYer %s · Xal %lld · Qələbə %d · Məğlubiyyət %d · %s"),*P.DisplayName,*P.Username,*(P.Rank>0?FString::FromInt(P.Rank):FString(TEXT("—"))),static_cast<long long>(P.Score),P.Wins,P.Losses,*ParticipantStatus(P.Status)),20);if(bAdmin&&T.Status==TEXT("in_progress")&&T.BracketVersion!=2)Button(TEXT("YEKUN YERİ TƏYİN ET"),TEXT("placement"),P.Id);}
  if(D.Offset>0)Button(TEXT("ƏVVƏLKİ İŞTİRAKÇILAR"),TEXT("participantprev"));if(D.bMoreParticipants)Button(TEXT("NÖVBƏTİ İŞTİRAKÇILAR"),TEXT("participantnext"));Button(TEXT("DETALLARA QAYIT"),TEXT("details_local"));return;
 }
 if(D.bRegistered&&T.BracketVersion==2){
  const FString Own=DominonlineTournamentMatchProtocol::OwnState(D);
  Text(Own==TEXT("champion")?TEXT("ÇEMPİON · 1-Cİ YER"):Own==TEXT("eliminated")?TEXT("ELİMİNASİYA · TURNİRİ TAMAMLADINIZ"):Own==TEXT("in_progress")?TEXT("OYUN GEDİR"):Own==TEXT("ready")?TEXT("NÖVBƏTİ MATÇ · HAZIR"):TEXT("NÖVBƏTİ MATÇ · RƏQİB GÖZLƏNİLİR"),25);
  if(const auto* M=DominonlineTournamentMatchProtocol::NextMatch(D)){const bool A=M->ParticipantA==D.OwnRegistration.Id||(!D.OwnRegistration.TeamId.IsEmpty()&&M->TeamA==D.OwnRegistration.TeamId);Text(FString::Printf(TEXT("Raund %d · Matç %d · %s\nRəqib: %s"),M->Round,M->Number,*DominonlineTournamentMatchProtocol::MatchState(*M),*DominonlineTournamentMatchProtocol::SideLabel(D,A?M->ParticipantB:M->ParticipantA,A?M->TeamB:M->TeamA)),20);if(!bAdmin){if(Tournaments->OnTournamentMatchLaunchRequested.IsBound())Button(TEXT("MATÇA QOŞUL"),TEXT("launch"),FString(),Tournaments->GetNextMatchContext().IsValid());else Text(TEXT("Oyun serverinə qoşulma gözlənilir."),18);}}
  if(D.OwnRegistration.PlacementFrom>0)Text(FString::Printf(TEXT("Yekun yer: %d–%d"),D.OwnRegistration.PlacementFrom,D.OwnRegistration.PlacementTo),20);
 }
 if(View==TEXT("bracket")){
  Text(bAdmin?TEXT("MATÇ MONİTORİNQİ · BRACKET"):TEXT("BRACKET · MƏRHƏLƏLƏR"),24);
  const auto Rounds=DominonlineTournamentMatchProtocol::Rounds(D);const int32 Final=Rounds.IsEmpty()?0:Rounds.Last();
  for(int32 Round:Rounds){Text(Round==Final?TEXT("FİNAL"):Round==Final-1?TEXT("YARIMFİNAL"):FString::Printf(TEXT("RAUND %d"),Round),26);
   for(const auto& M:D.Matches){if(M.Round!=Round)continue;const bool Own=D.bRegistered&&(M.ParticipantA==D.OwnRegistration.Id||M.ParticipantB==D.OwnRegistration.Id||(!D.OwnRegistration.TeamId.IsEmpty()&&(M.TeamA==D.OwnRegistration.TeamId||M.TeamB==D.OwnRegistration.TeamId)));
    if(Own){Text(TEXT("▶ SİZİN MATÇINIZ"),23);if(auto* L=Cast<UTextBlock>(Rows->GetChildAt(Rows->GetChildrenCount()-1)))L->SetColorAndOpacity(DominonlineTournamentUI::Gold);}
    Text(FString::Printf(TEXT("Matç %d · %s\n%s  —  %s"),M.Number,*DominonlineTournamentMatchProtocol::MatchState(M),*DominonlineTournamentMatchProtocol::SideLabel(D,M.ParticipantA,M.TeamA),*DominonlineTournamentMatchProtocol::SideLabel(D,M.ParticipantB,M.TeamB)),22);
    if(!M.WinnerParticipant.IsEmpty()||!M.WinnerTeam.IsEmpty())Text(TEXT("Qalib: ")+DominonlineTournamentMatchProtocol::SideLabel(D,M.WinnerParticipant,M.WinnerTeam),20);
    if(!M.Reason.IsEmpty())Text(FString(TEXT("Səbəb: "))+(M.bBye?TEXT("Oyunsuz keçid"):M.Reason==TEXT("normal")?TEXT("Normal nəticə"):M.Reason==TEXT("disconnect_forfeit")?TEXT("Bağlantıdan sonra təslim"):M.Reason==TEXT("admin_resolution")?TEXT("Admin qərarı"):TEXT("Təslim")),18);if(!M.ScheduledAt.IsEmpty())Text(DominonlineTournamentProtocol::Date(M.ScheduledAt),18);
    if(bAdmin&&(M.Status==TEXT("completed")||M.Status==TEXT("forfeit")))Button(TEXT("MÜBAHİSƏ AUDİTİ ƏLAVƏ ET"),TEXT("dispute"),M.Id);
   }
  }
  if(D.Matches.IsEmpty())Text(TEXT("Bracket hələ yaradılmayıb."));if(bAdmin){Text(TEXT("NƏTİCƏ AUDİTİ · SON 100 QEYD"),24);for(const auto& A:D.MatchAudit)Text(A,18);}
  Button(TEXT("YENİLƏ"),TEXT("detailreload"));Button(TEXT("DETALLARA QAYIT"),TEXT("details_local"));return;
 }
 if(T.BracketVersion==2&&T.Status==TEXT("completed"))Text(T.RewardStatus==TEXT("completed")?TEXT("Mükafat çatdırılması tamamlanıb"):T.RewardStatus==TEXT("failed")?TEXT("Mükafat çatdırılması gözləyir · Admin təhlükəsiz təkrar edə bilər"):TEXT("Mükafatlar hazırlanır"),19);
 Text(TEXT("MÜKAFATLAR"),24);for(const auto& R:T.Rewards){Text(FString::Printf(TEXT("%d–%d yer · %s"),R.From,R.To,*R.Summary()),20);if(bAdmin&&T.Status!=TEXT("in_progress")&&T.Status!=TEXT("completed")&&T.Status!=TEXT("cancelled"))Button(TEXT("MÜKAFATI DƏYİŞ"),TEXT("reward"),R.Id);}
 if(D.bRegistered){const auto& P=D.OwnRegistration;Text(P.Status==TEXT("withdrawn")?TEXT("QEYDİYYATDAN ÇIXMISINIZ"):TEXT("QEYDİYYAT TAMAMLANDI"),25);Text(TEXT("Status: ")+ParticipantStatus(P.Status)+TEXT(" · Ödənilib: ")+Coin(P.FeePaid),20);}
 for(const auto& R:D.OwnRewards)Text(TEXT("VERİLƏN MÜKAFAT · ")+R.Summary(),24);
 if(!bAdmin){if(T.TeamMode==TEXT("solo_1v1")&&!D.bRegistered)Button(TEXT("TURNİRƏ QOŞUL"),TEXT("join"),FString(),Tournaments->CanJoin());else if(T.TeamMode==TEXT("solo_1v1")&&T.bAllowWithdrawal&&T.Status==TEXT("registration_open")&&D.OwnRegistration.Status!=TEXT("withdrawn"))Button(TEXT("QEYDİYYATDAN ÇIX"),TEXT("withdraw_confirm"));}
 if(bAdmin){
  if(T.Status==TEXT("draft")){Button(TEXT("QARALAMANI DƏYİŞ"),TEXT("edit"));Button(TEXT("QEYDİYYATI AÇ"),TEXT("admin"),TEXT("open"));}
  if(T.Status==TEXT("registration_open"))Button(TEXT("QEYDİYYATI BAĞLA"),TEXT("admin"),TEXT("close"));
  if(T.Status==TEXT("registration_closed")){if(T.Format==TEXT("single_elimination"))Button(TEXT("BRACKET YARAT"),TEXT("admin"),TEXT("bracket"));Button(TEXT("TURNİRİ BAŞLAT"),TEXT("admin"),TEXT("start"));}
  if(T.Status==TEXT("in_progress")&&T.BracketVersion!=2)Button(TEXT("TURNİRİ TAMAMLA"),TEXT("admin"),TEXT("complete"));
  if(T.Status==TEXT("completed"))Button(T.RewardStatus==TEXT("failed")?TEXT("MÜKAFAT ÇATDIRILMASINI TƏKRARLA"):TEXT("MÜKAFATLARI YOXLAMAQ"),TEXT("finalize_confirm"));
  if(T.Status==TEXT("draft")||T.Status==TEXT("registration_open")||T.Status==TEXT("registration_closed"))Button(TEXT("MÜKAFAT ƏLAVƏ ET"),TEXT("reward"));
  if(T.Status!=TEXT("completed")&&T.Status!=TEXT("cancelled"))Button(TEXT("TURNİRİ LƏĞV ET"),TEXT("cancel_confirm"));
  Button(TEXT("İŞTİRAKÇILARA BAX"),TEXT("participants"));
 }
 if(Operations){Button(T.TeamMode==TEXT("team_2v2")?TEXT("KOMANDA · İŞTİRAK · MATÇ VAXTI"):TEXT("İŞTİRAK · MATÇ VAXTI"),TEXT("op_operations"));if(Operations->Data().TournamentId==T.Id&&Operations->Data().Enabled)Text(DominonlineTournamentOperationsProtocol::StateLabel(Operations->Data().CheckInState),20);}
 Button(T.Format==TEXT("league")?TEXT("XAL CƏDVƏLİ"):TEXT("BRACKETƏ BAX"),T.Format==TEXT("league")?TEXT("standings"):TEXT("bracket"));Button(TEXT("MƏLUMATLARI YENİLƏ"),TEXT("detailreload"));
}
void UDominonlineTournamentWidget::Form()
{
 const bool Edit=View==TEXT("edit");const auto& T=Tournaments->GetDetails().Tournament;Text(Edit?TEXT("QARALAMANI DƏYİŞ"):TEXT("YENİ TURNİR"),26);
 const auto Now=FDateTime::UtcNow();Field(TEXT("name"),TEXT("Turnirin adı"),Edit?T.Name:FString());Field(TEXT("description"),TEXT("Təsvir və qaydalar"),Edit?T.Description:FString());Choice(TEXT("format"),TEXT("Format"),Tournaments->GetFormats(),Edit?T.Format:FString());Choice(TEXT("team_mode"),TEXT("Komanda rejimi"),Tournaments->GetModes(),Edit?T.TeamMode:FString());
 Field(TEXT("registration_start"),TEXT("Qeydiyyat başlanğıcı · UTC ISO 8601"),Edit?T.RegistrationStart:Now.ToIso8601());Field(TEXT("registration_end"),TEXT("Qeydiyyat sonu · UTC ISO 8601"),Edit?T.RegistrationEnd:(Now+FTimespan::FromDays(1)).ToIso8601());Field(TEXT("start_at"),TEXT("Başlama vaxtı · UTC ISO 8601"),Edit?T.StartAt:(Now+FTimespan::FromDays(1)).ToIso8601());
 Field(TEXT("minimum_level"),TEXT("Minimum səviyyə"),Edit?FString::FromInt(T.MinimumLevel):TEXT("1"));Field(TEXT("maximum_level"),TEXT("Maksimum səviyyə · boş = məhdudiyyət yoxdur"),Edit&&T.MaximumLevel>0?FString::FromInt(T.MaximumLevel):FString());Field(TEXT("max_participants"),TEXT("Maksimum iştirakçı sayı"),Edit?FString::FromInt(T.MaxParticipants):FString());Field(TEXT("entry_coin_cost"),TEXT("Giriş haqqı · Coin"),Edit?FString::Printf(TEXT("%lld"),static_cast<long long>(T.EntryCost)):TEXT("0"));
 Choice(TEXT("is_visible"),TEXT("Oyunçulara görünür"),{TEXT("true"),TEXT("false")},Edit&&!T.bVisible?TEXT("false"):TEXT("true"));Choice(TEXT("allow_withdrawal"),TEXT("Qeydiyyat bağlanmadan çıxış"),{TEXT("true"),TEXT("false")},Edit&&!T.bAllowWithdrawal?TEXT("false"):TEXT("true"));Choice(TEXT("refund_policy"),TEXT("Geri ödəniş qaydası"),Tournaments->GetRefunds(),Edit?T.RefundPolicy:TEXT("none"));Text(TEXT("Mükafatlar saxladıqdan sonra turnirin MÜKAFATLAR bölməsində təyin olunur."),18);Button(TEXT("SAXLA"),TEXT("save"));
}
void UDominonlineTournamentWidget::RewardForm()
{
 Text(TEXT("MÜKAFAT KONFİQURASİYASI"),26);const auto& T=Tournaments->GetDetails().Tournament;const auto* R=T.Rewards.FindByPredicate([&](const auto& Row){return Row.Id==RewardId;});
 Field(TEXT("placement_from"),TEXT("Başlanğıc yer"),R?FString::FromInt(R->From):TEXT("1"));Field(TEXT("placement_to"),TEXT("Son yer"),R?FString::FromInt(R->To):TEXT("1"));Field(TEXT("coin_reward"),TEXT("Coin mükafatı"),R?FString::Printf(TEXT("%lld"),static_cast<long long>(R->Coins)):TEXT("0"));Field(TEXT("xp_reward"),TEXT("XP mükafatı"),R?FString::Printf(TEXT("%lld"),static_cast<long long>(R->XP)):TEXT("0"));
 auto* Inventory=GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();TArray<FString> Keys{TEXT("—")},Badges{TEXT("—")},Titles{TEXT("—")};for(const auto& I:Inventory->GetSnapshot().Catalog){Keys.Add(I.ItemKey);if(I.Category==TEXT("badge"))Badges.Add(I.ItemKey);if(I.Category==TEXT("title"))Titles.Add(I.ItemKey);}
 Choice(TEXT("cosmetic_key"),TEXT("Kosmetik əşya"),Keys,R?R->CosmeticKey:FString());Choice(TEXT("badge_key"),TEXT("Nişan"),Badges,R?R->BadgeKey:FString());Choice(TEXT("title_reward"),TEXT("Titul"),Titles,R?R->TitleKey:FString());Text(TEXT("Əşyalar mövcud inventara verilir; eksklüziv əşyalar da seçilə bilər."),18);Button(TEXT("MÜKAFATI SAXLA"),TEXT("save"));if(R)Button(TEXT("MÜKAFATI SİL"),TEXT("remove_reward"),R->Id);
}
void UDominonlineTournamentWidget::ParticipantForm()
{
 const auto& D=Tournaments->GetDetails();if(View==TEXT("team")){Text(TEXT("İKİ ÜZVLÜ KOMANDA"),26);Field(TEXT("name"),TEXT("Komanda adı"),FString());TArray<FString> Options;for(const auto& P:D.Standings)if(P.TeamId.IsEmpty()&&P.Status!=TEXT("withdrawn"))Options.Add(P.Username);Choice(TEXT("member_a"),TEXT("Birinci iştirakçı"),Options,FString());Choice(TEXT("member_b"),TEXT("İkinci iştirakçı"),Options,Options.Num()>1?Options[1]:FString());}
 else{const auto* P=D.Standings.FindByPredicate([&](const auto& Row){return Row.Id==PlacementId;});Text(TEXT("ETİBARLI YEKUN YER TƏYİNİ"),26);if(P)Text(P->DisplayName,24);Field(TEXT("rank"),TEXT("Yekun yer"),P&&P->Rank>0?FString::FromInt(P->Rank):FString());Field(TEXT("score"),TEXT("Xal"),P?FString::Printf(TEXT("%lld"),static_cast<long long>(P->Score)):TEXT("0"));Field(TEXT("wins"),TEXT("Qələbələr"),P?FString::FromInt(P->Wins):TEXT("0"));Field(TEXT("losses"),TEXT("Məğlubiyyətlər"),P?FString::FromInt(P->Losses):TEXT("0"));Text(TEXT("Bu əməliyyat yalnız backenddə təsdiqlənmiş Admin tərəfindən edilir. Canlı matç nəticələri hələ inteqrasiya olunmayıb."),18);}Button(TEXT("SAXLA"),TEXT("save"));
}
void UDominonlineTournamentWidget::Submit()
{
 for(const auto* Key:{TEXT("minimum_level"),TEXT("maximum_level"),TEXT("max_participants"),TEXT("entry_coin_cost"),TEXT("placement_from"),TEXT("placement_to"),TEXT("coin_reward"),TEXT("xp_reward"),TEXT("rank"),TEXT("score"),TEXT("wins"),TEXT("losses")})if(Inputs.Contains(Key)&&!(FString(Key)==TEXT("maximum_level")&&Value(Key).IsEmpty())&&!DominonlineTournamentUI::UnsignedNumber(Value(Key))){Status->SetText(FText::FromString(TEXT("Rəqəm sahələrinə tam, mənfi olmayan ədəd daxil edin.")));return;}
 for(const auto* Key:{TEXT("registration_start"),TEXT("registration_end"),TEXT("start_at")})if(Inputs.Contains(Key)){FDateTime Parsed;if(!FDateTime::ParseIso8601(*Value(Key),Parsed)){Status->SetText(FText::FromString(TEXT("Tarixi UTC ISO 8601 formatında daxil edin.")));return;}}
 auto O=MakeShared<FJsonObject>();for(const auto& Pair:Inputs)O->SetStringField(Pair.Key,Value(Pair.Key));for(const auto& Pair:Choices){const auto V=Value(Pair.Key);if(V!=TEXT("—")&&!V.IsEmpty())O->SetStringField(Pair.Key,V);}FString Action=View;
 if(View==TEXT("create"))O->SetStringField(TEXT("tournament_key"),TEXT("t_")+FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower());
#if WITH_DEV_AUTOMATION_TESTS
 if(View==TEXT("create")&&!TestCreateKey.IsEmpty())O->SetStringField(TEXT("tournament_key"),TestCreateKey);
#endif
 if(View==TEXT("reward")){Action=TEXT("reward");O->SetStringField(TEXT("id"),RewardId.IsEmpty()?FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens):RewardId);O->RemoveField(TEXT("cosmetic_key"));const auto* Inventory=GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();for(const auto& I:Inventory->GetSnapshot().Catalog)if(I.ItemKey==Value(TEXT("cosmetic_key")))O->SetStringField(TEXT("cosmetic_item_id"),I.ItemId);}
 if(View==TEXT("placement"))O->SetStringField(TEXT("participant_id"),PlacementId);
 if(View==TEXT("team")){TArray<TSharedPtr<FJsonValue>> Members;for(const auto* Key:{TEXT("member_a"),TEXT("member_b")})for(const auto& P:Tournaments->GetDetails().Standings)if(P.Username==Value(Key))Members.Add(MakeShared<FJsonValueString>(P.Id));O->SetArrayField(TEXT("participant_ids"),Members);O->RemoveField(TEXT("member_a"));O->RemoveField(TEXT("member_b"));}
 const FString Payload=DominonlineTournamentProtocol::Write(O);bSaving=true;Tournaments->AdminAction(Action,Payload);Refresh();
}
void UDominonlineTournamentWidget::Act(const FString& Action,const FString& Val)
{
 if(Action==TEXT("routing")){RoutingMatch=Val;View=TEXT("routing");Routing->Fetch(Val);Refresh();return;}
 if(Action==TEXT("routing_back")){View=Selected.IsEmpty()?TEXT("list"):TEXT("op_operations");Refresh();return;}
 if(Action==TEXT("routing_refresh")){Routing->Fetch(RoutingMatch);return;}
 if(Action==TEXT("routing_join")){Routing->JoinMatch();return;}

 if(!Tournaments)return;if(Action==TEXT("back")){if(View==TEXT("list")){Tournaments->Hide();return;}View=TEXT("list");Inputs.Empty();Choices.Empty();if(!Tournaments->IsBusy())Tournaments->FetchList(bAdmin);Refresh();return;}
 if(Tournaments->IsBusy()||(Operations&&Operations->IsBusy()))return;
 RefreshSeconds=0;if(View==TEXT("routing")&&Routing){Routing->Fetch(RoutingMatch);return;}if(OperationsAction(Action,Val)){Refresh();return;}
 if(Action==TEXT("filter")){Filter=Val;View=TEXT("list");}
 else if(Action==TEXT("details")){Selected=Val;View=TEXT("details");Tournaments->FetchDetails(Val);if(Operations&&!Operations->IsBusy())Operations->Fetch(Val);}
 else if(Action==TEXT("details_local")){View=TEXT("details");}
 else if(Action==TEXT("reload")){Tournaments->FetchList(bAdmin,Tournaments->ListOffset());}
 else if(Action==TEXT("detailreload")){Tournaments->FetchDetails(Selected);}
 else if(Action==TEXT("join")&&Tournaments->CanJoin()){QuotedFee=Tournaments->GetDetails().Tournament.EntryCost;View=TEXT("confirm");}
 else if(Action==TEXT("confirm_join")){if(QuotedFee!=Tournaments->GetDetails().Tournament.EntryCost)return;View=TEXT("details");Tournaments->Join();}
 else if(Action==TEXT("retry")){Tournaments->RetryJoin();}
 else if(Action==TEXT("withdraw_confirm")){View=TEXT("withdraw");Rows->ClearChildren();Text(TEXT("QEYDİYYATDAN ÇIXIŞ"),26);Text(Tournaments->GetDetails().Tournament.RefundPolicy==TEXT("full_before_close")?TEXT("Qeydiyyat vaxtı bitməyibsə ödənilən haqq qaytarılacaq."):TEXT("Ödənilən giriş haqqı qaytarılmayacaq."));Button(TEXT("ÇIXIŞI TƏSDİQLƏ"),TEXT("withdraw"));Button(TEXT("GERİ"),TEXT("details_local"));return;}
 else if(Action==TEXT("withdraw")){View=TEXT("details");Tournaments->Withdraw();}
 else if(Action==TEXT("admin")){if(Val==TEXT("bracket"))Tournaments->GenerateBracket();else Tournaments->AdminAction(Val);}
 else if(Action==TEXT("launch")){Tournaments->RequestAssignedMatchLaunch();}
 else if(Action==TEXT("dispute")){if(!Tournaments->CanAdmin())return;View=TEXT("dispute");PlacementId=Val;Inputs.Empty();}
 else if(Action==TEXT("save_dispute")){if(Value(TEXT("reason")).TrimStartAndEnd().Len()<10){Status->SetText(FText::FromString(TEXT("Ən azı 10 simvolluq səbəb yazın.")));return;}bSaving=true;Tournaments->ReportDispute(PlacementId,Value(TEXT("reason")));return;}
 else if(Action==TEXT("cancel_confirm")||Action==TEXT("finalize_confirm")){View=TEXT("admin_confirm");ConfirmationAction=Action==TEXT("cancel_confirm")?TEXT("cancel"):TEXT("finalize");}
 else if(Action==TEXT("admin_confirmed")){View=TEXT("details");if(ConfirmationAction==TEXT("finalize"))Tournaments->FinalizeRewards();else Tournaments->AdminAction(TEXT("cancel"));}
 else if(Action==TEXT("listnext")||Action==TEXT("listprev")){Tournaments->FetchList(bAdmin,Tournaments->ListOffset()+(Action==TEXT("listnext")?50:-50));}
 else if(Action==TEXT("participantnext")||Action==TEXT("participantprev")){Tournaments->FetchDetails(Selected,Tournaments->GetDetails().Offset+(Action==TEXT("participantnext")?100:-100));}
 else if(Action==TEXT("save")){Submit();return;}
 else if(Action==TEXT("remove_reward")){auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),Val);View=TEXT("details");Inputs.Empty();Tournaments->AdminAction(TEXT("remove_reward"),DominonlineTournamentProtocol::Write(O));}
 else if(Action==TEXT("create")||Action==TEXT("edit")||Action==TEXT("reward")||Action==TEXT("placement")||Action==TEXT("team")){if(!Tournaments->CanAdmin())return;View=Action;Inputs.Empty();Choices.Empty();RewardId=Action==TEXT("reward")?Val:FString();PlacementId=Action==TEXT("placement")?Val:FString();}
 else if(Action==TEXT("participants")||Action==TEXT("standings")||Action==TEXT("bracket")){View=Action;Selected=Tournaments->GetDetails().Tournament.Id;}
 if(View==TEXT("details")&&Selected.IsEmpty())Selected=Tournaments->GetDetails().Tournament.Id;Refresh();
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineTournamentWidget::FillForTest(const FString& Key,const FString& S){if(auto* E=Inputs.Find(Key))(*E)->SetText(FText::FromString(S));else if(auto* C=Choices.Find(Key))(*C)->SetSelectedOption(DominonlineTournamentUI::OptionName(Key,S));}
int32 UDominonlineTournamentWidget::RowCountForTest() const{return Rows?Rows->GetChildrenCount():0;}
void UDominonlineTournamentWidget::ScrollForTest(float Offset){RefreshSeconds=0;if(Scroll)Scroll->SetScrollOffset(Offset);ForceLayoutPrepass();}
#endif

void UDominonlineTournamentWidget::NativeTick(const FGeometry& Geometry,float Delta)
{Super::NativeTick(Geometry,Delta);RefreshSeconds+=Delta;if(RefreshSeconds<5)return;RefreshSeconds=0;if(View==TEXT("routing")&&Routing){Routing->Fetch(RoutingMatch);return;}if(Operations&&!Operations->IsBusy()){if(View==TEXT("op_notifications"))Operations->FetchNotifications(Operations->NotificationOffset());else if(!Selected.IsEmpty()&&(View==TEXT("op_operations")||View==TEXT("op_admin_teams")||View==TEXT("details")))Operations->Fetch(Selected);}if(Tournaments&&!Tournaments->IsBusy()&&!Selected.IsEmpty()&&(View==TEXT("bracket")||View==TEXT("details")||View==TEXT("op_operations")||View==TEXT("op_admin_teams")||View==TEXT("op_notifications"))&&Tournaments->GetDetails().Tournament.BracketVersion==2)Tournaments->FetchDetails(Selected);}

#if WITH_DEV_AUTOMATION_TESTS
bool UDominonlineTournamentWidget::RoutingInputsEnabledForTest()const{if(!Rows||!Rows->GetIsEnabled())return false;for(int32 I=0;I<Rows->GetChildrenCount();++I)if(auto* B=Cast<UButton>(Rows->GetChildAt(I)))if(!B->GetIsEnabled())return false;return true;}
#endif
