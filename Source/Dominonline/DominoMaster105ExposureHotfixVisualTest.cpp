#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Domino3DPrototype.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoCharacterPresentation.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoPremiumTablePresentation.h"
#include "DominoViewRig.h"
#include "DominonlineAccountSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SceneView.h"
#include "ShaderCompiler.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"

namespace DominoMaster105ExposureHotfix
{
// This fixture never submits account/economy/network mutations or writes a real session.
class FMemoryStore final : public IDominonlineSessionStore
{
public:
    bool Load(FString&) override { return false; }
    bool Save(const FString&) override { return true; }
    bool Clear() override { return true; }
};
class FNoNetwork final : public IDominonlineAccountTransport
{
public:
    int32 Calls = 0;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest,
        const FString&, const FString&, const FString&, FDominonlineHttpCompletion) override
    { ++Calls; return nullptr; }
};

struct FPendingFaceProbe
{
    FString Label;
    FIntRect LitCheekRect = FIntRect(0, 0, 0, 0);
    FIntRect ShadowCheekRect = FIntRect(0, 0, 0, 0);
    FIntRect FullFaceRect = FIntRect(0, 0, 0, 0);
    bool bValid = false;
};

enum class ECaptureKind : uint8
{
    Scene,
    SeatedWithFaces,
    FaceCloseUp
};

class FRenderedWorld final : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    TWeakObjectPtr<ADominoPlayerController> Controller;
    TWeakObjectPtr<ACameraActor> PortraitCamera;
    TSharedRef<FNoNetwork> Network = MakeShared<FNoNetwork>();
    TSharedRef<FJsonObject> Evidence = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Captures;
    TArray<FPendingFaceProbe> PendingFaceProbes;
    TArray<FDominoPublicBoardTile> Board = {{6,6,6,6,0,INDEX_NONE},{6,5,6,5,1,1},{5,3,5,3,2,1},{3,1,3,1,3,1}};
    FString Output;
    FString CaptureName;
    ECaptureKind CurrentCaptureKind = ECaptureKind::Scene;
    FDelegateHandle CaptureDelegate;
    double Deadline = FPlatformTime::Seconds() + 300;
    double ShaderDeadline = FPlatformTime::Seconds() + 18 * 60;
    double Next = 0;
    int32 Stage = 0;
    bool bCaptured = false;
    bool bMenuUiCapture = false;
    bool bGuestInitialized = false;

    static FString RoleLabel(EDominoCharacterRole Role)
    {
        switch (Role)
        {
        case EDominoCharacterRole::Left: return TEXT("Left_Young");
        case EDominoCharacterRole::Across: return TEXT("Across_Mature");
        case EDominoCharacterRole::Right: return TEXT("Right_Elder");
        default: return TEXT("Unknown");
        }
    }

    ADominoCharacterPresentation* FindCharacterByRole(EDominoCharacterRole Role) const
    {
        if (!Controller.IsValid() || !Controller->GetWorld()) return nullptr;
        for (TActorIterator<ADominoCharacterPresentation> It(Controller->GetWorld()); It; ++It)
            if (!It->IsHidden() && It->GetRole() == Role) return *It;
        return nullptr;
    }

    static bool GetCharacterFacialLandmarks(
        ADominoCharacterPresentation* Character,
        FVector& OutFaceCenter,
        FVector& OutTableCheek,
        FVector& OutShadowCheek,
        FVector& OutFaceForward)
    {
        if (!Character) return false;
        USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
        if (!Mesh) return false;
        OutFaceForward = Character->GetActorForwardVector().GetSafeNormal2D();
        if (OutFaceForward.IsNearlyZero()) OutFaceForward = FVector::ForwardVector;

        if (Mesh->DoesSocketExist(TEXT("CC_Base_L_Eye")) && Mesh->DoesSocketExist(TEXT("CC_Base_R_Eye")))
        {
            const FVector LEye = Mesh->GetSocketLocation(TEXT("CC_Base_L_Eye"));
            const FVector REye = Mesh->GetSocketLocation(TEXT("CC_Base_R_Eye"));
            const FVector EyeMid = 0.5f * (LEye + REye);
            FVector Lateral = (LEye - REye).GetSafeNormal();
            if (Lateral.IsNearlyZero()) Lateral = FVector::CrossProduct(FVector::UpVector, OutFaceForward).GetSafeNormal();

            if (Character->GetRole() == EDominoCharacterRole::Across)
            {
                // Frontal opponent faces -X directly toward the table: compare left vs right malar cheeks.
                OutFaceCenter = EyeMid - FVector(0.f, 0.f, 3.8f) + OutFaceForward * 2.2f;
                const FVector LeftScreenDir = FVector::DotProduct(Lateral, FVector(0.f, 1.f, 0.f)) >= 0.f ? Lateral : -Lateral;
                OutTableCheek = OutFaceCenter + LeftScreenDir * 3.8f;
                OutShadowCheek = OutFaceCenter - LeftScreenDir * 3.8f;
            }
            else
            {
                // Side-seated opponents (Left/Right) present their camera-facing (-X) profile/three-quarter side:
                // anterior malar cheek (+FaceForward) faces the table key light, while posterior lateral cheek/jaw
                // (-FaceForward, toward the ear) faces away from the table where MASTER 10.5 crushed to pitch black.
                const FVector CameraSide = FVector::DotProduct(Lateral, FVector(-1.f, 0.f, 0.f)) >= 0.f ? Lateral : -Lateral;
                OutFaceCenter = EyeMid - FVector(0.f, 0.f, 4.0f) + CameraSide * 4.2f;
                OutTableCheek = EyeMid - FVector(0.f, 0.f, 3.8f) + CameraSide * 3.6f + OutFaceForward * 1.8f;
                OutShadowCheek = EyeMid - FVector(0.f, 0.f, 4.4f) + CameraSide * 5.2f - OutFaceForward * 3.6f;
            }
            return true;
        }

        const FVector Base = Mesh->DoesSocketExist(TEXT("CC_Base_Head"))
            ? Mesh->GetSocketLocation(TEXT("CC_Base_Head")) + FVector(0.f, 0.f, 6.f)
            : Character->GetActorLocation() + FVector(0.f, 0.f, 92.f);
        OutFaceCenter = Base + OutFaceForward * 6.f;
        const FVector Lateral = FVector::CrossProduct(FVector::UpVector, OutFaceForward).GetSafeNormal();
        OutTableCheek = OutFaceCenter + Lateral * 4.f;
        OutShadowCheek = OutFaceCenter - Lateral * 4.f;
        return true;
    }

    void BuildFaceProbesForCurrentView(const TArray<EDominoCharacterRole>& Roles, int32 HalfPatchRadiusPx)
    {
        PendingFaceProbes.Reset();
        UWorld* World = Controller.IsValid() ? Controller->GetWorld() : nullptr;
        UGameViewportClient* ViewportClient = World ? World->GetGameViewport() : nullptr;
        if (!ViewportClient || !ViewportClient->Viewport || !Controller->GetLocalPlayer()) return;

        FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(
            ViewportClient->Viewport, World->Scene, ViewportClient->EngineShowFlags).SetRealtimeUpdate(true));
        FVector ViewLoc; FRotator ViewRot;
        FSceneView* View = Controller->GetLocalPlayer()->CalcSceneView(&Family, ViewLoc, ViewRot, ViewportClient->Viewport);
        if (!View) return;

        const FIntPoint Size = ViewportClient->Viewport->GetSizeXY();
        auto MakeClampedRect = [&](const FVector2D& Pixel, int32 Rx, int32 Ry) -> FIntRect
        {
            const int32 MinX = FMath::Clamp(FMath::RoundToInt(Pixel.X) - Rx, 0, Size.X - 1);
            const int32 MaxX = FMath::Clamp(FMath::RoundToInt(Pixel.X) + Rx, MinX + 1, Size.X);
            const int32 MinY = FMath::Clamp(FMath::RoundToInt(Pixel.Y) - Ry, 0, Size.Y - 1);
            const int32 MaxY = FMath::Clamp(FMath::RoundToInt(Pixel.Y) + Ry, MinY + 1, Size.Y);
            return FIntRect(MinX, MinY, MaxX, MaxY);
        };

        for (EDominoCharacterRole Role : Roles)
        {
            ADominoCharacterPresentation* Character = FindCharacterByRole(Role);
            FVector FaceCenter, TableCheek, ShadowCheek, FaceFwd;
            if (!GetCharacterFacialLandmarks(Character, FaceCenter, TableCheek, ShadowCheek, FaceFwd)) continue;
            FVector2D CenterPx, LitPx, ShadowPx;
            if (View->WorldToPixel(FaceCenter, CenterPx)
                && View->WorldToPixel(TableCheek, LitPx)
                && View->WorldToPixel(ShadowCheek, ShadowPx))
            {
                FPendingFaceProbe Probe;
                Probe.Label = RoleLabel(Role);
                Probe.LitCheekRect = MakeClampedRect(LitPx, HalfPatchRadiusPx, HalfPatchRadiusPx + 4);
                Probe.ShadowCheekRect = MakeClampedRect(ShadowPx, HalfPatchRadiusPx, HalfPatchRadiusPx + 4);
                const int32 FullRx = FMath::Max(HalfPatchRadiusPx * 2, FMath::Abs(FMath::RoundToInt(LitPx.X - ShadowPx.X)) / 2 + HalfPatchRadiusPx);
                const int32 FullRy = FMath::Max(HalfPatchRadiusPx * 2, HalfPatchRadiusPx + 10);
                Probe.FullFaceRect = MakeClampedRect(CenterPx, FullRx, FullRy);
                Probe.bValid = Probe.LitCheekRect.Area() >= 16 && Probe.ShadowCheekRect.Area() >= 16;
                PendingFaceProbes.Add(Probe);
            }
        }
    }

    bool PositionPortraitCameraForRole(EDominoCharacterRole Role)
    {
        if (!Controller.IsValid() || !Controller->GetWorld()) return false;
        ADominoCharacterPresentation* Character = FindCharacterByRole(Role);
        FVector FaceCenter, TableCheek, ShadowCheek, FaceFwd;
        if (!GetCharacterFacialLandmarks(Character, FaceCenter, TableCheek, ShadowCheek, FaceFwd)) return false;

        // Pause skeletal idle motion during close-up inspection so projected bone landmarks match rendered pixels.
        for (TActorIterator<ADominoCharacterPresentation> It(Controller->GetWorld()); It; ++It)
            if (USkeletalMeshComponent* Mesh = It->FindComponentByClass<USkeletalMeshComponent>())
                Mesh->bPauseAnims = true;

        if (!PortraitCamera.IsValid())
        {
            FActorSpawnParameters Params;
            Params.ObjectFlags |= RF_Transient;
            PortraitCamera = Controller->GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
            if (!PortraitCamera.IsValid()) return false;
            UCameraComponent* Cam = PortraitCamera->GetCameraComponent();
            Cam->SetFieldOfView(50.f);
            Cam->bConstrainAspectRatio = false;
            Cam->PostProcessBlendWeight = 0.f;
        }

        // Three-quarter portrait view from the local player's side of the table (~56 cm in open air above felt Z=75)
        // so both the table-facing cheek and the outer shadow-side cheek are simultaneously visible.
        const FVector ViewBias = Role == EDominoCharacterRole::Across
            ? (FaceFwd * 0.94f + FVector(0.f, -0.34f, 0.f)).GetSafeNormal()
            : (FaceFwd * 0.68f + FVector(-1.f, 0.f, 0.f) * 0.73f).GetSafeNormal();
        const FVector CamLocation = FaceCenter + ViewBias * 56.f + FVector(0.f, 0.f, 3.5f);
        const FRotator CamRotation = (FaceCenter - CamLocation).Rotation();
        PortraitCamera->SetActorLocationAndRotation(CamLocation, CamRotation);
        Controller->SetViewTarget(PortraitCamera.Get());
        Controller->PlayerCameraManager->UpdateCamera(0.f);
        return true;
    }

    void RestoreGameplayCamera()
    {
        if (!Controller.IsValid() || !Controller->GetWorld()) return;
        for (TActorIterator<ADominoCharacterPresentation> It(Controller->GetWorld()); It; ++It)
            if (USkeletalMeshComponent* Mesh = It->FindComponentByClass<USkeletalMeshComponent>())
                Mesh->bPauseAnims = false;
        if (Controller->GetViewRig()) Controller->SetViewTarget(Controller->GetViewRig());
        if (PortraitCamera.IsValid()) { PortraitCamera->Destroy(); PortraitCamera.Reset(); }
        Controller->PlayerCameraManager->UpdateCamera(0.f);
    }

    void WriteEvidence()
    {
        Evidence->SetArrayField(TEXT("captures"), Captures);
        Evidence->SetNumberField(TEXT("fixtureAccountRpcCalls"), Network->Calls);
        Evidence->SetStringField(TEXT("physicalAndroid"), TEXT("UNTESTED"));
        Evidence->SetStringField(TEXT("scope"), TEXT("Win64 D3D11 ES3.1 mobile renderer, actual CafeGameplay_V2 world and close-up character face portraits; screenshots explicitly exclude Slate/UMG"));
        FString Json;
        FJsonSerializer::Serialize(Evidence, TJsonWriterFactory<>::Create(&Json));
        FFileHelper::SaveStringToFile(Json, *FPaths::Combine(Output, TEXT("runtime-settings.json")));
    }

    static void MeasureRect(
        const TArray<FColor>& Pixels, int32 Width, int32 Height, const FIntRect& Rect,
        double& OutMeanLuma, double& OutClippedFraction, double& OutNearBlackFraction)
    {
        double Sum = 0.0;
        int32 Clipped = 0, NearBlack = 0, Count = 0;
        for (int32 Y = FMath::Max(0, Rect.Min.Y); Y < FMath::Min(Height, Rect.Max.Y); ++Y)
            for (int32 X = FMath::Max(0, Rect.Min.X); X < FMath::Min(Width, Rect.Max.X); ++X)
            {
                const FColor& P = Pixels[Y * Width + X];
                const double Luma = (.2126 * P.R + .7152 * P.G + .0722 * P.B) / 255.0;
                Sum += Luma;
                if (FMath::Max3(P.R, P.G, P.B) >= 250) ++Clipped;
                if (Luma <= .04) ++NearBlack;
                ++Count;
            }
        OutMeanLuma = Sum / FMath::Max(1, Count);
        OutClippedFraction = double(Clipped) / FMath::Max(1, Count);
        OutNearBlackFraction = double(NearBlack) / FMath::Max(1, Count);
    }

    void ReceivedScreenshot(int32 Width, int32 Height, const TArray<FColor>& Pixels)
    {
        if (bCaptured) return;
        bCaptured = true;
        if (bMenuUiCapture)
        {
            TArray64<uint8> Png;
            FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
            const FString File = FPaths::Combine(Output, TEXT("Screens"), TEXT("07_Menu_WithUI_ES31.png"));
            Test->TestTrue(TEXT("Mobile menu screenshot with UI saved"), FFileHelper::SaveArrayToFile(Png, *File));
            bMenuUiCapture = false;
            return;
        }
        auto Capture = MakeShared<FJsonObject>();
        Capture->SetStringField(TEXT("name"), CaptureName);
        Capture->SetBoolField(TEXT("slateAndUmgIncluded"), false);
        Capture->SetNumberField(TEXT("width"), Width);
        Capture->SetNumberField(TEXT("height"), Height);
        double LumaSum = 0, CenterLuma = 0;
        int32 Lit = 0, CenterLit = 0, CenterCount = 0, ClippedChannel = 0, NearBlackCount = 0;
        for (int32 Y = 0; Y < Height; ++Y)
            for (int32 X = 0; X < Width; ++X)
            {
                const FColor& Pixel = Pixels[Y * Width + X];
                const double Luma = (.2126 * Pixel.R + .7152 * Pixel.G + .0722 * Pixel.B) / 255.0;
                LumaSum += Luma;
                if (Luma > .04) ++Lit;
                else ++NearBlackCount;
                if (FMath::Max3(Pixel.R, Pixel.G, Pixel.B) >= 250) ++ClippedChannel;
                if (X >= Width / 5 && X < Width * 4 / 5 && Y >= Height / 5 && Y < Height * 4 / 5)
                {
                    ++CenterCount; CenterLuma += Luma;
                    if (Luma > .04) ++CenterLit;
                }
            }
        const double MeanLuma = LumaSum / FMath::Max(1, Pixels.Num());
        const double CenterMeanLuma = CenterLuma / FMath::Max(1, CenterCount);
        const double LitFraction = double(Lit) / FMath::Max(1, Pixels.Num());
        const double CenterLitFraction = double(CenterLit) / FMath::Max(1, CenterCount);
        const double ClippedFraction = double(ClippedChannel) / FMath::Max(1, Pixels.Num());
        const double NearBlackFraction = double(NearBlackCount) / FMath::Max(1, Pixels.Num());
        Capture->SetNumberField(TEXT("meanDisplayLuma"), MeanLuma);
        Capture->SetNumberField(TEXT("nonBlackFraction"), LitFraction);
        Capture->SetNumberField(TEXT("nearBlackFraction"), NearBlackFraction);
        Capture->SetNumberField(TEXT("centerMeanDisplayLuma"), CenterMeanLuma);
        Capture->SetNumberField(TEXT("centerNonBlackFraction"), CenterLitFraction);
        Capture->SetNumberField(TEXT("clippedChannelFraction"), ClippedFraction);

        Test->TestTrue(*FString::Printf(TEXT("%s world-only pixels are not pitch-black"), *CaptureName), LitFraction > .35);
        Test->TestTrue(*FString::Printf(TEXT("%s central area is visibly rendered without UI"), *CaptureName), CenterLitFraction > .55);
        Test->TestTrue(*FString::Printf(TEXT("%s world-only mean brightness stays well above black-screen regression"), *CaptureName), MeanLuma > .08);

        if (CurrentCaptureKind != ECaptureKind::FaceCloseUp)
        {
            // Strict MASTER 10.6 scene balance bounds: reject both blackouts and the MASTER 10.5 overexposed wash.
            Test->TestTrue(*FString::Printf(TEXT("%s world mean brightness avoids overexposed washout"), *CaptureName), MeanLuma < .52);
            Test->TestTrue(*FString::Printf(TEXT("%s central play/menu region retains warm cafe balance"), *CaptureName),
                CenterMeanLuma > .16 && CenterMeanLuma < .62);
            Test->TestTrue(*FString::Printf(TEXT("%s avoids highlight channel clipping across table, tiles and characters"), *CaptureName),
                ClippedFraction < .015);
        }

        if (PendingFaceProbes.Num() > 0)
        {
            TArray<TSharedPtr<FJsonValue>> FaceMetricsJson;
            for (const FPendingFaceProbe& Probe : PendingFaceProbes)
            {
                if (!Probe.bValid) continue;
                double LitMean = 0, LitClip = 0, LitDark = 0;
                double ShadowMean = 0, ShadowClip = 0, ShadowDark = 0;
                double FullMean = 0, FullClip = 0, FullDark = 0;
                MeasureRect(Pixels, Width, Height, Probe.LitCheekRect, LitMean, LitClip, LitDark);
                MeasureRect(Pixels, Width, Height, Probe.ShadowCheekRect, ShadowMean, ShadowClip, ShadowDark);
                MeasureRect(Pixels, Width, Height, Probe.FullFaceRect, FullMean, FullClip, FullDark);
                const double BrightCheek = FMath::Max(LitMean, ShadowMean);
                const double DimCheek = FMath::Max(0.001, FMath::Min(LitMean, ShadowMean));
                const double CheekRatio = BrightCheek / DimCheek;

                auto FaceObj = MakeShared<FJsonObject>();
                FaceObj->SetStringField(TEXT("character"), Probe.Label);
                FaceObj->SetNumberField(TEXT("tableSideCheekMeanLuma"), LitMean);
                FaceObj->SetNumberField(TEXT("tableSideCheekClippedFraction"), LitClip);
                FaceObj->SetNumberField(TEXT("tableSideCheekNearBlackFraction"), LitDark);
                FaceObj->SetNumberField(TEXT("outerShadowCheekMeanLuma"), ShadowMean);
                FaceObj->SetNumberField(TEXT("outerShadowCheekClippedFraction"), ShadowClip);
                FaceObj->SetNumberField(TEXT("outerShadowCheekNearBlackFraction"), ShadowDark);
                FaceObj->SetNumberField(TEXT("fullFaceMeanLuma"), FullMean);
                FaceObj->SetNumberField(TEXT("fullFaceClippedFraction"), FullClip);
                FaceObj->SetNumberField(TEXT("fullFaceNearBlackFraction"), FullDark);
                FaceObj->SetNumberField(TEXT("cheekContrastRatio"), CheekRatio);
                FaceObj->SetStringField(TEXT("litCheekRect"),
                    FString::Printf(TEXT("(%d,%d)-(%d,%d)"), Probe.LitCheekRect.Min.X, Probe.LitCheekRect.Min.Y, Probe.LitCheekRect.Max.X, Probe.LitCheekRect.Max.Y));
                FaceObj->SetStringField(TEXT("shadowCheekRect"),
                    FString::Printf(TEXT("(%d,%d)-(%d,%d)"), Probe.ShadowCheekRect.Min.X, Probe.ShadowCheekRect.Min.Y, Probe.ShadowCheekRect.Max.X, Probe.ShadowCheekRect.Max.Y));
                FaceMetricsJson.Add(MakeShared<FJsonValueObject>(FaceObj));

                if (CurrentCaptureKind == ECaptureKind::FaceCloseUp)
                {
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) lit cheek is warm and unbleached"), *CaptureName, *Probe.Label),
                        LitMean >= .16 && LitMean <= .75 && LitClip < .02);
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) shadow cheek is readable and not pitch-black"), *CaptureName, *Probe.Label),
                        ShadowMean >= .11 && ShadowDark < .15 && ShadowClip < .02);
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) cheek light-to-shadow transition is soft and natural"), *CaptureName, *Probe.Label),
                        CheekRatio <= 2.6);
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) full face avoids white clipping"), *CaptureName, *Probe.Label),
                        FullClip < .02);
                }
                else if (CurrentCaptureKind == ECaptureKind::SeatedWithFaces)
                {
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) seated face avoids MASTER 10.5 whiteout clipping"), *CaptureName, *Probe.Label),
                        LitClip < .03 && FullClip < .03 && LitMean <= .78);
                    Test->TestTrue(*FString::Printf(TEXT("%s (%s) seated shadow cheek avoids pitch-black crush"), *CaptureName, *Probe.Label),
                        ShadowMean >= .09 && CheekRatio <= 3.0);
                }
            }
            Capture->SetArrayField(TEXT("faceMetrics"), FaceMetricsJson);
        }

        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
        const FString Filename = FPaths::Combine(Output, TEXT("Screens"), CaptureName + TEXT(".png"));
        Test->TestTrue(TEXT("World-only screenshot saved"), FFileHelper::SaveArrayToFile(Png, *Filename));
        Capture->SetStringField(TEXT("file"), Filename);
        Captures.Add(MakeShared<FJsonValueObject>(Capture));
        WriteEvidence();
    }

    void Capture(const TCHAR* Name, ECaptureKind Kind)
    {
        CaptureName = Name;
        CurrentCaptureKind = Kind;
        bCaptured = false;
        if (!CaptureDelegate.IsValid())
            CaptureDelegate = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FRenderedWorld::ReceivedScreenshot);
        // false is essential: black-screen and overexposure detection must inspect pure 3D world pixels without 2D HUD.
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, TEXT("Screens"), CaptureName + TEXT(".png")), false, false);
        Test->TestFalse(TEXT("Regression captures exclude Slate/UMG UI"), FScreenshotRequest::ShouldShowUI());
    }

    void CheckRuntime(const TCHAR* Name, bool bGameplay)
    {
        auto Runtime = MakeShared<FJsonObject>();
        UWorld* World = Controller->GetWorld();
        const bool bES31 = World->GetFeatureLevel() == ERHIFeatureLevel::ES3_1;
        Test->TestTrue(TEXT("Actual world feature level is ES3_1, not a desktop SM5/SM6 fallback"), bES31);
        Runtime->SetStringField(TEXT("worldFeatureLevel"), bES31 ? TEXT("ES3_1") : TEXT("NOT_ES3_1"));
        Runtime->SetStringField(TEXT("rhi"), GDynamicRHI ? GDynamicRHI->GetName() : TEXT("None"));
        Runtime->SetStringField(TEXT("map"), World->GetMapName());
        Test->TestTrue(TEXT("Actual cafe gameplay map is loaded"), World->GetMapName().Contains(TEXT("CafeGameplay_V2")));
        bool bJoystick = true;
        FString TouchInterface;
        GConfig->GetBool(TEXT("/Script/Engine.InputSettings"), TEXT("bShowVirtualJoystick"), bJoystick, GInputIni);
        GConfig->GetString(TEXT("/Script/Engine.InputSettings"), TEXT("DefaultTouchInterface"), TouchInterface, GInputIni);
        Test->TestFalse(TEXT("Virtual joysticks remain disabled at runtime"), bJoystick);
        Test->TestTrue(TEXT("Runtime default touch interface is None"), TouchInterface.IsEmpty() || TouchInterface.Equals(TEXT("None"), ESearchCase::IgnoreCase));
        auto* TouchProperty = FindFProperty<FObjectPropertyBase>(APlayerController::StaticClass(), TEXT("CurrentTouchInterface"));
        UObject* ActiveTouch = TouchProperty ? TouchProperty->GetObjectPropertyValue_InContainer(Controller.Get()) : nullptr;
        Test->TestNotNull(TEXT("Runtime controller touch interface property is inspected"), TouchProperty);
        Test->TestNull(TEXT("Player controller has no active virtual touch interface"), ActiveTouch);
        Runtime->SetBoolField(TEXT("virtualJoystickConfigured"), bJoystick);
        Runtime->SetBoolField(TEXT("activeTouchInterface"), ActiveTouch != nullptr);

        int32 CafeCount = 0, CharacterCount = 0, TileCount = 0, TileGeometryCount = 0, BoardTileCount = 0;
        bool bMobileKeyFill = false, bMobileSeatedFill = false, bMobileLeftWrap = false, bMobileRightWrap = false;
        for (TActorIterator<ADominoCafeEnvironmentV2> It(World); It; ++It)
        {
            ++CafeCount;
            Runtime->SetNumberField(TEXT("cafeMeshCount"), It->GetEnvironmentMeshCount());
            Test->TestTrue(TEXT("Cafe geometry is present in the real world"), It->GetEnvironmentMeshCount() > 0);
            auto* Table = It->GetPremiumTableVisual();
            Test->TestTrue(TEXT("Actual hero table mesh is visible"), Table && Table->GetStaticMesh() && Table->IsVisible());
            TArray<UPointLightComponent*> Points; It->GetComponents(Points);
            for (auto* Point : Points)
            {
                const FString PointName = Point->GetName();
                if (PointName == TEXT("MobileTableFill"))
                {
                    bMobileKeyFill = Point->IsVisible()
                        && FMath::IsNearlyEqual(Point->Intensity, DominoPremiumTablePresentation::MobileTableFillLumens, 1.f);
                    Runtime->SetNumberField(TEXT("mobileTableFillIntensity"), Point->Intensity);
                    Runtime->SetBoolField(TEXT("mobileTableFillVisible"), Point->IsVisible());
                }
                else if (PointName == TEXT("MobileSeatedFill"))
                {
                    bMobileSeatedFill = Point->IsVisible()
                        && FMath::IsNearlyEqual(Point->Intensity, DominoPremiumTablePresentation::MobileSeatedFillLumens, 1.f);
                    Runtime->SetNumberField(TEXT("mobileSeatedFillIntensity"), Point->Intensity);
                }
                else if (PointName == TEXT("MobileLeftWrapFill"))
                {
                    bMobileLeftWrap = Point->IsVisible() && Point->Intensity > 100.f;
                    Runtime->SetNumberField(TEXT("mobileLeftWrapFillIntensity"), Point->Intensity);
                }
                else if (PointName == TEXT("MobileRightWrapFill"))
                {
                    bMobileRightWrap = Point->IsVisible() && Point->Intensity > 100.f;
                    Runtime->SetNumberField(TEXT("mobileRightWrapFillIntensity"), Point->Intensity);
                }
            }
        }
        Test->TestEqual(TEXT("One live cafe environment is rendered"), CafeCount, 1);
        Test->TestTrue(TEXT("ES3.1 selects calibrated mobile table key light"), bMobileKeyFill);
        Test->TestTrue(TEXT("ES3.1 enables camera-side seated fill light for character faces"), bMobileSeatedFill);
        Test->TestTrue(TEXT("ES3.1 enables left and right lateral wrap fills for shadow-side facial detail"), bMobileLeftWrap && bMobileRightWrap);
        for (TActorIterator<ADominoCharacterPresentation> It(World); It; ++It)
            if (!It->IsHidden() && It->GetRole() != EDominoCharacterRole::Invalid) ++CharacterCount;
        for (TActorIterator<ADominoTileActor> It(World); It; ++It)
        {
            if (It->IsHidden()) continue;
            bool bHasRenderedFace = false;
            for (UStaticMeshComponent* Face : {It->PackFaceMesh.Get(), It->TileMesh.Get()})
                if (Face && Face->IsRegistered() && Face->IsVisible() && !Face->bHiddenInGame
                    && Face->GetStaticMesh() && Face->Bounds.BoxExtent.GetMax() > .01f)
                { ++TileGeometryCount; bHasRenderedFace = true; }
            if (bHasRenderedFace)
            {
                ++TileCount;
                if (It->HandIndex == INDEX_NONE) ++BoardTileCount;
            }
        }
        Runtime->SetNumberField(TEXT("visibleCharacterActors"), CharacterCount);
        Runtime->SetNumberField(TEXT("visibleDominoActors"), TileCount);
        Runtime->SetNumberField(TEXT("visibleDominoFaceMeshes"), TileGeometryCount);
        Runtime->SetNumberField(TEXT("visibleBoardDominoActors"), BoardTileCount);
        if (bGameplay)
        {
            const auto* State = World->GetGameState<ADominoGameState>();
            Runtime->SetNumberField(TEXT("canonicalBoardTiles"), State ? State->PublicPlayedTiles.Num() : -1);
            Test->TestTrue(TEXT("Canonical offline visual fixture preserves the legal four-tile board"), State && State->PublicPlayedTiles == Board);
            Test->TestTrue(TEXT("Real gameplay spawns visible opponent character presentation actors"), CharacterCount >= 3);
            Test->TestTrue(TEXT("Real gameplay has visible 3D domino tile actors"), TileCount >= 4);
            Test->TestTrue(TEXT("Real gameplay has registered, nonempty visible 3D domino face geometry"), TileGeometryCount >= 4);
            Test->TestTrue(TEXT("Visible board dominoes are present independently of the local hand"), BoardTileCount >= Board.Num());
        }

        // Inspect the fully blended camera/volume result rather than only actor defaults.
        UGameViewportClient* ViewportClient = World->GetGameViewport();
        if (ViewportClient && ViewportClient->Viewport && Controller->GetLocalPlayer())
        {
            FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(ViewportClient->Viewport, World->Scene, ViewportClient->EngineShowFlags).SetRealtimeUpdate(true));
            FVector Location; FRotator Rotation;
            FSceneView* View = Controller->GetLocalPlayer()->CalcSceneView(&Family, Location, Rotation, ViewportClient->Viewport);
            if (Test->TestNotNull(TEXT("Actual blended mobile scene view exists"), View))
            {
                const auto& Settings = View->FinalPostProcessSettings;
                const bool bAuto = Settings.AutoExposureMethod == EAutoExposureMethod::AEM_Basic || Settings.AutoExposureMethod == EAutoExposureMethod::AEM_Histogram;
                Test->TestTrue(TEXT("Blended mobile scene uses automatic exposure"), bAuto);
                Test->TestTrue(TEXT("Blended mobile exposure bias matches calibrated balance"),
                    FMath::IsNearlyEqual(Settings.AutoExposureBias, DominoPremiumTablePresentation::MobileExposureBias, .01f));
                Test->TestTrue(TEXT("Blended mobile exposure limits are not equal or rigid 1/1"), Settings.AutoExposureMaxBrightness > Settings.AutoExposureMinBrightness + 1.f);
                Test->TestFalse(TEXT("Blended mobile exposure disables physical camera exposure"), bool(Settings.AutoExposureApplyPhysicalCameraExposure));
                if (Settings.AutoExposureMethod == EAutoExposureMethod::AEM_Histogram)
                {
                    const auto* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
                    const int32 ExposureQuality = Quality ? Quality->GetInt() : -1;
                    Test->TestEqual(TEXT("Histogram quality avoids the engine's Basic/disabled fallback"), ExposureQuality, 2);
                    Runtime->SetNumberField(TEXT("eyeAdaptationQuality"), ExposureQuality);
                    const auto* Hdr = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MobileHDR"));
                    const auto* MobileAdaptation = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Mobile.EyeAdaptation"));
                    const auto* MethodOverride = IConsoleManager::Get().FindConsoleVariable(TEXT("r.EyeAdaptation.MethodOverride"));
                    const int32 HdrEnabled = Hdr ? Hdr->GetInt() : -1;
                    const int32 AdaptationEnabled = MobileAdaptation ? MobileAdaptation->GetInt() : -1;
                    const int32 ForcedMethod = MethodOverride ? MethodOverride->GetInt() : -1;
                    Test->TestEqual(TEXT("ES3.1 histogram has its required Mobile HDR path"), HdrEnabled, 1);
                    Test->TestEqual(TEXT("Mobile eye adaptation is actually enabled"), AdaptationEnabled, 1);
                    Test->TestTrue(TEXT("No console override silently changes histogram metering"), ForcedMethod <= 0 || ForcedMethod == 1);
                    Runtime->SetNumberField(TEXT("mobileHDR"), HdrEnabled);
                    Runtime->SetNumberField(TEXT("mobileEyeAdaptation"), AdaptationEnabled);
                    Runtime->SetNumberField(TEXT("eyeAdaptationMethodOverride"), ForcedMethod);
                    Test->TestTrue(TEXT("Blended histogram low percent matches calibrated mid-bright window"),
                        FMath::IsNearlyEqual(Settings.AutoExposureLowPercent, DominoPremiumTablePresentation::ExposureHistogramLowPercent, .01f));
                    Test->TestTrue(TEXT("Blended histogram high percent protects face/table highlights"),
                        FMath::IsNearlyEqual(Settings.AutoExposureHighPercent, DominoPremiumTablePresentation::ExposureHistogramHighPercent, .01f));
                }
                Runtime->SetNumberField(TEXT("autoExposureMethod"), int32(Settings.AutoExposureMethod));
                Runtime->SetNumberField(TEXT("autoExposureBias"), Settings.AutoExposureBias);
                Runtime->SetNumberField(TEXT("autoExposureMin"), Settings.AutoExposureMinBrightness);
                Runtime->SetNumberField(TEXT("autoExposureMax"), Settings.AutoExposureMaxBrightness);
                Runtime->SetNumberField(TEXT("autoExposureLowPercent"), Settings.AutoExposureLowPercent);
                Runtime->SetNumberField(TEXT("autoExposureHighPercent"), Settings.AutoExposureHighPercent);
                Runtime->SetBoolField(TEXT("autoExposureApplyPhysicalCameraExposure"), bool(Settings.AutoExposureApplyPhysicalCameraExposure));
                Runtime->SetBoolField(TEXT("eyeAdaptationShowFlag"), Family.EngineShowFlags.EyeAdaptation);
                Test->TestTrue(TEXT("Actual mobile scene enables eye adaptation"), Family.EngineShowFlags.EyeAdaptation);
                Runtime->SetStringField(TEXT("cameraLocation"), Location.ToString());
            }
        }
        else Test->AddError(TEXT("Rendered viewport/local player is unavailable"));
        Evidence->SetObjectField(Name, Runtime);
        WriteEvidence();
    }

public:
    explicit FRenderedWorld(FAutomationTestBase* InTest) : Test(InTest)
    {
        Output = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Master10_6_MobileLightingBalance/Win64ES31")));
        FParse::Value(FCommandLine::Get(), TEXT("ExposureHotfixOutput="), Output);
        IFileManager::Get().MakeDirectory(*FPaths::Combine(Output, TEXT("Screens")), true);
    }
    ~FRenderedWorld()
    {
        RestoreGameplayCamera();
        if (CaptureDelegate.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(CaptureDelegate);
    }
    bool Update() override
    {
        const double Now = FPlatformTime::Seconds();
        if (Now > ShaderDeadline) { Test->AddError(TEXT("ES3.1 shader warm-up exceeded 18 minutes; no visual PASS is claimed")); WriteEvidence(); return true; }
        if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            Deadline = Now + 300;
            Next = Now + 6.;
            return false;
        }
        if (Now > Deadline) { Test->AddError(TEXT("ES3.1 exposure world verification timed out; evidence preserved")); RestoreGameplayCamera(); WriteEvidence(); return true; }
        if (Now < Next) return false;
        if (Stage == 0)
        {
            for (const auto& Context : GEngine->GetWorldContexts())
                if (Context.World() && Context.WorldType == EWorldType::Game)
                    Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
            if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
            if (Controller->GetWorld()->GetFeatureLevel() != ERHIFeatureLevel::ES3_1)
            { Test->AddError(TEXT("Requested mobile preview did not create ES3_1 world. Desktop captures cannot establish this regression PASS.")); CheckRuntime(TEXT("rejectedDesktopFallback"), false); return true; }
            if (!bGuestInitialized)
            {
                auto* Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                if (!Account) return false;
                Account->InstallTestServices(Network, MakeShared<FMemoryStore>());
                Account->SignInAsGuest(); bGuestInitialized = true;
            }
            if (!Controller->IsShowingMainMenu() || !Controller->GetViewRig()) return false;
            Controller->GetViewRig()->SkipMenuIntro();
            Stage = 1; Next = Now + 6.; return false;
        }
        if (Stage == 1)
        {
            PendingFaceProbes.Reset();
            CheckRuntime(TEXT("menu"), false);
            Capture(TEXT("01_Menu_WorldOnly_ES31"), ECaptureKind::Scene);
            Stage = 2; return false;
        }
        if (Stage == 2)
        {
            if (!bCaptured) return false;
            bCaptured = false;
            bMenuUiCapture = true;
            UGameViewportClient* Viewport = Controller->GetWorld()->GetGameViewport();
            if (!Test->TestTrue(TEXT("A window is available for a UI-inclusive screenshot"), Viewport && Viewport->GetWindow().IsValid())) return true;
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, TEXT("Screens"), TEXT("07_Menu_WithUI_ES31.png")), true, false);
            Test->TestTrue(TEXT("Menu screenshot requests Slate and UMG"), FScreenshotRequest::ShouldShowUI());
            Stage = 20; return false;
        }
        if (Stage == 20)
        {
            if (!bCaptured) return false;
            Controller->StartVsComputerFromMainMenu(); Stage = 3; return false;
        }
        if (Stage == 3)
        {
            auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
            if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
            if (auto* GameMode = Controller->GetWorld()->GetAuthGameMode())
                Controller->GetWorld()->GetTimerManager().ClearAllTimersForObject(GameMode);
            State->PublicPlayedTiles = Board;
            State->PlayedTileCount = Board.Num();
            State->LeftOpenPip = 6; State->RightOpenPip = 1;
            State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
            if (auto* Player = Controller->GetPlayerState<ADominoPlayerState>()) State->CurrentPlayerIndex = Player->SeatIndex;
            State->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
            State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 600.f;
            for (TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld()); It; ++It)
            { It->SetPresentationHistory(nullptr, false); It->Tick(0); }
            Controller->SetViewMode(EDominoViewMode::ClassicTable);
            Controller->GetViewRig()->CompleteCameraBlendForTest(); Controller->Tick(0);
            Controller->PlayerCameraManager->UpdateCamera(0);
            Stage = 4; Next = Now + 6.; return false;
        }
        if (Stage == 4)
        {
            PendingFaceProbes.Reset();
            CheckRuntime(TEXT("overheadGameplay"), true);
            Capture(TEXT("02_Overhead_WorldOnly_ES31"), ECaptureKind::Scene);
            Stage = 5; return false;
        }
        if (Stage == 5)
        {
            if (!bCaptured) return false;
            Controller->SetViewMode(EDominoViewMode::ImmersiveSeated);
            Controller->GetViewRig()->CompleteCameraBlendForTest(); Controller->Tick(0);
            Controller->PlayerCameraManager->UpdateCamera(0);
            Stage = 6; Next = Now + 6.; return false;
        }
        if (Stage == 6)
        {
            CheckRuntime(TEXT("seatedGameplay"), true);
            BuildFaceProbesForCurrentView({EDominoCharacterRole::Left, EDominoCharacterRole::Across, EDominoCharacterRole::Right}, 6);
            Test->TestEqual(TEXT("Three seated character face ROIs projected in gameplay camera"), PendingFaceProbes.Num(), 3);
            Capture(TEXT("03_Seated_WorldOnly_ES31"), ECaptureKind::SeatedWithFaces);
            Stage = 7; return false;
        }
        if (Stage == 7)
        {
            if (!bCaptured) return false;
            Test->TestTrue(TEXT("Close-up portrait camera positioned on Left opponent face"),
                PositionPortraitCameraForRole(EDominoCharacterRole::Left));
            Stage = 8; Next = Now + 5.; return false;
        }
        if (Stage == 8)
        {
            BuildFaceProbesForCurrentView({EDominoCharacterRole::Left}, 22);
            Test->TestEqual(TEXT("Left close-up portrait face landmarks projected"), PendingFaceProbes.Num(), 1);
            Capture(TEXT("04_Face_Left_WorldOnly_ES31"), ECaptureKind::FaceCloseUp);
            Stage = 9; return false;
        }
        if (Stage == 9)
        {
            if (!bCaptured) return false;
            Test->TestTrue(TEXT("Close-up portrait camera positioned on Across opponent face"),
                PositionPortraitCameraForRole(EDominoCharacterRole::Across));
            Stage = 10; Next = Now + 5.; return false;
        }
        if (Stage == 10)
        {
            BuildFaceProbesForCurrentView({EDominoCharacterRole::Across}, 22);
            Test->TestEqual(TEXT("Across close-up portrait face landmarks projected"), PendingFaceProbes.Num(), 1);
            Capture(TEXT("05_Face_Across_WorldOnly_ES31"), ECaptureKind::FaceCloseUp);
            Stage = 11; return false;
        }
        if (Stage == 11)
        {
            if (!bCaptured) return false;
            Test->TestTrue(TEXT("Close-up portrait camera positioned on Right opponent face"),
                PositionPortraitCameraForRole(EDominoCharacterRole::Right));
            Stage = 12; Next = Now + 5.; return false;
        }
        if (Stage == 12)
        {
            BuildFaceProbesForCurrentView({EDominoCharacterRole::Right}, 22);
            Test->TestEqual(TEXT("Right close-up portrait face landmarks projected"), PendingFaceProbes.Num(), 1);
            Capture(TEXT("06_Face_Right_WorldOnly_ES31"), ECaptureKind::FaceCloseUp);
            Stage = 13; return false;
        }
        if (!bCaptured) return false;
        RestoreGameplayCamera();
        Test->TestEqual(TEXT("Six actual world-only mobile preview and face close-up captures completed"), Captures.Num(), 6);
        Test->TestEqual(TEXT("Offline exposure fixture submitted no account RPC"), Network->Calls, 0);
        for (TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld()); It; ++It) It->SetPresentationHistory(nullptr, false);
        WriteEvidence();
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105ExposureHotfixVisualTest,
    "Dominonline.Master10_5.ExposureHotfix.MobileES31WorldVisible",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoMaster105ExposureHotfixVisualTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("FeatureLevelES31")))
    { AddError(TEXT("This regression requires -game -d3d11 -FeatureLevelES31; ordinary SM5/SM6 screenshots are insufficient.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(DominoMaster105ExposureHotfix::FRenderedWorld(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster106MobileLightingBalanceVisualTest,
    "Dominonline.Master10_6.MobileLightingBalance.MobileES31WorldAndFaces",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoMaster106MobileLightingBalanceVisualTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("FeatureLevelES31")))
    { AddError(TEXT("This regression requires -game -d3d11 -FeatureLevelES31; ordinary SM5/SM6 screenshots are insufficient.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(DominoMaster105ExposureHotfix::FRenderedWorld(this));
    return true;
}
#endif
