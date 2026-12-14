#include "DominoBranding.h"
#include "DominoText.h"
#include "DominoPlayerController.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "DominoPresentationStyle.h"
#include "DominoTransportSubsystem.h"
#include "DominoOnlineEndpoint.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "MoviePlayer.h"
#include "FileMediaSource.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"

struct FDominoBrandSlateData
{
    FSlateBrush Brush;
    // Game-thread only. The loading-thread copy never receives a video, so its
    // fade stays at zero and the video layer stays collapsed there.
    FSlateBrush VideoBrush;
    FDominoBrandVideoFade VideoFade;
    FText Message;
    FSlateFontInfo Font;
    bool CanCancel=false;
    TFunction<void()> CancelAction;
    float Alpha=0;
};
struct FDominoIntroSlateData
{
    FSlateBrush Video;
    FSlateBrush Still;
    double OpenedAt=0;
    double HeldAt=-1;
};
namespace
{
    class SDominoStartupIntro final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SDominoStartupIntro){}
            SLATE_ARGUMENT(TSharedPtr<FDominoIntroSlateData>, Data)
            SLATE_ARGUMENT(FSlateFontInfo, Font)
            SLATE_EVENT(FSimpleDelegate, OnDismiss)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Data=Args._Data;
            OnDismiss=Args._OnDismiss;
            ChildSlot[
                SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
                [SNew(SBox).WidthOverride(1280).HeightOverride(720)
                    [SNew(SOverlay)
                    +SOverlay::Slot()
                    [SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                        .BorderBackgroundColor(FLinearColor::Black)]
                    +SOverlay::Slot()
                    [SNew(SImage).Image_Lambda([this]{return Data->HeldAt>=0 ? &Data->Still : &Data->Video;})
                        .Visibility(EVisibility::HitTestInvisible)]
                    // Centred under the logo; y 560 stays inside the cropped area of ScaleToFill on 20:9 phones.
                    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,560,0,0)
                    [SNew(SBox).WidthOverride(378).HAlign(HAlign_Center)
                        [SAssignNew(Hint,STextBlock).Text(INVTEXT("Ötürmək üçün toxun")).Font(Args._Font)
                            .ColorAndOpacity(FLinearColor(FColor(222,211,195))).Visibility(EVisibility::Hidden)]]]]
            ];
            RegisterActiveTimer(0.05f,FWidgetActiveTimerDelegate::CreateSP(this,&SDominoStartupIntro::BlinkHint));
        }

        bool SupportsKeyboardFocus()const override{return true;}
        FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnTouchStarted(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& Event)override
        {return Event.GetEffectingButton()==EKeys::LeftMouseButton ? Dismiss() : FReply::Handled();}
        FReply OnTouchEnded(const FGeometry&,const FPointerEvent&)override{return Dismiss();}
        FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event)override
        {
            const FKey Key=Event.GetKey();
            return Key==EKeys::Enter || Key==EKeys::SpaceBar || Key==EKeys::Gamepad_FaceButton_Bottom
                ? Dismiss() : FReply::Handled();
        }
    private:
        EActiveTimerReturnType BlinkHint(double,float)
        {
            const double HeldAt=Data->HeldAt;
            const bool bOn=HeldAt>=0 && FMath::Fmod(FPlatformTime::Seconds()-HeldAt,0.6)<0.43;
            Hint->SetVisibility(bOn ? EVisibility::HitTestInvisible : EVisibility::Hidden);
            return EActiveTimerReturnType::Continue;
        }
        FReply Dismiss(){OnDismiss.ExecuteIfBound();return FReply::Handled();}
        TSharedPtr<FDominoIntroSlateData> Data;
        TSharedPtr<STextBlock> Hint;
        FSimpleDelegate OnDismiss;
    };

    class SOfficialBrandScreen final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SOfficialBrandScreen){}
            SLATE_ARGUMENT(TSharedPtr<FDominoBrandSlateData>,Data)
            SLATE_ARGUMENT(bool,LoadingThread)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args)
        {
            Data=Args._Data; bLoadingThread=Args._LoadingThread; Began=FPlatformTime::Seconds();
            // Layers: dark background, optional full-screen loading video, then the
            // logo/caption/cancel column. The logo and caption fade out once the
            // video is really playing; the cancel button always stays reachable.
            ChildSlot[
                SNew(SOverlay)
                +SOverlay::Slot()
                [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .BorderBackgroundColor(FLinearColor(.010f,.010f,.010f,1))]
                +SOverlay::Slot()
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
                    [SNew(SImage).Image(&Data->VideoBrush)
                        .Visibility_Lambda([this]{return Data->VideoFade.IsReady()?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
                        .ColorAndOpacity_Lambda([this]{return FLinearColor(1,1,1,VideoOpacity());})]]
                +SOverlay::Slot().Padding(28)
                [SNew(SSafeZone).IsTitleSafe(true)[
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(SBox).WidthOverride_Lambda([this]{return LogoEdge();}).HeightOverride_Lambda([this]{return LogoEdge();})
                        [SNew(SImage).Image(&Data->Brush).ColorAndOpacity_Lambda([this]{return FLinearColor(1,1,1,(bLoadingThread?FMath::Clamp(float((FPlatformTime::Seconds()-Began)/.12),0.f,1.f):1.f)*(1.f-VideoOpacity()));})]]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,28).HAlign(HAlign_Center)
                    [SNew(STextBlock).Text_Lambda([this]{return Data->Message;}).Font(Data->Font)
                        .ColorAndOpacity_Lambda([this]{return FLinearColor(.65f,.43f,.20f,1.f-VideoOpacity());}).Justification(ETextJustify::Center)]
                    +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,16)
                    [SNew(SButton).ContentPadding(FMargin(16)).Visibility_Lambda([this]{return Data->CanCancel?EVisibility::Visible:EVisibility::Collapsed;})
                        .OnClicked_Lambda([this]{if(Data->CancelAction)Data->CancelAction();return FReply::Handled();})
                        [SNew(STextBlock).Text(DominoText::Text(TEXT("Cancel loading and return to menu"))).Font(Data->Font)]]
                ]]
            ];
            SetRenderOpacity(bLoadingThread?1.f:Data->Alpha);
        }
        void Tick(const FGeometry& Geometry,double Now,float Delta) override
        {
            SCompoundWidget::Tick(Geometry,Now,Delta); Size=Geometry.GetLocalSize();
            if(!bLoadingThread)SetRenderOpacity(Data->Alpha);
        }
        bool SupportsKeyboardFocus()const override{return true;}
        FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnTouchStarted(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnTouchMoved(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnTouchEnded(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
        FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event)override
        {if(Data->CanCancel && Event.GetKey()==EKeys::Escape && Data->CancelAction)Data->CancelAction();return FReply::Handled();}
    private:
        TSharedPtr<FDominoBrandSlateData> Data;
        bool bLoadingThread=false;
        double Began=0;
        FVector2D Size=FVector2D(720,1280);
        float LogoEdge()const{return FMath::Clamp(float(FMath::Min(Size.X*.78,Size.Y*.70)),64.f,640.f);}
        float VideoOpacity()const{return Data->VideoFade.Opacity(FPlatformTime::Seconds());}
    };
}

namespace
{
    constexpr TCHAR AzBrandTexturePath[] = TEXT("/Game/UI/V2/Branding/T_Official_Dominonline.T_Official_Dominonline");
    constexpr TCHAR GlobalBrandTexturePath[] = TEXT("/Game/UI/V2/Branding/T_Official_Dominonline_Global.T_Official_Dominonline_Global");
    constexpr TCHAR BrandConfigSection[] = TEXT("Dominonline.Branding");
    constexpr TCHAR BrandConfigKey[] = TEXT("ServerRegion");

    bool TryParseBrandRegionToken(const FString& Token, EDominoBrandRegion& OutRegion)
    {
        if (Token.Equals(TEXT("az"), ESearchCase::IgnoreCase) || Token.Equals(TEXT("azerbaijan"), ESearchCase::IgnoreCase))
        {
            OutRegion = EDominoBrandRegion::Azerbaijan;
            return true;
        }
        if (Token.Equals(TEXT("global"), ESearchCase::IgnoreCase))
        {
            OutRegion = EDominoBrandRegion::Global;
            return true;
        }
        return false;
    }
}

EDominoBrandRegion UDominoBrandTransitionSubsystem::ResolveRegionFromServerResponse(const FString& BrandField, const FString& Country, const FString& Colo)
{
    EDominoBrandRegion Parsed = EDominoBrandRegion::Global;
    if (TryParseBrandRegionToken(BrandField, Parsed)) return Parsed;
    if (Country.Equals(TEXT("AZ"), ESearchCase::IgnoreCase) || Colo.Equals(TEXT("GYD"), ESearchCase::IgnoreCase))
        return EDominoBrandRegion::Azerbaijan;
    return EDominoBrandRegion::Global;
}

UTexture2D* UDominoBrandTransitionSubsystem::ResolveActiveLogo(const UObject* WorldContextObject)
{
    if (WorldContextObject)
    {
        if (const UWorld* World = WorldContextObject->GetWorld())
        {
            if (const UGameInstance* GI = World->GetGameInstance())
            {
                if (const auto* Brand = GI->GetSubsystem<UDominoBrandTransitionSubsystem>())
                {
                    if (UTexture2D* Active = Brand->GetLogo()) return Active;
                }
            }
        }
    }
    FString Override;
    EDominoBrandRegion Region = EDominoBrandRegion::Global;
    if (FParse::Value(FCommandLine::Get(), TEXT("DominonlineBrand="), Override) && TryParseBrandRegionToken(Override, Region))
    {
        if (Region == EDominoBrandRegion::Azerbaijan)
            return LoadObject<UTexture2D>(nullptr, AzBrandTexturePath);
    }
    else if (GConfig)
    {
        FString Cached;
        if (GConfig->GetString(BrandConfigSection, BrandConfigKey, Cached, GGameUserSettingsIni) &&
            TryParseBrandRegionToken(Cached, Region) && Region == EDominoBrandRegion::Azerbaijan)
        {
            return LoadObject<UTexture2D>(nullptr, AzBrandTexturePath);
        }
    }
    if (UTexture2D* Global = LoadObject<UTexture2D>(nullptr, GlobalBrandTexturePath)) return Global;
    return LoadObject<UTexture2D>(nullptr, AzBrandTexturePath);
}

void UDominoBrandTransitionSubsystem::ApplyBrandRegion(EDominoBrandRegion NewRegion, bool bPersist)
{
    BrandRegion = NewRegion;
    UTexture2D* Selected = (BrandRegion == EDominoBrandRegion::Azerbaijan || !GlobalLogo) ? AzLogo.Get() : GlobalLogo.Get();
    if (!Selected) Selected = AzLogo ? AzLogo.Get() : GlobalLogo.Get();
    const bool bChanged = (Logo.Get() != Selected);
    Logo = Selected;
    if (ViewData && Logo) ViewData->Brush.SetResourceObject(Logo);
    if (bPersist && GConfig && !GGameUserSettingsIni.IsEmpty())
    {
        GConfig->SetString(BrandConfigSection, BrandConfigKey,
            BrandRegion == EDominoBrandRegion::Azerbaijan ? TEXT("az") : TEXT("global"),
            GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
    if (bChanged && Logo) OnBrandLogoChanged.Broadcast(Logo);
}

void UDominoBrandTransitionSubsystem::SetBrandRegionForServer(EDominoBrandRegion NewRegion, bool bPersist)
{
    ApplyBrandRegion(NewRegion, bPersist);
}

void UDominoBrandTransitionSubsystem::ProbeServerBrandRegion()
{
    if (IsRunningDedicatedServer() || FApp::IsUnattended()) return;
    FString BaseUrl;
    if (auto* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr)
        BaseUrl = Transport->GetConfiguredOnlineBaseUrl();
    if (BaseUrl.IsEmpty() && DominoOnlineEndpoint::IsAllowedByCurrentBuild(DominoOnlineEndpoint::CompiledStagingBaseUrl))
        BaseUrl = DominoOnlineEndpoint::CompiledStagingBaseUrl;
    if (BaseUrl.IsEmpty()) return;
    BaseUrl.RemoveFromEnd(TEXT("/"));

    RegionProbeRequest = FHttpModule::Get().CreateRequest();
    if (!RegionProbeRequest.IsValid()) return;
    RegionProbeRequest->SetURL(BaseUrl + TEXT("/health"));
    RegionProbeRequest->SetVerb(TEXT("GET"));
    RegionProbeRequest->SetTimeout(5.0f);
    TWeakObjectPtr<UDominoBrandTransitionSubsystem> WeakSelf(this);
    RegionProbeRequest->OnProcessRequestComplete().BindLambda(
        [WeakSelf](FHttpRequestPtr, FHttpResponsePtr Response, bool bSucceeded)
        {
            if (!WeakSelf.IsValid()) return;
            WeakSelf->RegionProbeRequest.Reset();
            if (!bSucceeded || !Response.IsValid() || Response->GetResponseCode() != 200) return;
            TSharedPtr<FJsonObject> Root;
            auto Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
            if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) return;
            FString BrandField, Country, Colo;
            Root->TryGetStringField(TEXT("brand"), BrandField);
            Root->TryGetStringField(TEXT("country"), Country);
            Root->TryGetStringField(TEXT("colo"), Colo);
            if (BrandField.IsEmpty() && Country.IsEmpty() && Colo.IsEmpty()) return;
            const EDominoBrandRegion Resolved = ResolveRegionFromServerResponse(BrandField, Country, Colo);
            WeakSelf->ApplyBrandRegion(Resolved, true);
        });
    RegionProbeRequest->ProcessRequest();
}

void UDominoBrandTransitionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(IsRunningDedicatedServer())return;
    AzLogo=LoadObject<UTexture2D>(nullptr,AzBrandTexturePath);
    GlobalLogo=LoadObject<UTexture2D>(nullptr,GlobalBrandTexturePath);
    if(!AzLogo && !GlobalLogo){UE_LOG(LogTemp,Error,TEXT("Official DOMINONLINE brand texture is missing"));return;}
    EDominoBrandRegion InitialRegion=EDominoBrandRegion::Global;
    bool bHasCliOverride=false;
    FString Override;
    if(FParse::Value(FCommandLine::Get(),TEXT("DominonlineBrand="),Override) && TryParseBrandRegionToken(Override,InitialRegion))
    {
        bHasCliOverride=true;
    }
    else if(GConfig)
    {
        FString Cached;
        if(GConfig->GetString(BrandConfigSection,BrandConfigKey,Cached,GGameUserSettingsIni))
            TryParseBrandRegionToken(Cached,InitialRegion);
    }
    ViewData=MakeShared<FDominoBrandSlateData>();
    ApplyBrandRegion(InitialRegion,false);
    auto* FontSample=NewObject<UTextBlock>(this);DominoPresentationStyle::Text(FontSample,18);ViewData->Font=FontSample->GetFont();
    ViewData->Brush.ImageSize=FVector2D(1024,1024);ViewData->Brush.DrawAs=ESlateBrushDrawType::Image;
    ViewData->VideoBrush.ImageSize=FVector2D(1920,1080);ViewData->VideoBrush.DrawAs=ESlateBrushDrawType::Image;
    PreMapHandle=FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this,&ThisClass::PreMap);
    PostMapHandle=FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this,&ThisClass::PostMap);
    if(GEngine)
    {
        NetworkFailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&ThisClass::NetworkFailure);
        TravelFailureHandle=GEngine->OnTravelFailure().AddUObject(this,&ThisClass::TravelFailure);
    }
    TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this,&ThisClass::Tick));
    if(!bHasCliOverride) ProbeServerBrandRegion();
}
void UDominoBrandTransitionSubsystem::Deinitialize()
{
    if(RegionProbeRequest.IsValid()){RegionProbeRequest->CancelRequest();RegionProbeRequest.Reset();}
    DismissIntro();Cancel();FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
    FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreMapHandle);FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostMapHandle);
    if(GEngine){GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);GEngine->OnTravelFailure().Remove(TravelFailureHandle);}
    ViewData.Reset();Logo=nullptr;AzLogo=nullptr;GlobalLogo=nullptr;VideoSource=nullptr;VideoTexture=nullptr;VideoPlayer=nullptr;Super::Deinitialize();
}
void UDominoBrandTransitionSubsystem::Begin(EDominoBrandDestination Target,bool bMapTravel)
{
    if(!ViewData || !FSlateApplication::IsInitialized())return;
    Destination=Target;bAwaitingMap=bMapTravel;
    Fade.Begin(FPlatformTime::Seconds());ViewData->Alpha=0;
    ViewData->CanCancel=false;
    ViewData->CancelAction=[Weak=TWeakObjectPtr<UDominoBrandTransitionSubsystem>(this)]
    {if(Weak.IsValid())Weak->CancelAndReturnToMenu();};
    ViewData->Message=DominoText::Text(Target==EDominoBrandDestination::MainMenu?TEXT("Returning to main menu…"):
        Target==EDominoBrandDestination::Lobby?TEXT("Opening your table…"):TEXT("Loading…"));
    Attach();
}
void UDominoBrandTransitionSubsystem::Attach()
{
    auto* Viewport=GetGameInstance()->GetGameViewportClient();if(!Viewport || !ViewData)return;
    if(!Overlay)Overlay=SNew(SOfficialBrandScreen).Data(ViewData).LoadingThread(false);
    // Remove before adding: LoadMap can clear viewport content while keeping
    // the same GameViewportClient alive. Never stack a second input blocker.
    if(auto* Old=AttachedViewport.Get())Old->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(),10000);AttachedViewport=Viewport;
    if(FSlateApplication::IsInitialized())FSlateApplication::Get().SetUserFocus(0,Overlay,EFocusCause::SetDirectly);
}
void UDominoBrandTransitionSubsystem::EnsureVideo()
{
    if(bVideoUnavailable || bVideoOpened || !ViewData || !Overlay)return;
    // The engine loading screen owns the viewport until its playback ends.
    if(IsMoviePlayerEnabled() && GetMoviePlayer()->IsMovieCurrentlyPlaying())return;
    const FString Path=FPaths::ProjectContentDir()/TEXT("Movies/Loading.mp4");
    // No file (or no renderer, e.g. headless tests): keep the logo screen forever.
    if(!FApp::CanEverRender() || !FPaths::FileExists(Path)){bVideoUnavailable=true;return;}
    if(!VideoPlayer)
    {
        VideoPlayer=NewObject<UMediaPlayer>(this);
        VideoPlayer->PlayOnOpen=true;
        VideoPlayer->SetLooping(true);
        VideoTexture=NewObject<UMediaTexture>(this);
        VideoTexture->AutoClear=true;
        VideoTexture->SetMediaPlayer(VideoPlayer);
        VideoTexture->UpdateResource();
        VideoSource=NewObject<UFileMediaSource>(this);
        VideoSource->SetFilePath(Path);
        ViewData->VideoBrush.SetResourceObject(VideoTexture);
    }
    bVideoOpened=VideoPlayer->OpenSource(VideoSource);
    if(!bVideoOpened)
    {
        UE_LOG(LogTemp,Warning,TEXT("Loading video could not be opened: %s"),*Path);
        bVideoUnavailable=true;
    }
}
void UDominoBrandTransitionSubsystem::UpdateVideo(double Now)
{
    if(!ViewData || bVideoUnavailable)return;
    // Once the destination is ready the overlay is already fading out; do not
    // spin up a decoder for a screen that is about to disappear.
    if(!bVideoOpened && Fade.Ready<0)EnsureVideo();
    if(!bVideoOpened || !VideoPlayer || !VideoTexture)return;
    if(VideoPlayer->HasError())
    {
        UE_LOG(LogTemp,Warning,TEXT("Loading video failed while playing; falling back to the logo screen"));
        StopVideo();bVideoUnavailable=true;return;
    }
    const float Width=VideoTexture->GetSurfaceWidth(),Height=VideoTexture->GetSurfaceHeight();
    if(Width>0 && Height>0)ViewData->VideoBrush.ImageSize=FVector2D(Width,Height);
    // Reveal only once a frame is really on screen. The latch is not cleared on
    // loop restarts, so the video never flickers back to the logo.
    if(!ViewData->VideoFade.IsReady() && Width>0 && Height>0 && VideoPlayer->IsPlaying() && VideoPlayer->GetTime()>FTimespan::Zero())
        ViewData->VideoFade.MarkReady(Now);
}
void UDominoBrandTransitionSubsystem::StopVideo()
{
    if(VideoPlayer && bVideoOpened)VideoPlayer->Close();
    bVideoOpened=false;
    if(ViewData)ViewData->VideoFade.Reset();
}
void UDominoBrandTransitionSubsystem::Cancel()
{
    Fade.Cancel();bAwaitingMap=false;StopVideo();
    if(Overlay && FSlateApplication::IsInitialized() && FSlateApplication::Get().GetUserFocusedWidget(0)==Overlay)
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    if(Overlay)if(auto* Viewport=AttachedViewport.Get())Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();AttachedViewport.Reset();
    if(ViewData)ViewData->Alpha=0;
    if(IsMoviePlayerEnabled() && GetMoviePlayer()->IsMovieCurrentlyPlaying())GetMoviePlayer()->StopMovie();
}
void UDominoBrandTransitionSubsystem::CancelAndReturnToMenu()
{
    auto* World=GetGameInstance()->GetWorld();
    // Abort the pending transport before local menu travel. Otherwise a
    // late host response can resume a join after the user cancelled it.
    if(GEngine && World)GEngine->CancelPending(World);
    Cancel();
    if(auto* PC=Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))PC->ReturnToMainMenu();
}
void UDominoBrandTransitionSubsystem::PreMap(const FWorldContext& Context,const FString&)
{
    if(Context.OwningGameInstance!=GetGameInstance() || !ViewData)return;
    if(!Fade.Active)Begin(EDominoBrandDestination::Automatic,true);
    bAwaitingMap=true;
    DismissIntro();
    if(IsMoviePlayerEnabled() && !GetMoviePlayer()->IsMovieCurrentlyPlaying())
    {
        // Separate immutable data/widget for the loading thread. No UWorld,
        // accounts, network calls or live game-thread Slate attributes here.
        auto Loading=MakeShared<FDominoBrandSlateData>();Loading->Brush=ViewData->Brush;Loading->Message=ViewData->Message;Loading->Font=ViewData->Font;
        FLoadingScreenAttributes Screen;Screen.bAutoCompleteWhenLoadingCompletes=true;
        Screen.bWaitForManualStop=false;Screen.bMoviesAreSkippable=false;Screen.MinimumLoadingScreenDisplayTime=-1;
        Screen.WidgetLoadingScreen=SNew(SOfficialBrandScreen).Data(Loading).LoadingThread(true);
        GetMoviePlayer()->SetupLoadingScreen(Screen);
    }
}
void UDominoBrandTransitionSubsystem::PostMap(UWorld* World)
{
    if(!World || World->GetGameInstance()!=GetGameInstance())return;
    TryStartIntro(World);
    if(!Fade.Active)return;
#if WITH_DEV_AUTOMATION_TESTS
    ++MapLoadCountForTest;
#endif
    bAwaitingMap=false;
    // The loading screen's Slate thread stops before the first resumed draw;
    // refresh opacity here rather than waiting for the next core ticker.
    if(ViewData)ViewData->Alpha=Fade.Opacity(FPlatformTime::Seconds());
    Attach();
    if(IntroOverlay)FSlateApplication::Get().SetUserFocus(0,IntroOverlay,EFocusCause::SetDirectly);
}

void UDominoBrandTransitionSubsystem::TryStartIntro(UWorld* World)
{
    if(bStartupIntroConsidered || World->WorldType!=EWorldType::Game)return;
    bStartupIntroConsidered=true;
    auto* Viewport=GetGameInstance()->GetGameViewportClient();
    if(!Viewport || !ViewData || World->GetNetMode()!=NM_Standalone || FApp::IsUnattended() ||
        !FApp::CanEverRender() || !FSlateApplication::IsInitialized())return;

    const FString Movies=FPaths::ProjectContentDir()/TEXT("Movies");
    const FString Movie=Movies/TEXT("Intro.mp4");
    const FString Still=Movies/TEXT("IntroHold.png");
    if(!FPaths::FileExists(Movie) || !FPaths::FileExists(Still))return;
    IntroStill=UKismetRenderingLibrary::ImportFileAsTexture2D(this,Still);
    if(!IntroStill)return;

    IntroPlayer=NewObject<UMediaPlayer>(this);
    IntroPlayer->PlayOnOpen=true;
    IntroPlayer->OnEndReached.AddDynamic(this,&ThisClass::OnIntroEndReached);
    IntroVideo=NewObject<UMediaTexture>(this);
    IntroVideo->AutoClear=false;
    IntroVideo->SetMediaPlayer(IntroPlayer);
    IntroVideo->UpdateResource();
    IntroSource=NewObject<UFileMediaSource>(this);
    IntroSource->SetFilePath(Movie);

    IntroData=MakeShared<FDominoIntroSlateData>();
    IntroData->Video.ImageSize=IntroData->Still.ImageSize=FVector2D(1280,720);
    IntroData->Video.DrawAs=IntroData->Still.DrawAs=ESlateBrushDrawType::Image;
    IntroData->Video.SetResourceObject(IntroVideo);
    IntroData->Still.SetResourceObject(IntroStill);
    IntroData->OpenedAt=FPlatformTime::Seconds();
    if(!IntroPlayer->OpenSource(IntroSource))IntroData->HeldAt=IntroData->OpenedAt;

    FSlateFontInfo Font=ViewData->Font;
    Font.Size=18;
    IntroPreviousFocus=FSlateApplication::Get().GetUserFocusedWidget(0);
    IntroOverlay=SNew(SDominoStartupIntro).Data(IntroData).Font(Font)
        .OnDismiss(FSimpleDelegate::CreateUObject(this,&ThisClass::DismissIntro));
    IntroViewport=Viewport;
    Viewport->AddViewportWidgetContent(IntroOverlay.ToSharedRef(),20000);
    FSlateApplication::Get().SetUserFocus(0,IntroOverlay,EFocusCause::SetDirectly);
}

void UDominoBrandTransitionSubsystem::UpdateIntro(double Now)
{
    if(!IntroData || IntroData->HeldAt>=0 || !IntroPlayer)return;
    // The independent still stays available after the decoder releases its
    // video frame. An open/decoder failure also lands on the same touch gate.
    if(bIntroEnded || IntroPlayer->HasError() || Now-IntroData->OpenedAt>=8.0)
    {
        IntroData->HeldAt=Now;
        IntroPlayer->Close();
    }
}

void UDominoBrandTransitionSubsystem::OnIntroEndReached()
{
    bIntroEnded=true;
}

void UDominoBrandTransitionSubsystem::DismissIntro()
{
    if(!IntroOverlay)return;
    if(auto* Viewport=IntroViewport.Get())Viewport->RemoveViewportWidgetContent(IntroOverlay.ToSharedRef());
    if(FSlateApplication::IsInitialized())
        if(auto Previous=IntroPreviousFocus.Pin())
            FSlateApplication::Get().SetUserFocus(0,Previous,EFocusCause::SetDirectly);
    IntroOverlay.Reset();IntroViewport.Reset();IntroPreviousFocus.Reset();IntroData.Reset();
    IntroPlayer->OnEndReached.RemoveDynamic(this,&ThisClass::OnIntroEndReached);
    IntroPlayer->Close();
    IntroPlayer=nullptr;IntroVideo=nullptr;IntroSource=nullptr;IntroStill=nullptr;
}
bool UDominoBrandTransitionSubsystem::IsDestinationReady()const
{
    const auto* World=GetGameInstance()->GetWorld();
    const auto* PC=World?Cast<ADominoPlayerController>(World->GetFirstPlayerController()):nullptr;
    if(bAwaitingMap || !World || !World->HasBegunPlay() || !PC || !PC->IsLocalController())return false;
    const auto* State=PC->GetPresentationState();
    const auto* Player=PC->GetPresentationPlayer();
    if(!State || !Player || !PC->GetPrototypeHUDWidget())return false;
    if(Destination==EDominoBrandDestination::MainMenu)return PC->IsShowingMainMenu();
    if(Destination==EDominoBrandDestination::Lobby)return !PC->IsShowingMainMenu() && State->bSeatSelectionLobby && State->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers;
    // Reveal the existing shuffle once replicated gameplay and HUD are ready.
    // Its presentation animation should remain visible, not hold this overlay.
    if(Destination==EDominoBrandDestination::Gameplay)return !PC->IsShowingMainMenu() &&
        (PC->IsInitialShuffleReady() || (State->bHandActive && !Player->PrivateHand.IsEmpty()));
    return PC->IsShowingMainMenu() || (!PC->IsShowingMainMenu() && (State->bSeatSelectionLobby || !Player->PrivateHand.IsEmpty()));
}
bool UDominoBrandTransitionSubsystem::Tick(float)
{
    const double Now=FPlatformTime::Seconds();
    UpdateIntro(Now);
    if(!Fade.Active)return true;
    if(IsDestinationReady())Fade.DestinationReady(Now);
    if(Fade.Finished(Now))
    {
#if WITH_DEV_AUTOMATION_TESTS
        ++CompletedCountForTest;
#endif
        Cancel();return true;
    }
    if(!IntroOverlay)UpdateVideo(Now);
    if(ViewData)ViewData->Alpha=Fade.Opacity(Now);
    // Keep waiting for actual readiness. If a connection stalls, expose a local
    // escape route rather than removing the screen onto an unready destination.
    if(ViewData)ViewData->CanCancel=Now-Fade.Began>8;
    return true;
}
void UDominoBrandTransitionSubsystem::NetworkFailure(UWorld* World,UNetDriver*,ENetworkFailure::Type Type,const FString&)
{
    if(World && World->GetGameInstance()!=GetGameInstance())return;
    // An unrelated remote player's disconnect must not cancel the host view.
    if(World && World->GetNetMode()==NM_ListenServer && (Type==ENetworkFailure::ConnectionLost || Type==ENetworkFailure::ConnectionTimeout || Type==ENetworkFailure::NetGuidMismatch || Type==ENetworkFailure::NetChecksumMismatch))return;
    Cancel();
}
void UDominoBrandTransitionSubsystem::TravelFailure(UWorld* World,ETravelFailure::Type,const FString&)
{if(!World || World->GetGameInstance()==GetGameInstance())Cancel();}
