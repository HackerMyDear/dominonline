#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoCharacterPresentation.h"
#include "DominoPlayerController.h"
#include "DominoGameState.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "Interfaces/IHttpRequest.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace Visual3DExpressions
{
class FMemoryStore final : public IDominonlineSessionStore
{
public: bool Load(FString&) override{return false;} bool Save(const FString&) override{return true;} bool Clear() override{return true;}
};
class FNoNetwork final : public IDominonlineAccountTransport
{
public:
    int32 Calls=0;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest,const FString&,const FString&,const FString&,FDominonlineHttpCompletion) override
    {++Calls;return nullptr;}
};
// Rendered inspection supplements the geometry + public-reaction unit tests.
// Lock the idle clock/exposure and compare actual face pixels against neutral,
// so importing shape names without a working GPU morph cannot pass this check.
class FCapture final : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    TWeakObjectPtr<ADominoPlayerController> PC;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<AActor> PreviousTarget;
    TArray<TWeakObjectPtr<ADominoCharacterPresentation>> Characters;
    TArray<FColor> Neutral;
    TSharedRef<FNoNetwork> Network=MakeShared<FNoNetwork>();
    FDelegateHandle Handle;
    FString Output;
    int32 Index=0,Stage=0;
    bool bReceived=false;
    double Deadline=FPlatformTime::Seconds()+150.,Next=0;
    const TCHAR* Poses[4]={TEXT("Neutral"),TEXT("Think"),TEXT("Joy"),TEXT("Disappointed")};
    void Received(int32 Width,int32 Height,const TArray<FColor>& Pixels)
    {
        if(bReceived)return;
        bReceived=true;
        const int32 Role=Index/4,Pose=Index%4;
        const FString Name=FString::Printf(TEXT("%s_%s_ES31"),Role==0?TEXT("Left"):Role==1?TEXT("Across"):TEXT("Right"),Poses[Pose]);
        TArray64<uint8> Png;FImageUtils::PNGCompressImageArray(Width,Height,Pixels,Png);
        Test->TestTrue(TEXT("Expression world pixels saved"),FFileHelper::SaveArrayToFile(Png,*(Output/TEXT("Screens")/(Name+TEXT(".png")))));
        if(Pose==0)Neutral=Pixels;
        else if(Neutral.Num()==Pixels.Num())
        {
            int32 Changed=0;
            // Central face rectangle excludes animated room patrons/background.
            for(int32 Y=Height/4;Y<Height*3/4;++Y)for(int32 X=Width*3/8;X<Width*5/8;++X)
            {
                const int32 I=Y*Width+X;const FColor A=Pixels[I],B=Neutral[I];
                if(FMath::Abs(int32(A.R)-B.R)+FMath::Abs(int32(A.G)-B.G)+FMath::Abs(int32(A.B)-B.B)>12)++Changed;
            }
            Test->AddInfo(FString::Printf(TEXT("%s changed face pixels=%d"),*Name,Changed));
            Test->TestTrue(*FString::Printf(TEXT("%s visibly deforms rendered face"),*Name),Changed>80);
        }
    }
public:
    explicit FCapture(FAutomationTestBase* InTest):Test(InTest)
    {
        Output=FPaths::ProjectSavedDir()/TEXT("Visual3D_Sprint2/Expressions");
        IFileManager::Get().MakeDirectory(*(Output/TEXT("Screens")),true);
    }
    ~FCapture()
    {
        if(Handle.IsValid())UGameViewportClient::OnScreenshotCaptured().Remove(Handle);
        for(auto Weak:Characters)if(auto* Character=Weak.Get())
        {
            Character->SetActorTickEnabled(true);
            if(auto* Mesh=Character->FindComponentByClass<USkeletalMeshComponent>())
            {Mesh->SetPlayRate(1);Mesh->ClearMorphTargets();}
        }
        if(PC.IsValid() && PreviousTarget.IsValid())PC->SetViewTarget(PreviousTarget.Get());
        if(Camera.IsValid())Camera->Destroy();
    }
    virtual bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if(Now>Deadline){Test->AddError(TEXT("Expression render timed out"));return true;}
        if(Now<Next)return false;
        if(!PC.IsValid())
        {
            for(const auto& Context:GEngine->GetWorldContexts())if(UWorld* World=Context.World();World && World->IsGameWorld())
                if(auto* Controller=Cast<ADominoPlayerController>(World->GetFirstPlayerController())){PC=Controller;break;}
            if(!PC.IsValid())return false;
            if(PC->GetWorld()->GetFeatureLevel()!=ERHIFeatureLevel::ES3_1)
            {Test->AddError(TEXT("Expression world is not actually ES3.1"));return true;}
            if(!PC->GetGameInstance())return false;
            auto* Account=PC->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
            if(!Account)return false;
            Account->InstallTestServices(Network,MakeShared<FMemoryStore>());Account->SignInAsGuest();
            PreviousTarget=PC->GetViewTarget();PC->StartVsComputerFromMainMenu();
            Next=Now+3.;return false;
        }
        if(Characters.IsEmpty())
        {
            PC->SetViewMode(EDominoViewMode::ImmersiveSeated);
            if(auto* Mode=PC->GetWorld()->GetAuthGameMode())PC->GetWorld()->GetTimerManager().ClearAllTimersForObject(Mode);
            TArray<TWeakObjectPtr<ADominoCharacterPresentation>> Ready;
            for(auto Role:{EDominoCharacterRole::Left,EDominoCharacterRole::Across,EDominoCharacterRole::Right})
            {
                ADominoCharacterPresentation* Found=nullptr;
                for(TActorIterator<ADominoCharacterPresentation> It(PC->GetWorld());It;++It)if(It->GetRole()==Role && !It->IsHidden()){Found=*It;break;}
                if(!Found || !Found->FindComponentByClass<USkeletalMeshComponent>())return false;
                Ready.Add(Found);
            }
            Characters=MoveTemp(Ready);
            Camera=PC->GetWorld()->SpawnActor<ACameraActor>();
            if(!Camera.IsValid()){Test->AddError(TEXT("Expression camera could not spawn"));return true;}
            auto* Cam=Camera->GetCameraComponent();Cam->SetFieldOfView(50);Cam->bConstrainAspectRatio=false;
            Cam->PostProcessBlendWeight=1;
            // Freeze metering across the four poses; lighting acceptance uses
            // the separate unchanged auto-exposure MobileLighting test.
            Cam->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
            Cam->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
            Cam->PostProcessSettings.AutoExposureMinBrightness=Cam->PostProcessSettings.AutoExposureMaxBrightness=2.f;
            Handle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FCapture::Received);
            for(auto Weak:Characters)if(auto* Character=Weak.Get())
            {Character->SetActorTickEnabled(false);Character->FindComponentByClass<USkeletalMeshComponent>()->SetPlayRate(0);}
        }
        if(Stage==0)
        {
            auto* Character=Characters[Index/4].Get();
            if(!Character || !Camera.IsValid()){Test->AddError(TEXT("Expression subject/camera disappeared before all 12 captures"));return true;}
            auto* Mesh=Character->FindComponentByClass<USkeletalMeshComponent>();
            if(!Mesh){Test->AddError(TEXT("Expression subject lost its skeletal mesh"));return true;}
            const FVector Fwd=Character->GetActorForwardVector();
            const FVector Center=(Mesh->GetSocketLocation(TEXT("CC_Base_L_Eye"))+Mesh->GetSocketLocation(TEXT("CC_Base_R_Eye")))*.5f-FVector(0,0,3.8f)+Fwd*2.2f;
            const FVector Bias=Index/4==1?(Fwd*.94f+FVector(0,-.34f,0)).GetSafeNormal():(Fwd*.68f+FVector(-.73f,0,0)).GetSafeNormal();
            const FVector Location=Center+Bias*56.f+FVector(0,0,3.5f);
            Camera->SetActorLocationAndRotation(Location,(Center-Location).Rotation());PC->SetViewTarget(Camera.Get());
            Mesh->ClearMorphTargets();
            if(Index%4)Mesh->SetMorphTarget(FName(*FString::Printf(TEXT("V3D_%s"),Poses[Index%4])),1.f);
            Stage=1;Next=Now+1.5;return false;
        }
        if(Stage==1)
        {
            PC->PlayerCameraManager->UpdateCamera(0);
            bReceived=false;FScreenshotRequest::RequestScreenshot(Output/TEXT("pending.png"),false,false);
            Stage=2;return false;
        }
        if(!bReceived)return false;
        if(++Index==12){Test->TestEqual(TEXT("Expression inspection performs no account/network requests"),Network->Calls,0);return true;}
        Stage=0;return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DExpressionRenderTest,"Dominonline.Sprint2Visual3D.RenderedExpressions",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DExpressionRenderTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("FeatureLevelES31")) || !FParse::Param(FCommandLine::Get(),TEXT("DominoNetworkFixture")))
    {AddError(TEXT("Requires -game -d3d11 -FeatureLevelES31 -DominoNetworkFixture"));return false;}
    ADD_LATENT_AUTOMATION_COMMAND(Visual3DExpressions::FCapture(this));return true;
}
#endif
