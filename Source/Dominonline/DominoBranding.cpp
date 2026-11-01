#include "DominoBranding.h"
#include "DominoText.h"
#include "DominoPlayerController.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "DominoPresentationStyle.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "MoviePlayer.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"

struct FDominoBrandSlateData
{
    FSlateBrush Brush;
    FText Message;
    FSlateFontInfo Font;
    bool CanCancel=false;
    TFunction<void()> CancelAction;
    float Alpha=0;
};
namespace
{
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
            ChildSlot[
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.010f,.010f,.010f,1)).Padding(28)
                [SNew(SSafeZone).IsTitleSafe(true)[
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(SBox).WidthOverride_Lambda([this]{return LogoEdge();}).HeightOverride_Lambda([this]{return LogoEdge();})
                        [SNew(SImage).Image(&Data->Brush).ColorAndOpacity_Lambda([this]{return FLinearColor(1,1,1,bLoadingThread?FMath::Clamp(float((FPlatformTime::Seconds()-Began)/.12),0.f,1.f):1.f);})]]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,28).HAlign(HAlign_Center)
                    [SNew(STextBlock).Text_Lambda([this]{return Data->Message;}).Font(Data->Font)
                        .ColorAndOpacity(FLinearColor(.65f,.43f,.20f)).Justification(ETextJustify::Center)]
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
    };
}

void UDominoBrandTransitionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(IsRunningDedicatedServer())return;
    Logo=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Branding/T_Official_Dominonline.T_Official_Dominonline"));
    if(!Logo){UE_LOG(LogTemp,Error,TEXT("Official DOMINONLINE brand texture is missing"));return;}
    ViewData=MakeShared<FDominoBrandSlateData>();ViewData->Brush.SetResourceObject(Logo);
    auto* FontSample=NewObject<UTextBlock>(this);DominoPresentationStyle::Text(FontSample,18);ViewData->Font=FontSample->GetFont();
    ViewData->Brush.ImageSize=FVector2D(1024,1024);ViewData->Brush.DrawAs=ESlateBrushDrawType::Image;
    PreMapHandle=FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this,&ThisClass::PreMap);
    PostMapHandle=FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this,&ThisClass::PostMap);
    if(GEngine)
    {
        NetworkFailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&ThisClass::NetworkFailure);
        TravelFailureHandle=GEngine->OnTravelFailure().AddUObject(this,&ThisClass::TravelFailure);
    }
    TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this,&ThisClass::Tick));
}
void UDominoBrandTransitionSubsystem::Deinitialize()
{
    Cancel();FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
    FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreMapHandle);FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostMapHandle);
    if(GEngine){GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);GEngine->OnTravelFailure().Remove(TravelFailureHandle);}
    ViewData.Reset();Logo=nullptr;Super::Deinitialize();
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
void UDominoBrandTransitionSubsystem::Cancel()
{
    Fade.Cancel();bAwaitingMap=false;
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
    if(IsMoviePlayerEnabled())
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
    if(!World || World->GetGameInstance()!=GetGameInstance() || !Fade.Active)return;
#if WITH_DEV_AUTOMATION_TESTS
    ++MapLoadCountForTest;
#endif
    bAwaitingMap=false;
    // The loading screen's Slate thread stops before the first resumed draw;
    // refresh opacity here rather than waiting for the next core ticker.
    if(ViewData)ViewData->Alpha=Fade.Opacity(FPlatformTime::Seconds());
    Attach();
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
    if(!Fade.Active)return true;
    const double Now=FPlatformTime::Seconds();
    if(IsDestinationReady())Fade.DestinationReady(Now);
    if(Fade.Finished(Now))
    {
#if WITH_DEV_AUTOMATION_TESTS
        ++CompletedCountForTest;
#endif
        Cancel();return true;
    }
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
