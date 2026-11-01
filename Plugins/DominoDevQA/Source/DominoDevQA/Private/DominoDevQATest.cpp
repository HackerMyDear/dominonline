#if !UE_BUILD_SHIPPING && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoDevActions.h"
#include "DominoDevPanelWidget.h"
#include "DominoPlayerController.h"
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDevPolicyTest,"Dominonline.Master10_3.Policy",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoDevPolicyTest::RunTest(const FString&)
{
    for(int32 Mask=0;Mask<64;++Mask)
        TestEqual(TEXT("Only standalone, local authority, explicit bots, no account/network/managed match may mutate"),FDominoDevActions::Policy(Mask&1,Mask&2,Mask&4,Mask&8,Mask&16,Mask&32),Mask==7);
    for(auto Action:{EDominoDevAction::EndRound,EDominoDevAction::NextTurn,EDominoDevAction::AutoBots,EDominoDevAction::AddTile})
        TestFalse(TEXT("Every direct action fails closed without an authorized controller"),FDominoDevActions::Execute(nullptr,Action));
    return true;
}
namespace {
struct FDevRuntime final : IAutomationLatentCommand
{
    FAutomationTestBase* Test;double Began=FPlatformTime::Seconds(),Next=0;int32 Phase=0;bool Capture=false;
    TWeakObjectPtr<ADominoPlayerController> C;TWeakObjectPtr<UDominoDevPanelWidget> Panel;FString Root,PreviousLanguage;int32 Serial=0;
    explicit FDevRuntime(FAutomationTestBase* T):Test(T){Capture=FParse::Value(FCommandLine::Get(),TEXT("Master103Screens="),Root);}
    void Shot(const TCHAR* Name,int32 Width,int32 Height)
    {
        if(!Capture)return;int32 X=0,Y=0;C->GetViewportSize(X,Y);Test->TestEqual(TEXT("Capture width"),X,Width);Test->TestEqual(TEXT("Capture height"),Y,Height);
        if(Panel.IsValid()&&Panel->IsExpanded())
            for(const FName Name:{FName(TEXT("DevEndRound")),FName(TEXT("DevNextTurn")),FName(TEXT("DevAutoBots")),FName(TEXT("DevAddTile"))})
                if(auto* Button=Cast<UButton>(Panel->WidgetTree->FindWidget(Name)))
                    if(auto* Caption=Cast<UTextBlock>(Button->GetContent()))
                        Test->TestTrue(TEXT("Wrapped QA caption fits allocated height"),Caption->GetDesiredSize().Y<=Caption->GetCachedGeometry().GetLocalSize().Y+1.f);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Root,FString(Name)+TEXT(".png")),true,false);Next=FPlatformTime::Seconds()+1;
    }
    void Resize(int32 X,int32 Y){C->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),X,Y),false);C->ApplyPresentationViewport({X,Y});Next=FPlatformTime::Seconds()+2;}
    bool Update() override
    {
        if(FPlatformTime::Seconds()<Next)return false;
        if(FPlatformTime::Seconds()-Began>90){Test->AddError(TEXT("Local developer QA runtime timed out"));return true;}
        if(Phase==0)
        {
            for(const auto& Context:GEngine->GetWorldContexts())if(auto* W=Context.World();W&&W->IsGameWorld())if(auto* P=Cast<ADominoPlayerController>(W->GetFirstPlayerController());P&&P->IsLocalController())C=P;
            if(!C.IsValid())return false;auto* A=C->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
            if(!A||A->HasSession()){Test->AddError(TEXT("QA fixture refuses an authenticated account"));return true;}
            PreviousLanguage=DominoText::GetLanguage();DominoText::SetLanguage(TEXT("az"),FString());
            A->SignInAsGuest();C->StartVsComputerFromMainMenu();Phase=1;return false;
        }
        if(!C.IsValid())return true;
        auto* M=C->GetWorld()->GetAuthGameMode<ADominoGameMode>();auto* S=C->GetWorld()->GetGameState<ADominoGameState>();
        if(Phase==1)
        {
            if(!FDominoDevActions::CanMutate(C.Get())||C->IsGameplayPresentationBusy())return false;
            Test->TestTrue(TEXT("First force-turn retains a legal mandatory opening"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::NextTurn));
            int32 Before=M->GetCurrentPlayerIndex();Test->TestTrue(TEXT("Force next turn succeeds"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::NextTurn));
            Test->TestEqual(TEXT("Turn rotates exactly once after opening"),M->GetCurrentPlayerIndex(),(Before+1)%4);
            for(int32 I=0;I<4&&!M->ShouldBotActForCurrentTurn(M->GetCurrentPlayerIndex());++I)FDominoDevActions::Execute(C.Get(),EDominoDevAction::NextTurn);
            const int32 Played=M->GetAuthoritativeBoard().GetPlayedTileCount();
            Test->TestTrue(TEXT("Bot turns execute synchronously without delay"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::AutoBots));
            Test->TestTrue(TEXT("Bots advance the board in the same call"),M->GetAuthoritativeBoard().GetPlayedTileCount()>Played);
            const int32 Seat=C->GetPlayerState<ADominoPlayerState>()->SeatIndex,Count=M->GetServerHandTileCount(Seat);
            Test->TestTrue(TEXT("Add tile transfers a physical tile from a bot"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::AddTile));
            Test->TestEqual(TEXT("Local hand gains exactly one tile"),M->GetServerHandTileCount(Seat),Count+1);
            Test->TestEqual(TEXT("Deck conservation remains 28"),M->GetTotalServerTileCount(),28);
            TSet<int32> Ids;for(int32 I=0;I<4;++I){TArray<FDominoTile> H;M->GetServerHandForSeat(I,H);for(const auto& Tile:H)Ids.Add(FMath::Min(Tile.Left,Tile.Right)*7+FMath::Max(Tile.Left,Tile.Right));}
            for(const auto& Tile:M->GetAuthoritativeBoard().GetPlayedTiles())Ids.Add(FMath::Min(Tile.PhysicalTile.Left,Tile.PhysicalTile.Right)*7+FMath::Max(Tile.PhysicalTile.Left,Tile.PhysicalTile.Right));
            Test->TestEqual(TEXT("No duplicate physical tile was fabricated"),Ids.Num(),28);
            Serial=S->LastHandResult.Serial;
            if(!Capture){Phase=5;return false;}
            for(TObjectIterator<UDominoDevPanelWidget> It;It;++It)if(!It->IsTemplate()&&It->GetWorld()==C->GetWorld()&&It->IsInViewport())Panel=*It;
            if(!Panel.IsValid()){Test->AddError(TEXT("Development module did not attach floating panel"));return true;}
            UGameplayStatics::SetGamePaused(C->GetWorld(),true);C->EnablePausedPresentationForTest();Panel->SetExpanded(false);
            Shot(TEXT("DevPanel_1280x720_Collapsed"),1280,720);Phase=2;return false;
        }
        if(Phase==2){Panel->SetExpanded(true);Next=FPlatformTime::Seconds()+1;Phase=3;return false;}
        if(Phase==3){Shot(TEXT("DevPanel_1280x720_Expanded"),1280,720);Phase=30;return false;}
        if(Phase==30){Resize(540,960);Phase=4;return false;}
        if(Phase==4){Shot(TEXT("DevPanel_540x960_Expanded"),540,960);Phase=40;return false;}
        if(Phase==40){DominoText::SetLanguage(TEXT("en"),FString());Next=FPlatformTime::Seconds()+1;Phase=5;return false;}
        if(Phase==5&&Capture){Shot(TEXT("DevPanel_540x960_English"),540,960);Phase=50;return false;}
        if(Phase==5||Phase==50)
        {
            DominoText::SetLanguage(TEXT("az"),FString());
            Test->TestTrue(TEXT("End Round completes the real local rule calculation"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::EndRound));
            Test->TestTrue(TEXT("Round-end result is published"),S->LastHandResult.Serial>Serial);
            Test->TestFalse(TEXT("Review phase locks further mutation"),FDominoDevActions::CanMutate(C.Get()));
            Test->TestFalse(TEXT("Direct handler also denies a locked phase"),FDominoDevActions::Execute(C.Get(),EDominoDevAction::AddTile));
            if(Capture){Resize(1280,720);Phase=6;return false;}
            Phase=7;
        }
        if(Phase==6){Shot(TEXT("DevPanel_1280x720_RoundEnd"),1280,720);Phase=7;return false;}
        if(Phase==7){if(Panel.IsValid())Panel->SetExpanded(false);UGameplayStatics::SetGamePaused(C->GetWorld(),false);DominoText::SetLanguage(PreviousLanguage,FString());return true;}
        return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDevRuntimeTest,"Dominonline.Master10_3.Runtime",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoDevRuntimeTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("DominoNetworkFixture"))){AddError(TEXT("Requires isolated -game -DominoNetworkFixture map launch"));return false;}
    ADD_LATENT_AUTOMATION_COMMAND(FDevRuntime(this));return true;
}
#endif
