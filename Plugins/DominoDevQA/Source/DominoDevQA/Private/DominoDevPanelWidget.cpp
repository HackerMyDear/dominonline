#if !UE_BUILD_SHIPPING
#include "DominoDevPanelWidget.h"
#include "DominoDevActions.h"
#include "DominoPlayerController.h"
#include "DominoTransportSubsystem.h"
#include "DominoTransportProtocol.h"
#include "DominoOnlineEndpoint.h"
#include "DominoText.h"
#include "DominoPresentationStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Async/Async.h"

namespace {
FText QA(const TCHAR* Az,const TCHAR* En){return FText::FromString(DominoText::GetLanguage()==TEXT("az")?Az:En);}
}
TSharedRef<SWidget> UDominoDevPanelWidget::RebuildWidget(){if(!Canvas)Build();return Super::RebuildWidget();}
void UDominoDevPanelWidget::Build()
{
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Canvas=WidgetTree->ConstructWidget<UCanvasPanel>();Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);WidgetTree->RootWidget=Canvas;
    auto* Trigger=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("TemporaryDevTrigger"));
    DominoPresentationStyle::Button(Trigger);auto* Dev=WidgetTree->ConstructWidget<UTextBlock>();DominoPresentationStyle::Text(Dev,16);Dev->SetText(FText::FromString(TEXT("DEV")));Dev->SetJustification(ETextJustify::Center);Trigger->SetContent(Dev);Trigger->OnClicked.AddDynamic(this,&UDominoDevPanelWidget::Toggle);
    // Left edge, below centre: clear of header actions, sheet back buttons and seat badges.
    auto* TriggerSlot=Canvas->AddChildToCanvas(Trigger);TriggerSlot->SetAnchors(FAnchors(0,.5f));TriggerSlot->SetAlignment(FVector2D(0,.5f));TriggerSlot->SetPosition(FVector2D(4,40));TriggerSlot->SetSize(FVector2D(64,52));
    Panel=WidgetTree->ConstructWidget<UBorder>();Panel->SetBrushColor(FLinearColor(.025,.035,.032,.97));Panel->SetPadding(FMargin(12));
    auto* PanelSlot=Canvas->AddChildToCanvas(Panel);PanelSlot->SetAnchors(FAnchors(1,0));PanelSlot->SetAlignment(FVector2D(1,0));PanelSlot->SetPosition(FVector2D(-12,180));
    auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();Panel->SetContent(Scroll);auto* Rows=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Rows);
    auto Label=[&](FName Name,int32 Font){auto* L=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);DominoPresentationStyle::Text(L,Font);L->SetAutoWrapText(true);Rows->AddChildToVerticalBox(L)->SetPadding(FMargin(0,4));return L;};
    Title=Label(TEXT("TemporaryDevTitle"),20);
    Info=Label(TEXT("TemporaryDevStagingInfo"),15);
    const FName Names[]={TEXT("DevEndRound"),TEXT("DevNextTurn"),TEXT("DevAutoBots"),TEXT("DevAddTile")};
    for(const FName Name:Names)
    {
        auto* Button=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);DominoPresentationStyle::Button(Button);
        auto* Caption=WidgetTree->ConstructWidget<UTextBlock>();DominoPresentationStyle::Text(Caption,17);
        Caption->SetAutoWrapText(true);Caption->SetJustification(ETextJustify::Center);Button->SetContent(Caption);
        // A centered auto-wrap child can retain its narrow first-frame width.
        // Fill the available width and leave room for Azerbaijani fallback glyphs.
        auto* CaptionSlot=CastChecked<UButtonSlot>(Caption->Slot);CaptionSlot->SetHorizontalAlignment(HAlign_Fill);CaptionSlot->SetPadding(FMargin(10,6));
        auto* Size=WidgetTree->ConstructWidget<USizeBox>();Size->SetMinDesiredHeight(84);Size->SetContent(Button);
        Rows->AddChildToVerticalBox(Size)->SetPadding(FMargin(0,4));Actions.Add(Button);Captions.Add(Caption);
    }
    Actions[0]->OnClicked.AddDynamic(this,&UDominoDevPanelWidget::EndRound);Actions[1]->OnClicked.AddDynamic(this,&UDominoDevPanelWidget::NextTurn);Actions[2]->OnClicked.AddDynamic(this,&UDominoDevPanelWidget::AutoBots);Actions[3]->OnClicked.AddDynamic(this,&UDominoDevPanelWidget::AddTile);
    Feedback=Label(TEXT("TemporaryDevFeedback"),15);Panel->SetVisibility(ESlateVisibility::Collapsed);Refresh();
}
void UDominoDevPanelWidget::Toggle(){SetExpanded(!bExpanded);}
void UDominoDevPanelWidget::SetExpanded(bool Expanded)
{
    bExpanded=Expanded;if(Panel)Panel->SetVisibility(Expanded?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    if(Expanded){NextProbe=0;Refresh();}else if(Probe){Probe->OnProcessRequestComplete().Unbind();Probe->CancelRequest();Probe.Reset();}
}
void UDominoDevPanelWidget::NativeDestruct(){if(Probe){Probe->OnProcessRequestComplete().Unbind();Probe->CancelRequest();Probe.Reset();}Super::NativeDestruct();}
void UDominoDevPanelWidget::NativeTick(const FGeometry& G,float D)
{
    Super::NativeTick(G,D);int32 X=0,Y=0;if(auto* C=GetOwningPlayer())C->GetViewportSize(X,Y);
    const float DPI=FMath::Max(.1f,UWidgetLayoutLibrary::GetViewportScale(this));
    if(Panel&&X>0&&Y>0)CastChecked<UCanvasPanelSlot>(Panel->Slot)->SetSize(FVector2D(FMath::Min(430.f,X/DPI-24.f),FMath::Max(120.f,FMath::Min(590.f,Y/DPI-192.f))));
    const double Now=FPlatformTime::Seconds();
    if(bExpanded&&Now>=NextRefresh){NextRefresh=Now+.5;Refresh();}
    if(bExpanded&&!Probe&&Now>=NextProbe){NextProbe=Now+10;ProbeStaging();}
}
void UDominoDevPanelWidget::Refresh()
{
    if(!Info)return;auto* C=Cast<ADominoPlayerController>(GetOwningPlayer());auto* T=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
    const bool Allowed=FDominoDevActions::CanMutate(C);
    Title->SetText(QA(TEXT("DEV / QA · MÜVƏQQƏTİ"),TEXT("DEV / QA · TEMP")));
    if(FeedbackState!=0)Feedback->SetText(FeedbackState>0?QA(TEXT("Lokal QA əməliyyatı tamamlandı."),TEXT("Local QA action completed.")):QA(TEXT("Əməliyyat bağlıdır və ya bu mərhələdə mümkün deyil."),TEXT("Action is locked or unavailable in this phase.")));
    for(UButton* Button:Actions)Button->SetIsEnabled(Allowed);
    Captions[0]->SetText(QA(TEXT("Raundu Bitir"),TEXT("End Round")));Captions[1]->SetText(QA(TEXT("Növbəti Oyunçuya Keç"),TEXT("Force Next Turn")));Captions[2]->SetText(QA(TEXT("Bot Gedişini Sürətləndir"),TEXT("Auto-Play Bots")));Captions[3]->SetText(QA(TEXT("Ələ Daş Əlavə Et"),TEXT("Add Tile to Hand")));
    const bool Staging=T&&T->GetConfiguredOnlineBaseUrl()==DominoOnlineEndpoint::CompiledStagingBaseUrl;
    const FString Id=T&&DominoTransportProtocol::IsValidMatchId(T->GetDiagnosticMatchId())?T->GetDiagnosticMatchId():QA(TEXT("yoxdur"),TEXT("none")).ToString();
    FString Text=QA(TEXT("Staging məlumatı"),TEXT("Staging Info")).ToString()+TEXT("\n")+
        (Staging?FString(TEXT("Cloudflare staging")):QA(TEXT("Staging konfiqurasiya edilməyib"),TEXT("Staging is not configured")).ToString());
    if(T)Text+=TEXT("\n")+T->GetTransportStatusText().ToString();
    Text+=TEXT("\n")+QA(TEXT("Otaq: "),TEXT("Room: ")).ToString()+Id;
    Text+=TEXT("\n")+QA(TEXT("HTTPS sağlamlıq RTT: "),TEXT("HTTPS health RTT: ")).ToString()+(LatencyMs>=0?FString::Printf(TEXT("%.0f ms"),LatencyMs):FString(TEXT("—")));
    Text+=TEXT(" · ")+(Probe?QA(TEXT("ölçülür"),TEXT("sampling")):bReachable?QA(TEXT("əlçatandır"),TEXT("reachable")):QA(TEXT("təsdiqlənməyib"),TEXT("not verified"))).ToString();
    Text+=TEXT("\n")+(Allowed?QA(TEXT("Yalnız lokal bot sınağı. Real balans yazısı yoxdur."),TEXT("Local bot QA only. No real balance writes.")):QA(TEXT("Dəyişiklik bağlıdır: hesabsız lokal bot oyunu açın."),TEXT("Mutations locked: open an offline bot game without an account session."))).ToString();
    Info->SetText(FText::FromString(Text));
}
void UDominoDevPanelWidget::ProbeStaging()
{
    auto* T=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
    if(!T||T->GetConfiguredOnlineBaseUrl()!=DominoOnlineEndpoint::CompiledStagingBaseUrl){LatencyMs=-1;bReachable=false;return;}
    Probe=FHttpModule::Get().CreateRequest();auto R=Probe;ProbeStarted=FPlatformTime::Seconds();
    R->SetURL(FString(DominoOnlineEndpoint::CompiledStagingBaseUrl)+TEXT("/health"));R->SetVerb(TEXT("GET"));R->SetTimeout(5);
    // No Authorization header, token, account API, room mutation or raw logs.
    R->OnProcessRequestComplete().BindWeakLambda(this,[this](FHttpRequestPtr Req,FHttpResponsePtr Response,bool Ok)
    {
        AsyncTask(ENamedThreads::GameThread,[Weak=TWeakObjectPtr<UDominoDevPanelWidget>(this),Req,Response,Ok]()
        {
            auto* S=Weak.Get();if(!S||S->Probe!=Req)return;S->Probe.Reset();S->bReachable=false;S->LatencyMs=-1;
            TSharedPtr<FJsonObject> O;bool Healthy=false;double Version=0;
            if(Ok&&Response&&Response->GetResponseCode()==200&&Response->GetContentAsString().Len()<=1024&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()),O)&&O&&O->TryGetBoolField(TEXT("ok"),Healthy)&&Healthy&&O->TryGetNumberField(TEXT("protocol"),Version)&&Version==1){S->bReachable=true;S->LatencyMs=(FPlatformTime::Seconds()-S->ProbeStarted)*1000.;}
            S->Refresh();
        });
    });
    if(!R->ProcessRequest()){Probe.Reset();bReachable=false;LatencyMs=-1;}
}
void UDominoDevPanelWidget::Run(uint8 Action){FeedbackState=FDominoDevActions::Execute(Cast<ADominoPlayerController>(GetOwningPlayer()),EDominoDevAction(Action))?1:-1;Refresh();}
void UDominoDevPanelWidget::EndRound(){Run(uint8(EDominoDevAction::EndRound));}
void UDominoDevPanelWidget::NextTurn(){Run(uint8(EDominoDevAction::NextTurn));}
void UDominoDevPanelWidget::AutoBots(){Run(uint8(EDominoDevAction::AutoBots));}
void UDominoDevPanelWidget::AddTile(){Run(uint8(EDominoDevAction::AddTile));}
#endif
