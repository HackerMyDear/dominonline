#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
#include "DominoPlayerController.h"
#include "DominoVariantRules.h"
#include "DominoVariantWidget.h"
#include "DominoViewRig.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Rendered screenshots of the 1v1 variant HUD (chaos and fives) on the real table.
namespace DominoVariantHudVisual
{
    class FPreview final : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        TWeakObjectPtr<ADominoPlayerController> Controller;
        FDelegateHandle ScreenshotHandle;
        const double Deadline = FPlatformTime::Seconds() + 120.;
        double Next = 0.;
        int32 Step = 0;
        int32 Saved = 0;
        bool bWaiting = false;
        bool bSaved = false;
        FString CapturePath;
        const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("VariantHud/Screens"));

        void Received(int32 Width, int32 Height, const TArray<FColor>& Pixels)
        {
            if (!bWaiting) return;
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
            if (Test->TestTrue(*FString::Printf(TEXT("Saved %s"), *CapturePath), !Png.IsEmpty() && FFileHelper::SaveArrayToFile(Png, *CapturePath))) ++Saved;
            bSaved = true;
        }
        void Capture(const TCHAR* Name)
        {
            CapturePath = Output / (FString(Name) + TEXT(".png"));
            bWaiting = true; bSaved = false;
            FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
        }
        bool Finish()
        {
            if (ScreenshotHandle.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle); ScreenshotHandle.Reset(); }
            if (Controller.IsValid()) Controller->CloseVariant();
            return true;
        }
    public:
        explicit FPreview(FAutomationTestBase* InTest) : Test(InTest) {}
        ~FPreview() { Finish(); }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline) { Test->AddError(TEXT("Variant HUD preview timed out.")); return Finish(); }
            if (bWaiting) { if (!bSaved) return false; bWaiting = false; ++Step; Next = Now + .5; return false; }
            if (Now < Next) return false;
            switch (Step)
            {
            case 0:
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.WorldType == EWorldType::Game && Context.World())
                        if (auto* PC = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController())) Controller = PC;
                if (!Controller.IsValid() || !Controller->GetMainMenuWidget() || !Controller->GetViewRig()) return false;
                Controller->GetViewRig()->SkipMenuIntro();
                IFileManager::Get().MakeDirectory(*Output, true);
                ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FPreview::Received);
                Step = 1; Next = Now + 4.; return false;
            case 1:
                if (!Test->TestTrue(TEXT("Chaos variant starts"), Controller->StartVariantFromMainMenu(EDominoVariant::Chaos))) return Finish();
                Next = Now + 3.; ++Step; return false;
            case 2:
            {
                // Camera parity with the normal game: the open table accepts gestures, HUD panels do not.
                const auto* Widget = Controller->GetVariantWidget();
                FVector2D Size(1280., 720.);
                if (GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size);
                if (Test->TestNotNull(TEXT("Variant widget"), Widget))
                {
                    Test->TestTrue(TEXT("Table centre starts a camera gesture"), Widget->IsCameraOrbitStartAllowed(Size * FVector2D(.5, .45)));
                    Test->TestFalse(TEXT("Hand dock blocks camera gestures"), Widget->IsCameraOrbitStartAllowed(Size * FVector2D(.5, .93)));
                    Test->TestFalse(TEXT("Info card blocks camera gestures"), Widget->IsCameraOrbitStartAllowed(Size * FVector2D(.04, .04)));
                }
                Test->TestEqual(TEXT("Variant starts with a centred camera"), Controller->GetCameraOrbitYaw(), 0.f);
                Capture(TEXT("01_XaosAcilis")); return false;
            }
            case 3: Next = Now + 4.; ++Step; return false; // let the computer move
            case 4: Capture(TEXT("02_XaosGedis")); return false;
            case 5:
                Controller->CloseVariant();
                Next = Now + 1.; ++Step; return false;
            case 6:
                if (!Test->TestTrue(TEXT("Fives variant starts"), Controller->StartVariantFromMainMenu(EDominoVariant::AllFives))) return Finish();
                Next = Now + 5.; ++Step; return false;
            case 7: Capture(TEXT("03_Besler")); return false;
            default:
                Test->TestEqual(TEXT("Three screenshots saved"), Saved, 3);
                return Finish();
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantHudVisualPreview, "Dominonline.Variants.Presentation.VisualPreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoVariantHudVisualPreview::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(DominoVariantHudVisual::FPreview(this));
    return true;
}
#endif
