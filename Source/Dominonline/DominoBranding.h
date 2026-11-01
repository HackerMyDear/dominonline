#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "DominoBranding.generated.h"

class UTexture2D;
class UGameViewportClient;
class SWidget;
struct FWorldContext;
class UNetDriver;

enum class EDominoBrandDestination : uint8 { Automatic, MainMenu, Lobby, Gameplay };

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
#if WITH_DEV_AUTOMATION_TESTS
    void MarkReadyForTest(){bAwaitingMap=false;Fade.DestinationReady(FPlatformTime::Seconds());}
    int32 MapLoadCountForTest=0;
    int32 CompletedCountForTest=0;
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Logo;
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
};
