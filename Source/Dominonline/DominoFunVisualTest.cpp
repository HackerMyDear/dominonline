// Rendered evidence for the avatar emotions (sweat on the last tile) and the commentator caption.
// Run: UnrealEditor-Cmd Dominonline.uproject /Game/Maps/CafeGameplay_V2 -game -d3d11 -FeatureLevelES31 -RenderOffscreen
//      -ResX=1280 -ResY=720 -DominoNetworkFixture -ExecCmds="Automation RunTests Dominonline.Fun.Visual"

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
#include "DominoPrototypeHUDWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace DominoFunVisual
{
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
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest, const FString&, const FString&,
		const FString&, FDominonlineHttpCompletion) override { return nullptr; }
};

class FCaptures final : public IAutomationLatentCommand
{
	FAutomationTestBase* Test;
	TWeakObjectPtr<ADominoPlayerController> Controller;
	TWeakObjectPtr<ACameraActor> CloseCamera;
	TArray<FString> Shots = {TEXT("01_Nervous_Commentary_PlayerView"), TEXT("02_Nervous_Across_Close"), TEXT("03_Nervous_Left_Close")};
	FString Output;
	FDelegateHandle CaptureDelegate;
	double Deadline = FPlatformTime::Seconds() + 300;
	double ShaderDeadline = FPlatformTime::Seconds() + 18 * 60;
	double Next = 0;
	int32 Stage = 0;
	int32 ShotIndex = 0;
	bool bCaptured = false;
	bool bRequested = false;
	bool bGuest = false;

	ADominoCharacterPresentation* Find(EDominoCharacterRole Role) const
	{
		for (TActorIterator<ADominoCharacterPresentation> It(Controller->GetWorld()); It; ++It)
			if (!It->IsHidden() && It->GetRole() == Role) return *It;
		return nullptr;
	}

	void AimClose(ADominoCharacterPresentation* Character)
	{
		if (!Character) return;
		USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
		if (!Mesh || Mesh->GetBoneIndex(TEXT("CC_Base_Head")) == INDEX_NONE) return;
		if (!CloseCamera.IsValid())
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			CloseCamera = Controller->GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			CloseCamera->GetCameraComponent()->SetFieldOfView(40.f);
			CloseCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		const FVector Head = Mesh->GetBoneLocation(TEXT("CC_Base_Head")) + FVector(0.f, 0.f, 6.f);
		const FVector Face = Mesh->GetRightVector();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Face).GetSafeNormal();
		const FVector Location = Head + Face * 60.f + Side * 18.f + FVector(0.f, 0.f, 4.f);
		CloseCamera->SetActorLocationAndRotation(Location, (Head - Location).Rotation());
		Controller->SetViewTarget(CloseCamera.Get());
	}

	void ReceivedScreenshot(int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (bCaptured || !Shots.IsValidIndex(ShotIndex)) return;
		bCaptured = true;
		int32 Lit = 0;
		for (const FColor& Pixel : Pixels) Lit += (Pixel.R + Pixel.G + Pixel.B) > 40;
		Test->TestTrue(*FString::Printf(TEXT("%s is a lit render"), *Shots[ShotIndex]), Lit > Pixels.Num() / 3);
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
		Test->TestTrue(TEXT("Screenshot saved"), FFileHelper::SaveArrayToFile(Png, *FPaths::Combine(Output, Shots[ShotIndex] + TEXT(".png"))));
	}

public:
	explicit FCaptures(FAutomationTestBase* InTest) : Test(InTest)
	{
		Output = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FunFeatures/Screens")));
		IFileManager::Get().MakeDirectory(*Output, true);
	}
	~FCaptures()
	{
		if (CaptureDelegate.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(CaptureDelegate);
		if (CloseCamera.IsValid()) CloseCamera->Destroy();
	}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > ShaderDeadline) { Test->AddError(TEXT("Shader warm-up exceeded 18 minutes")); return true; }
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { Deadline = Now + 300; Next = Now + 6.; return false; }
		if (Now > Deadline) { Test->AddError(TEXT("Fun capture timed out")); return true; }
		if (Now < Next) return false;
		if (Stage == 0)
		{
			for (const auto& Context : GEngine->GetWorldContexts())
				if (Context.World() && Context.WorldType == EWorldType::Game)
					Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
			if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
			if (!bGuest)
			{
				auto* Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
				if (!Account) return false;
				Account->InstallTestServices(MakeShared<FNoNetwork>(), MakeShared<FMemoryStore>());
				Account->SignInAsGuest();
				bGuest = true;
			}
			if (!Controller->IsShowingMainMenu() || !Controller->GetViewRig()) return false;
			Controller->GetViewRig()->SkipMenuIntro();
			Controller->StartVsComputerFromMainMenu();
			Stage = 1; Next = Now + 2.; return false;
		}
		auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
		if (Stage == 1)
		{
			if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
			if (auto* GameMode = Controller->GetWorld()->GetAuthGameMode())
				Controller->GetWorld()->GetTimerManager().ClearAllTimersForObject(GameMode);
			if (auto* Player = Controller->GetPlayerState<ADominoPlayerState>()) State->CurrentPlayerIndex = Player->SeatIndex;
			State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 600.f;
			Controller->SetViewMode(EDominoViewMode::ImmersiveSeated);
			Controller->GetViewRig()->CompleteCameraBlendForTest();
			Stage = 2; Next = Now + 2.; return false;
		}
		if (Stage == 2)
		{
			// Everyone is down to one public tile: the real controller wiring must make each opponent sweat.
			const int32 Local = Controller->GetPlayerState<ADominoPlayerState>() ? Controller->GetPlayerState<ADominoPlayerState>()->SeatIndex : 0;
			for (int32 Seat = 0; Seat < State->PublicSeatHandCounts.Num(); ++Seat) if (Seat != Local) State->PublicSeatHandCounts[Seat] = 1;
			if (!Shots.IsValidIndex(ShotIndex)) { Stage = 3; return false; }
			if (!bRequested)
			{
				if (UDominoPrototypeHUDWidget* Hud = Controller->GetPrototypeHUDWidget())
					Hud->ShowCommentary(TEXT("Bu balıq deyil, balinadır!"), 30.f);
				if (ShotIndex == 0) { if (Controller->GetViewRig()) Controller->SetViewTarget(Controller->GetViewRig()); }
				else AimClose(Find(ShotIndex == 1 ? EDominoCharacterRole::Across : EDominoCharacterRole::Left));
				Controller->PlayerCameraManager->UpdateCamera(0.f);
				bRequested = true; bCaptured = false;
				Next = Now + 1.8; return false;
			}
			if (!CaptureDelegate.IsValid())
				CaptureDelegate = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FCaptures::ReceivedScreenshot);
			if (!bCaptured)
			{
				if (Next > 0)
				{
					if (ShotIndex == 0)
					{
						for (EDominoCharacterRole Role : {EDominoCharacterRole::Left, EDominoCharacterRole::Across, EDominoCharacterRole::Right})
							if (ADominoCharacterPresentation* Character = Find(Role))
								Test->TestTrue(*FString::Printf(TEXT("opponent %d sweats on one tile"), int32(Role)), Character->IsNervous());
						if (UDominoPrototypeHUDWidget* Hud = Controller->GetPrototypeHUDWidget())
							Test->TestTrue(TEXT("commentator caption is shown"), Hud->IsCommentaryVisible() && !Hud->GetCommentaryLine().IsEmpty());
					}
					FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, Shots[ShotIndex] + TEXT(".png")), ShotIndex == 0, false);
					Next = -1;
				}
				return false;
			}
			++ShotIndex; bRequested = false; Next = Now + .2;
			return false;
		}
		Test->TestEqual(TEXT("All fun captures were written"), ShotIndex, Shots.Num());
		return true;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFunVisualTest, "Dominonline.Fun.Visual.Captures",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoFunVisualTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(DominoFunVisual::FCaptures(this));
	return true;
}
#endif
