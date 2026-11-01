#if !UE_BUILD_SHIPPING
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "DominoDevPanelWidget.h"
#include "DominoPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/App.h"

class FDominoDevQAModule final : public IModuleInterface
{
    FTSTicker::FDelegateHandle TickHandle;
    TWeakObjectPtr<UDominoDevPanelWidget> Widget;
public:
    void StartupModule() override
    {
        TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
        {
            if(!GEngine||!FApp::CanEverRender())return true;
            for(const FWorldContext& Context:GEngine->GetWorldContexts())
            {
                UWorld* W=Context.World();if(!W||!W->IsGameWorld()||!W->HasBegunPlay())continue;
                auto* C=Cast<ADominoPlayerController>(W->GetFirstPlayerController());if(!C||!C->IsLocalController()||!C->GetLocalPlayer())continue;
                if(Widget.IsValid()&&Widget->GetWorld()!=W){Widget->RemoveFromParent();Widget.Reset();}
                if(!Widget.IsValid()){auto* Panel=CreateWidget<UDominoDevPanelWidget>(C,UDominoDevPanelWidget::StaticClass());if(Panel){Panel->AddToViewport(3000);Widget=Panel;}}
                break;
            }
            return true;
        }),.5f);
    }
    void ShutdownModule() override{FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);if(Widget.IsValid())Widget->RemoveFromParent();Widget.Reset();}
};
IMPLEMENT_MODULE(FDominoDevQAModule,DominoDevQA)
#endif
