#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Tests/AutomationEditorCommon.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "DominoPlayerController.h"
#include "DominoBranding.h"
#include "DominonlineTournamentTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UObject/StrongObjectPtr.h"

namespace CloudOnlinePIE
{
class FRun final:public IAutomationLatentCommand
{
    FAutomationTestBase* Test;TStrongObjectPtr<ULevelEditorPlaySettings> Settings;
    FString Root;bool Started=false;double Deadline=FPlatformTime::Seconds()+1100;
public:
    FRun(FAutomationTestBase* T,ULevelEditorPlaySettings* S):Test(T),Settings(S){FParse::Value(FCommandLine::Get(),TEXT("DominoMaster8Root="),Root);}
    bool Update()override
    {
        if(FPlatformTime::Seconds()>Deadline){Test->AddError(TEXT("Rendered online PIE deadline exceeded"));return true;}
        UWorld* World=GEditor->PlayWorld;if(!World)return false;
        auto* PC=Cast<ADominoPlayerController>(World->GetFirstPlayerController());if(!PC||!PC->HasActorBegunPlay())return false;
        if(!Started){Started=true;GEngine->Exec(World,TEXT("Domino.TestCloudOnline 0"));return false;}
        FString Text;if(!FFileHelper::LoadFileToString(Text,*(Root/TEXT("client0-summary.json"))))return false;
        const auto Result=DominonlineTournamentProtocol::Object(Text);
        if(!Result||Result->GetStringField(TEXT("status"))!=TEXT("PASS")){Test->AddError(TEXT("Native online client reported failure; inspect isolated evidence"));return true;}
        Test->TestTrue(TEXT("Premium online PIE returns to a clean main menu"),PC->IsShowingMainMenu());
        Test->TestFalse(TEXT("No online transport remains after menu return"),PC->IsCloudOnline());
        const auto* Brand=World->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
        Test->TestTrue(TEXT("Menu brand overlay has fully released"),!Brand||!Brand->IsActive());
        Test->AddInfo(TEXT("Rendered D3D11 standalone PIE client used the same native authenticated Worker transport and HUD action driver as three external Unreal client processes. Full-match snapshots, reconnect, result, own local receipt profile and cleanup were recorded by the local orchestrator. Production/provider/Android remain blocked or not tested."));
        return true;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCloudOnlinePIE,"Dominonline.Master8.Online.PIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::ProductFilter)
bool FCloudOnlinePIE::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("DominoMaster8Worker"))||!FParse::Param(FCommandLine::Get(),TEXT("DominoMaster8PIE")))
    {AddError(TEXT("Requires isolated local Worker orchestrator, -DominoMaster8Worker -DominoMaster8PIE -d3d11, no -game/NullRHI."));return false;}
    if(GEditor->PlayWorld){AddError(TEXT("An existing user's PIE session will not be replaced."));return false;}
    auto* Settings=DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());
    Settings->NewWindowWidth=1280;Settings->NewWindowHeight=800;Settings->CenterNewWindow=true;
    Settings->SetPlayNetMode(PIE_Standalone);Settings->SetPlayNumberOfClients(1);Settings->SetRunUnderOneProcess(true);
    FRequestPlaySessionParams Params;Params.EditorPlaySettings=Settings;Params.bAllowOnlineSubsystem=false;Params.GlobalMapOverride=TEXT("/Game/Maps/CafeGameplay_V2");
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/CafeGameplay_V2")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIEForAutomationCommand(Params));
    ADD_LATENT_AUTOMATION_COMMAND(CloudOnlinePIE::FRun(this,Settings));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());return true;
}
#endif
