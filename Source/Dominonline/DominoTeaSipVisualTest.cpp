// Rendered evidence for the opponents' "sip tea while waiting" gesture in the real café world.
// Run: UnrealEditor-Cmd Dominonline.uproject /Game/Maps/CafeGameplay_V2 -game -d3d11 -FeatureLevelES31 -RenderOffscreen
//      -ResX=1280 -ResY=720 -DominoNetworkFixture -ExecCmds="Automation RunTests Dominonline.TeaSip.Visual"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoCharacterPresentation.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTableProps.h"
#include "DominoViewRig.h"
#include "DominonlineAccountSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Animation/AnimSingleNodeInstance.h"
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
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace DominoTeaSipVisual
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
	float Seconds = 0.f;
	bool bSideCamera = false;
};

class FCaptures final : public IAutomationLatentCommand
{
	FAutomationTestBase* Test;
	TWeakObjectPtr<ADominoPlayerController> Controller;
	TWeakObjectPtr<ACameraActor> SideCamera;
	TArray<FShot> Shots;
	TMap<ADominoCharacterPresentation*, FTransform> GlassRest;
	FString Output;
	FDelegateHandle CaptureDelegate;
	double Deadline = FPlatformTime::Seconds() + 300;
	double ShaderDeadline = FPlatformTime::Seconds() + 18 * 60;
	double Next = 0;
	int32 Stage = 0;
	int32 ShotIndex = 0;
	int32 Attempts = 0;
	int32 PoseStep = 0;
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

	UStaticMeshComponent* GlassFor(ADominoCharacterPresentation* Character) const
	{
		for (TActorIterator<ADominoTablePropPresenter> It(Controller->GetWorld()); It; ++It)
		{
			const EDominoTableSeat Seat = Character->GetRole() == EDominoCharacterRole::Left ? EDominoTableSeat::Left
				: Character->GetRole() == EDominoCharacterRole::Across ? EDominoTableSeat::Across : EDominoTableSeat::Right;
			return It->GetSlotComponent(Seat, EDominoTablePropSlot::Drink);
		}
		return nullptr;
	}

	/** Palm centre: halfway from the wrist to the middle-finger knuckle. */
	static FVector Palm(ADominoCharacterPresentation* Character)
	{
		USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
		return (Mesh->GetBoneLocation(TEXT("CC_Base_R_Hand")) + Mesh->GetBoneLocation(TEXT("CC_Base_R_Mid1"))) * .5f;
	}

	/** Step 0 restarts the sip frozen before the grab, step 1 closes the hand on the glass, step 2 goes to the shot time. */
	void Pose(float Seconds, int32 Step)
	{
		const float Grab = ADominoCharacterPresentation::TeaSipGrabSeconds;
		for (ADominoCharacterPresentation* Character : Opponents())
		{
			USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
			if (!Mesh || !GlassRest.Contains(Character)) continue;
			// Side shots leave the Right opponent off-screen; its pose must still refresh for the palm checks.
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			if (Step == 0)
			{
				// A turn tick cancels any previous sip cleanly (glass home, idle), then a fresh one starts.
				Character->UpdateState(Character->IsBot(), true);
				Character->UpdateState(Character->IsBot(), false);
				Test->TestTrue(TEXT("Tea sip (re)starts for the capture"), Character->TriggerTeaSip());
				Mesh->SetPlayRate(0.f);
				Mesh->SetPosition(FMath::Min(Seconds, Grab - .05f), false);
			}
			else if (Step == 1 && Seconds > Grab) Mesh->SetPosition(Grab + .03f, false);
			else if (Step == 2) Mesh->SetPosition(Seconds, false);
			Mesh->RefreshBoneTransforms();
			Mesh->UpdateChildTransforms();
		}
	}

	void CheckShot(const FShot& Shot)
	{
		for (ADominoCharacterPresentation* Character : Opponents())
		{
			UStaticMeshComponent* Glass = GlassFor(Character);
			if (!Glass || !Character->IsSippingTea()) continue;
			const FString Who = Character->GetRole() == EDominoCharacterRole::Across ? TEXT("Across")
				: Character->GetRole() == EDominoCharacterRole::Left ? TEXT("Left") : TEXT("Right");
			const FVector Glass3D = Glass->GetComponentLocation();
			const float PalmGap = FVector::Dist2D(Palm(Character), Glass3D);
			Test->AddInfo(FString::Printf(TEXT("%s %s: held=%d palm-to-glass %.1f cm (horizontal), glass height %.1f cm"),
				*Shot.Name, *Who, Character->IsHoldingTeaGlass(), PalmGap, Glass3D.Z));
			const float Lift = Glass3D.Z - GlassRest.FindRef(Character).GetLocation().Z;
			if (FMath::IsNearlyEqual(Shot.Seconds, ADominoCharacterPresentation::TeaSipGrabSeconds + .03f, .01f))
			{
				Test->TestTrue(*FString::Printf(TEXT("%s: glass is held at the grab"), *Who), Character->IsHoldingTeaGlass());
				Test->TestTrue(*FString::Printf(TEXT("%s: the palm closes on the glass (< 6 cm)"), *Who), PalmGap < 6.f);
			}
			if (Shot.Seconds > 1.6f && Shot.Seconds < 2.1f)
				Test->TestTrue(*FString::Printf(TEXT("%s: glass is lifted to the mouth"), *Who), Lift > 15.f);
			if (Shot.Seconds > ADominoCharacterPresentation::TeaSipReleaseSeconds)
			{
				Test->TestFalse(*FString::Printf(TEXT("%s: glass is let go"), *Who), Character->IsHoldingTeaGlass());
				Test->TestTrue(*FString::Printf(TEXT("%s: glass is back on its spot"), *Who),
					Glass->GetComponentTransform().Equals(GlassRest.FindRef(Character), .01f));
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
			SideCamera->GetCameraComponent()->SetFieldOfView(42.f);
			SideCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		// Three-quarter view from the drink side (the sitter's right), at face height.
		const FVector Base = Across->GetActorLocation();
		const FVector Forward = Across->GetActorForwardVector();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		const FVector Location = Base + Forward * 55.f + Right * 95.f + FVector(0.f, 0.f, 62.f);
		const FVector Target = Base + Forward * 18.f + Right * 10.f + FVector(0.f, 0.f, 45.f);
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

	void Restore()
	{
		for (ADominoCharacterPresentation* Character : Opponents())
		{
			if (USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>()) Mesh->SetPlayRate(1.f);
			Character->UpdateState(Character->IsBot(), true);
			Character->UpdateState(Character->IsBot(), false);
		}
	}

public:
	explicit FCaptures(FAutomationTestBase* InTest) : Test(InTest)
	{
		Output = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TeaSip/Screens")));
		IFileManager::Get().MakeDirectory(*Output, true);
		auto Add = [this](const TCHAR* Name, float Seconds, bool bSide) { FShot Shot; Shot.Name = Name; Shot.Seconds = Seconds; Shot.bSideCamera = bSide; Shots.Add(Shot); };
		// Each shot restarts the sip, closes the hand at the grab (the glass attaches there), then moves to the shot time.
		Add(TEXT("01_Idle_PlayerView"), 0.f, false);
		Add(TEXT("02_Reach_Side"), .6f, true);
		Add(TEXT("03_Grab_Side"), ADominoCharacterPresentation::TeaSipGrabSeconds + .03f, true);
		Add(TEXT("04_Grab_PlayerView"), ADominoCharacterPresentation::TeaSipGrabSeconds + .04f, false);
		Add(TEXT("05_Lift_Side"), 1.35f, true);
		Add(TEXT("06_Sip_PlayerView"), 1.85f, false);
		Add(TEXT("07_Sip_Side"), 1.9f, true);
		Add(TEXT("08_PutBack_Side"), 2.45f, true);
		Add(TEXT("09_Released_Side"), 2.8f, true);
		Add(TEXT("10_Released_PlayerView"), 2.85f, false);
		Add(TEXT("11_End_PlayerView"), 3.2f, false);
	}
	~FCaptures()
	{
		if (CaptureDelegate.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(CaptureDelegate);
		if (SideCamera.IsValid()) SideCamera->Destroy();
	}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now > ShaderDeadline) { Test->AddError(TEXT("Shader warm-up exceeded 18 minutes")); Restore(); return true; }
		if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { Deadline = Now + 300; Next = Now + 6.; return false; }
		if (Now > Deadline) { Test->AddError(TEXT("Tea sip capture timed out")); Restore(); return true; }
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
			// Hold the local turn so the three opponents are all waiting.
			if (auto* Player = Controller->GetPlayerState<ADominoPlayerState>()) State->CurrentPlayerIndex = Player->SeatIndex;
			State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 600.f;
			Controller->SetViewMode(EDominoViewMode::ImmersiveSeated);
			Controller->GetViewRig()->CompleteCameraBlendForTest();
			Test->TestEqual(TEXT("Three opponents are visible in real gameplay"), Opponents().Num(), 3);
			// Let the sit-down intros and the deal shuffle finish.
			Stage = 2; Next = Now + 6.; return false;
		}
		if (Stage == 2)
		{
			// Every opponent with a drink starts the sip together, once all of them are back in their idles.
			bool bAllIdle = true;
			for (ADominoCharacterPresentation* Character : Opponents())
			{
				USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
				const UAnimationAsset* Asset = Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetSingleNodeInstance()->GetCurrentAsset() : nullptr;
				bAllIdle &= Asset && Asset->GetName().Contains(TEXT("Idle"));
			}
			if (!bAllIdle && ++Attempts < 40) { Next = Now + .5; return false; }
			int32 Started = 0, WithDrink = 0;
			for (ADominoCharacterPresentation* Character : Opponents())
			{
				UStaticMeshComponent* Glass = GlassFor(Character);
				if (!Glass || !Glass->GetStaticMesh() || !Glass->IsVisible()) continue;
				++WithDrink;
				Test->TestTrue(TEXT("Seat drink is assigned to its opponent"), Character->HasSeatDrink());
				Test->TestTrue(TEXT("Seat drink sits where the clip's hand closes"), Character->IsSeatDrinkReachable());
				if (Character->TriggerTeaSip())
				{
					++Started;
					GlassRest.Add(Character, Glass->GetComponentTransform());
					Character->UpdateState(Character->IsBot(), true);
					Character->UpdateState(Character->IsBot(), false);
				}
			}
			Test->TestTrue(TEXT("At least one opponent has a drink to sip"), WithDrink > 0);
			Test->TestEqual(TEXT("Every opponent with a drink sips"), Started, WithDrink);
			Stage = 3; Next = Now + .5; return false;
		}
		if (Stage == 3)
		{
			if (!Shots.IsValidIndex(ShotIndex)) { Stage = 4; return false; }
			const FShot& Shot = Shots[ShotIndex];
			if (PoseStep < 2)
			{
				Pose(Shot.Seconds, PoseStep++);
				Next = Now + .4; return false;
			}
			if (!bRequested)
			{
				Pose(Shot.Seconds, 2);
				if (Shot.bSideCamera) { AimSideCamera(); Controller->SetViewTarget(SideCamera.Get()); }
				else if (Controller->GetViewRig()) Controller->SetViewTarget(Controller->GetViewRig());
				Controller->PlayerCameraManager->UpdateCamera(0.f);
				bRequested = true; bCaptured = false;
				Next = Now + 1.2; return false;
			}
			if (!CaptureDelegate.IsValid())
				CaptureDelegate = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FCaptures::ReceivedScreenshot);
			if (!bCaptured)
			{
				if (Next > 0)
				{
					CheckShot(Shot);
					FScreenshotRequest::RequestScreenshot(FPaths::Combine(Output, Shot.Name + TEXT(".png")), false, false);
					Next = -1; // wait for the delegate
				}
				return false;
			}
			++ShotIndex; bRequested = false; PoseStep = 0; Next = Now + .2;
			return false;
		}
		Restore();
		Test->TestEqual(TEXT("All tea sip captures were written"), ShotIndex, Shots.Num());
		return true;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTeaSipVisualTest, "Dominonline.TeaSip.Visual.Captures",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoTeaSipVisualTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(DominoTeaSipVisual::FCaptures(this));
	return true;
}
#endif
