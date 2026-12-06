// Rendered evidence for the opponent sit-down intro and both tile-place gestures in the real café world.
// Run: UnrealEditor-Cmd Dominonline.uproject /Game/Maps/CafeGameplay_V2 -game -d3d11 -FeatureLevelES31 -RenderOffscreen
//      -ResX=1280 -ResY=720 -DominoNetworkFixture -ExecCmds="Automation RunTests Dominonline.SitPlace.Visual"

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

namespace DominoSitPlaceVisual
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

struct FShot
{
	FString Name;
	bool bSideCamera = false;
	// <0: no sit pose; otherwise seconds into each opponent's sit-down clip.
	float SitSeconds = -1.f;
	// 0/1 = Across plays A/B frozen at PlaySeconds.
	int32 PlayVariant = INDEX_NONE;
	float PlaySeconds = 0.f;
};

class FCaptures final : public IAutomationLatentCommand
{
	FAutomationTestBase* Test;
	TWeakObjectPtr<ADominoPlayerController> Controller;
	TWeakObjectPtr<ACameraActor> SideCamera;
	TArray<FShot> Shots;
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

	TArray<ADominoCharacterPresentation*> Opponents() const
	{
		TArray<ADominoCharacterPresentation*> Result;
		if (!Controller.IsValid()) return Result;
		for (TActorIterator<ADominoCharacterPresentation> It(Controller->GetWorld()); It; ++It)
			if (!It->IsHidden() && It->GetRole() != EDominoCharacterRole::Invalid) Result.Add(*It);
		return Result;
	}

	UStaticMeshComponent* ChairFor(ADominoCharacterPresentation* Character, int32& OutSlot) const
	{
		OutSlot = Character->GetRole() == EDominoCharacterRole::Across ? 1 : Character->GetRole() == EDominoCharacterRole::Left ? 2 : 3;
		for (TActorIterator<ADominoCafeEnvironmentV2> It(Controller->GetWorld()); It; ++It)
		{
			TArray<UStaticMeshComponent*> Chairs;
			It->GetPremiumChairVisuals(Chairs);
			if (Chairs.IsValidIndex(OutSlot)) return Chairs[OutSlot];
		}
		return nullptr;
	}

	// Freeze every opponent on an exact clip time; the actor tick (and thus the chair
	// driver and tile release) is paused so the chair can be posed to the same time.
	void Pose(const FShot& Shot)
	{
		static const TCHAR* Identities[] = {TEXT("Young"), TEXT("Mature"), TEXT("Elder")};
		for (ADominoCharacterPresentation* Character : Opponents())
		{
			USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
			Character->SetActorTickEnabled(false);
			int32 Slot = 0;
			UStaticMeshComponent* Chair = ChairFor(Character, Slot);
			const FTransform Home = DominoPremiumTablePresentation::ChairTransform(Slot);
			float Pull = 0.f;
			UAnimSequence* Clip = nullptr;
			float Time = 0.f;
			if (Shot.SitSeconds >= 0.f)
			{
				const TCHAR* Identity = Identities[int32(Character->GetRole())];
				Clip = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_SitDown_%s.A_V2_SitDown_%s"), Identity, Identity));
				Time = Shot.SitSeconds;
				Pull = ADominoCharacterPresentation::SitChairPullback(Time);
			}
			else if (Shot.PlayVariant != INDEX_NONE && Character->GetRole() == EDominoCharacterRole::Across)
			{
				IConsoleManager::Get().FindConsoleVariable(TEXT("dom.PlayVariant"))->Set(Shot.PlayVariant, ECVF_SetByCode);
				Character->SetActorTickEnabled(true);
				Test->TestTrue(TEXT("Confirmed tile play starts for the capture"), Character->TriggerConfirmedTilePlay(5, 3,
					FTransform(FRotator(0.f, 90.f, 0.f), Character->GetActorLocation() + Character->GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 31.f))));
				Character->SetActorTickEnabled(false);
				Clip = Cast<UAnimSequence>(Mesh->GetSingleNodeInstance() ? Mesh->GetSingleNodeInstance()->GetCurrentAsset() : nullptr);
				Time = Shot.PlaySeconds;
			}
			if (Chair) Chair->SetRelativeLocation(Home.GetLocation() + Home.GetLocation().GetSafeNormal2D() * Pull);
			if (Clip && Mesh)
			{
				if (Shot.SitSeconds >= 0.f) Mesh->PlayAnimation(Clip, false);
				Mesh->SetPosition(Time, false);
				Mesh->SetPlayRate(0.f);
			}
		}
	}

	void AimSideCamera()
	{
		ADominoCharacterPresentation* Across = nullptr;
		for (ADominoCharacterPresentation* Character : Opponents())
			if (Character->GetRole() == EDominoCharacterRole::Across) Across = Character;
		if (!Across) return;
		if (!SideCamera.IsValid())
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			SideCamera = Controller->GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			SideCamera->GetCameraComponent()->SetFieldOfView(55.f);
			SideCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		// Three-quarter view from the table side, so the chair pull/push and feet read.
		const FVector Base = Across->GetActorLocation();
		const FVector Forward = Across->GetActorForwardVector();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		const FVector Location = Base - Forward * 45.f + Right * 235.f + FVector(0.f, 0.f, 85.f);
		const FVector Target = Base + Forward * 5.f + FVector(0.f, 0.f, 15.f);
		SideCamera->SetActorLocationAndRotation(Location, (Target - Location).Rotation());
	}

	void ReceivedScreenshot(int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (bCaptured || !Shots.IsValidIndex(ShotIndex)) return;
		bCaptured = true;
		int32 Lit = 0;
		for (const FColor& Pixel : Pixels) Lit += (Pixel.R + Pixel.G + Pixel.B) > 40;
		Test->TestTrue(*FString::Printf(TEXT("%s is a lit render"), *Shots[ShotIndex].Name), Lit > Pixels.Num() / 3);
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
		Test->TestTrue(TEXT("Screenshot saved"), FFileHelper::SaveArrayToFile(Png, *FPaths::Combine(Output, Shots[ShotIndex].Name + TEXT(".png"))));
	}

public:
	explicit FCaptures(FAutomationTestBase* InTest) : Test(InTest)
	{
		Output = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SitPlace/Screens")));
		IFileManager::Get().MakeDirectory(*Output, true);
		auto Add = [this](const TCHAR* Name, bool bSide, float Sit, int32 Variant = INDEX_NONE, float Play = 0.f)
		{ FShot Shot; Shot.Name = Name; Shot.bSideCamera = bSide; Shot.SitSeconds = Sit; Shot.PlayVariant = Variant; Shot.PlaySeconds = Play; Shots.Add(Shot); };
		Add(TEXT("01_SitDown_Standing_PlayerView"), false, .25f);
		Add(TEXT("02_SitDown_Standing_Side"), true, .25f);
		Add(TEXT("03_SitDown_Lowering_Side"), true, .95f);
		Add(TEXT("04_SitDown_Lowering_PlayerView"), false, .95f);
		Add(TEXT("05_SitDown_ScootIn_Side"), true, 1.9f);
		Add(TEXT("06_Seated_Side"), true, 3.2f);
		Add(TEXT("07_Seated_PlayerView"), false, 3.2f);
		Add(TEXT("08_PlaceTileA_Release_PlayerView"), false, -1.f, 0, .42f);
		Add(TEXT("09_PlaceTileA_Release_Side"), true, -1.f, 0, .42f);
		Add(TEXT("10_PlaceTileB_Lift_PlayerView"), false, -1.f, 1, .30f);
		Add(TEXT("11_PlaceTileB_Release_PlayerView"), false, -1.f, 1, .42f);
		Add(TEXT("12_PlaceTileB_Lift_Side"), true, -1.f, 1, .30f);
		Add(TEXT("13_PlaceTileB_Release_Side"), true, -1.f, 1, .42f);
	}
	~FCaptures()
	{
		if (CaptureDelegate.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(CaptureDelegate);
		if (SideCamera.IsValid()) SideCamera->Destroy();
		if (IConsoleVariable* Variant = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.PlayVariant"))) Variant->Set(-1, ECVF_SetByCode);
	}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > ShaderDeadline) { Test->AddError(TEXT("Shader warm-up exceeded 18 minutes")); return true; }
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { Deadline = Now + 300; Next = Now + 6.; return false; }
		if (Now > Deadline) { Test->AddError(TEXT("Sit/place capture timed out")); return true; }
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
		if (Stage == 1)
		{
			auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
			if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
			if (auto* GameMode = Controller->GetWorld()->GetAuthGameMode())
				Controller->GetWorld()->GetTimerManager().ClearAllTimersForObject(GameMode);
			// Hold the local turn so no bot plays over the posed captures.
			if (auto* Player = Controller->GetPlayerState<ADominoPlayerState>()) State->CurrentPlayerIndex = Player->SeatIndex;
			State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 600.f;
			Controller->SetViewMode(EDominoViewMode::ImmersiveSeated);
			Controller->GetViewRig()->CompleteCameraBlendForTest();
			Test->TestEqual(TEXT("Three opponents are visible in real gameplay"), Opponents().Num(), 3);
			Stage = 2; Next = Now + 3.; return false;
		}
		if (Stage == 2)
		{
			if (!Shots.IsValidIndex(ShotIndex)) { Stage = 3; return false; }
			const FShot& Shot = Shots[ShotIndex];
			if (!bRequested)
			{
				Pose(Shot);
				if (Shot.bSideCamera) { AimSideCamera(); Controller->SetViewTarget(SideCamera.Get()); }
				else if (Controller->GetViewRig()) Controller->SetViewTarget(Controller->GetViewRig());
				Controller->PlayerCameraManager->UpdateCamera(0.f);
				bRequested = true; bCaptured = false;
				Next = Now + 1.5; return false;
			}
			if (!CaptureDelegate.IsValid())
				CaptureDelegate = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FCaptures::ReceivedScreenshot);
			if (!bCaptured)
			{
				if (bRequested && Next > 0)
				{
					FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, Shot.Name + TEXT(".png")), false, false);
					Next = -1; // wait for the delegate
				}
				return false;
			}
			++ShotIndex; bRequested = false; Next = Now + .2;
			return false;
		}
		for (ADominoCharacterPresentation* Character : Opponents())
		{
			if (USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>()) Mesh->SetPlayRate(1.f);
			Character->SetActorTickEnabled(true);
		}
		Test->TestEqual(TEXT("All sit/place captures were written"), ShotIndex, Shots.Num());
		return true;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSitPlaceVisualTest, "Dominonline.SitPlace.Visual.Captures",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoSitPlaceVisualTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(DominoSitPlaceVisual::FCaptures(this));
	return true;
}
#endif
