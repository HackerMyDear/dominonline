#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "DominoBranding.generated.h"

class UTexture2D;
class UMediaPlayer;
class UMediaTexture;
class UFileMediaSource;
class UGameViewportClient;
class SWidget;
struct FWorldContext;
class UNetDriver;
class IHttpRequest;

enum class EDominoBrandDestination : uint8 { Automatic, MainMenu, Lobby, Gameplay };
enum class EDominoBrandRegion : uint8 { Global, Azerbaijan };
DECLARE_MULTICAST_DELEGATE_OneParam(FDominoBrandLogoChanged, UTexture2D*);

/** Pure presentation clock: readiness owns dismissal, never an arbitrary hold. */
struct FDominoBrandFade
{
    bool Active=false;
    double Began=0,Ready=-1;
    float ReadyOpacity=1;
    void Begin(double Now){Active=true;Began=Now;Ready=-1;ReadyOpacity=1;}
    float Opacity(double Now) const
    {
        if(!Active)return 0;
        const bool In=Ready<0 || Now<Ready;
        const float T=FMath::Clamp(float((In?Now-Began:Now-Ready)/(In?.12:.18)),0.f,1.f);
        const float Smooth=T*T*(3.f-2.f*T);
        return In?Smooth:ReadyOpacity*(1.f-Smooth);
    }
    void DestinationReady(double Now){if(Active&&Ready<0){ReadyOpacity=1;Ready=FMath::Max(Now,Began+.12);}}
    bool Finished(double Now)const{return !Active || (Ready>=0 && Now-Ready>=.18);}
    void Cancel(){Active=false;}
};

/**
 * Fade-in clock for the optional loading video (Content/Movies/Loading.mp4).
 * It only becomes ready once the first video frame is really playing, so the
 * logo stays visible while the file opens and whenever the video is missing.
 */
struct FDominoBrandVideoFade
{
    double Ready=-1;
    void MarkReady(double Now){if(Ready<0)Ready=Now;}
    void Reset(){Ready=-1;}
    bool IsReady()const{return Ready>=0;}
    float Opacity(double Now)const
    {
        if(Ready<0)return 0;
        const float T=FMath::Clamp(float((Now-Ready)/.25),0.f,1.f);
        return T*T*(3.f-2.f*T);
    }
};

/** Lives across local and client map travel; does not mutate accounts or rooms. */
UCLASS()
class DOMINONLINE_API UDominoBrandTransitionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;
    void Begin(EDominoBrandDestination Target=EDominoBrandDestination::Automatic,bool bMapTravel=false);
    void Cancel();
    void CancelAndReturnToMenu();
    bool IsActive()const{return Fade.Active;}
    EDominoBrandDestination GetDestination()const{return Destination;}
    UTexture2D* GetLogo()const{return Logo;}
    UTexture2D* GetAzerbaijanLogo()const{return AzLogo;}
    UTexture2D* GetGlobalLogo()const{return GlobalLogo;}
    EDominoBrandRegion GetBrandRegion()const{return BrandRegion;}
    void SetBrandRegionForServer(EDominoBrandRegion NewRegion,bool bPersist=false);
    static EDominoBrandRegion ResolveRegionFromServerResponse(const FString& BrandField,const FString& Country,const FString& Colo);
    static UTexture2D* ResolveActiveLogo(const UObject* WorldContextObject);
    FDominoBrandLogoChanged OnBrandLogoChanged;
#if WITH_DEV_AUTOMATION_TESTS
    void MarkReadyForTest(){bAwaitingMap=false;Fade.DestinationReady(FPlatformTime::Seconds());}
    int32 MapLoadCountForTest=0;
    int32 CompletedCountForTest=0;
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Logo;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> AzLogo;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> GlobalLogo;
    EDominoBrandRegion BrandRegion=EDominoBrandRegion::Global;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> RegionProbeRequest;
    // Optional loading video. Created lazily, only when Content/Movies/Loading.mp4 exists.
    UPROPERTY(Transient) TObjectPtr<UMediaPlayer> VideoPlayer;
    UPROPERTY(Transient) TObjectPtr<UMediaTexture> VideoTexture;
    UPROPERTY(Transient) TObjectPtr<UFileMediaSource> VideoSource;
    UPROPERTY(Transient) TObjectPtr<UMediaPlayer> IntroPlayer;
    UPROPERTY(Transient) TObjectPtr<UMediaTexture> IntroVideo;
    UPROPERTY(Transient) TObjectPtr<UFileMediaSource> IntroSource;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> IntroStill;
    TSharedPtr<SWidget> IntroOverlay;
    TWeakPtr<SWidget> IntroPreviousFocus;
    TWeakObjectPtr<UGameViewportClient> IntroViewport;
    TSharedPtr<struct FDominoIntroSlateData> IntroData;
    bool bStartupIntroConsidered=false;
    bool bIntroEnded=false;
    bool bVideoOpened=false;
    bool bVideoUnavailable=false;
    TSharedPtr<struct FDominoBrandSlateData> ViewData;
    TSharedPtr<SWidget> Overlay;
    TWeakObjectPtr<UGameViewportClient> AttachedViewport;
    FDominoBrandFade Fade;
    EDominoBrandDestination Destination=EDominoBrandDestination::Automatic;
    bool bAwaitingMap=false;
    FDelegateHandle PreMapHandle,PostMapHandle,NetworkFailureHandle,TravelFailureHandle;
    FTSTicker::FDelegateHandle TickHandle;
    void PreMap(const FWorldContext& Context,const FString& Name);
    void PostMap(UWorld* World);
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Error);
    void TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error);
    bool Tick(float Delta);
    bool IsDestinationReady()const;
    void Attach();
    void EnsureVideo();
    void UpdateVideo(double Now);
    void StopVideo();
    void TryStartIntro(UWorld* World);
    void UpdateIntro(double Now);
    void DismissIntro();
    void ApplyBrandRegion(EDominoBrandRegion NewRegion,bool bPersist);
    void ProbeServerBrandRegion();
    UFUNCTION() void OnIntroEndReached();
};
