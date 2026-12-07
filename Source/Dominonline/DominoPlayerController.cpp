// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPlayerController.h"
#include "DominoBranding.h"
#include "DominoTablePresentation.h"
#include "DominoPresentationTiming.h"
#include "DominoPresentationAudio.h"
#include "DominoBoardLayout.h"
#include "DominoText.h"
#include "DominoComputerLevels.h"
#include "DominoMatchOptions.h"
#include "DominoPlayerStats.h"
#include "DominoAchievements.h"
#include "DominoSeasonalEvents.h"
#include "DominoHandReplay.h"

#include "DominoGameMode.h"
#include "DominoPrototypeHUDWidget.h"
#include "Blueprint/UserWidget.h"
#include "Domino3DPrototype.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "InputCoreTypes.h"
#include "DominoPlayerState.h"
#include "DominoTransportSubsystem.h"
#include "Dom/JsonObject.h"
#include "DominoGameState.h"
#include "DominoCharacterPresentation.h"
#include "DominoCafeEnvironment.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoVenues.h"
#include "DominoMainMenuWidget.h"
#include "DominoVariantWidget.h"
#include "DominonlineSecureGameInstance.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominoReconnectStatusWidget.h"
// Used in every build (offline coin flow, telemetry), not only in the editor.
#include "DominonlineRewardSubsystem.h"
#include "DominoTelemetry.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineQAControlCenter.h"
#endif
#include "DominoShufflePresentation.h"
#include "DominoTableProps.h"
#include "DominoSeasonCafeDecor.h"
#include "DominonlineInventorySubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/BlueprintPlatformLibrary.h"
#include "Misc/CoreDelegates.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformMisc.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

static EDominoCharacterRole GetRelativeCharacterRole(int32 LocalSeat, int32 OpponentSeat, bool bV2 = false)
{
	if (LocalSeat < 0 || LocalSeat > 3 || OpponentSeat < 0 || OpponentSeat > 3 || LocalSeat == OpponentSeat)
	{
		return EDominoCharacterRole::Invalid;
	}
	if (OpponentSeat == (LocalSeat + 1) % 4) return bV2 ? EDominoCharacterRole::Left : EDominoCharacterRole::Right;
	if (OpponentSeat == (LocalSeat + 2) % 4) return EDominoCharacterRole::Across;
	if (OpponentSeat == (LocalSeat + 3) % 4) return bV2 ? EDominoCharacterRole::Right : EDominoCharacterRole::Left;
	return EDominoCharacterRole::Invalid;
}

namespace DominoPresentation
{
	constexpr float LookKeyStepDegrees = 12.f;
}

ADominoPlayerController::ADominoPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableTouchEvents = true;
	bEnableMouseOverEvents = true;
	PrototypeHUDWidgetClass = UDominoPrototypeHUDWidget::StaticClass();
}

void ADominoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ADominoPlayerController::ToggleViewMode);
		InputComponent->BindKey(EKeys::Android_Back, IE_Pressed, this, &ADominoPlayerController::HandleBackKey);
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ADominoPlayerController::HandleBackKey);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ADominoPlayerController::ResetImmersiveLook);
		InputComponent->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &ADominoPlayerController::ResetImmersiveLook);
		InputComponent->BindKey(EKeys::A, IE_Pressed, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::A, IE_Repeat, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::Left, IE_Repeat, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::D, IE_Repeat, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::Right, IE_Repeat, this, &ADominoPlayerController::LookRight);
	}
}

void ADominoPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// MASTER 10.4: this project owns touch placement through Slate/UMG widgets.
	// Clear the engine touch interface every time a controller enters play so a
	// platform default cannot resurrect the translucent dual joystick.
	bShowMouseCursor = true;
	bEnableTouchEvents = true;
	ActivateTouchInterface(nullptr);

	if (!IsLocalController())
	{
		return;
	}
	// Older installations may have saved Portrait; the game now stays landscape.
	GameplayOrientation = EDominoGameplayOrientation::Landscape;
	CameraControlPreference = DominoMobilePresentation::LoadCameraControlPreference(GGameUserSettingsIni);
	SetMotionControlsEnabled(CameraControlPreference.bGyroscopeEnabled);
	ApplicationForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(
		this, &ADominoPlayerController::HandleApplicationEnteredForeground);
	RequestPresentationOrientation(true);

	ViewRig = GetWorld()->SpawnActor<ADominoViewRig>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (ViewRig)
	{
		ViewRig->ApplyViewMode(ViewMode);
		SetViewTarget(ViewRig);
	}
	int32 ViewportWidth = 0, ViewportHeight = 0;
	GetViewportSize(ViewportWidth, ViewportHeight);
	ApplyPresentationViewport(FIntPoint(ViewportWidth, ViewportHeight));

	BoardVisualizer = GetWorld()->SpawnActor<ADominoBoardVisualizer>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (BoardVisualizer) BoardVisualizer->AddTickPrerequisiteActor(this);

	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		TArray<AActor*> ExistingV2Environments;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ADominoCafeEnvironmentV2::StaticClass(), ExistingV2Environments);
		CafeEnvironmentV2 = ExistingV2Environments.Num() > 0
			? Cast<ADominoCafeEnvironmentV2>(ExistingV2Environments[0])
			: GetWorld()->SpawnActor<ADominoCafeEnvironmentV2>(FVector::ZeroVector, FRotator::ZeroRotator);
		// The saved environment is the V2 presentation coordinate space. Chair
		// adjustments stay independent of character seat anchors within this space.
		if (CafeEnvironmentV2)
		{
			RefreshTableCloth();
			if (ViewRig) ViewRig->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
			if (BoardVisualizer) BoardVisualizer->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
			TablePropPresenter = GetWorld()->SpawnActor<ADominoTablePropPresenter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (TablePropPresenter)
			{
				TablePropPresenter->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
				TablePropPresenter->SetPresentationHidden(true);
			}
			// Seasonal cafe decor (Yeni il): follows UDominoSeasonSubsystem on its own, presentation only.
			if (auto* Decor = GetWorld()->SpawnActor<ADominoSeasonCafeDecor>(FVector::ZeroVector, FRotator::ZeroRotator))
				Decor->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
			TablePropBotSeed = (uint32)FMath::Rand();
			// Local cosmetic venue; the classic café stays the default and gameplay never reads it.
			if (IsLocalController()) DominoVenues::Apply(CafeEnvironmentV2, DominoVenues::GetSelected());
		}
	}
	else
	{
		CafeEnvironment = GetWorld()->SpawnActor<ADominoCafeEnvironment>(FVector::ZeroVector, FRotator::ZeroRotator);
	}

	// V2 uses the same placed lights in editor and runtime, not this V1 wash.
	if (!CafeEnvironmentV2)
	if (APointLight* PrototypeLight = GetWorld()->SpawnActor<APointLight>(
		FVector(0.0f, 0.0f, 650.0f), FRotator::ZeroRotator))
	{
		if (UPointLightComponent* LightComponent =
			Cast<UPointLightComponent>(PrototypeLight->GetLightComponent()))
		{
			LightComponent->SetIntensity(60000.0f);
			LightComponent->SetAttenuationRadius(1800.0f);
			LightComponent->SetCastShadows(false);
			LightComponent->SetUseTemperature(true);
			LightComponent->SetTemperature(3400.f);
		}
	}

	if (PrototypeHUDWidgetClass)
	{
		PrototypeHUDWidget = CreateWidget<UDominoPrototypeHUDWidget>(
			this,
			PrototypeHUDWidgetClass);
		if (PrototypeHUDWidget)
		{
			PrototypeHUDWidget->InitializeForPlayer(this);
			PrototypeHUDWidget->AddToViewport();
			UE_LOG(LogTemp, Display, TEXT("Domino prototype HUD created for local player"));
			bShowMouseCursor = true;
			FInputModeGameAndUI InputMode;
			InputMode.SetHideCursorDuringCapture(false);
			SetInputMode(InputMode);
		}
	}

	MainMenuWidget = CreateWidget<UDominoMainMenuWidget>(this, UDominoMainMenuWidget::StaticClass());
	if (MainMenuWidget)
	{
		MainMenuWidget->InitializeForPlayer(this);
		MainMenuWidget->AddToViewport(100);
		if (PrototypeHUDWidget)
		{
			PrototypeHUDWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		bInMainMenu = true;
		if (ViewRig) ViewRig->SetFrontEndComposition(true);
		if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(true);
		bShowMouseCursor = true;
		FInputModeUIOnly MenuInputMode;
		MenuInputMode.SetWidgetToFocus(MainMenuWidget->TakeWidget());
		SetInputMode(MenuInputMode);
		if (auto* Runtime = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
			Runtime && Runtime->bRematchVsComputerPending && GetNetMode() == NM_Standalone)
		{
			Runtime->bRematchVsComputerPending = false;
			GetWorldTimerManager().SetTimerForNextTick(this, &ADominoPlayerController::StartVsComputerFromMainMenu);
		}
	}

	if (auto* SecureGameInstance = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
		SecureGameInstance && SecureGameInstance->IsPlayerHostedRoom() && GetNetMode() != NM_Standalone)
	{
		EnterPlayerHostedLobby();
		if (PrototypeHUDWidget)
		{
			if (SecureGameInstance->IsHostingPlayerRoom())
			{
				PrototypeHUDWidget->SetRoomInviteCode(SecureGameInstance->GetPlayerHostedRoomCode(), SecureGameInstance->GetPlayerHostedRoomName());
			}
			else
			{
				PrototypeHUDWidget->SetFeedbackText(TEXT("Otağa qoşuldunuz. Digər oyunçular gözlənilir."), true);
			}
		}
		if (auto* FriendRooms = GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>()) FriendRooms->OnLocalLobbyReady();
	}
}

void ADominoPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (VariantWidget)
	{
		VariantWidget->StopMatch();
		VariantWidget->RemoveFromParent();
		VariantWidget = nullptr;
	}
	if(UdpStatusWidget){UdpStatusWidget->RemoveFromParent();UdpStatusWidget=nullptr;}
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (QAControlCenter)
	{
		QAControlCenter->CloseControlCenter();
		QAControlCenter = nullptr;
	}
	if (GetGameInstance())
		if (auto* Rewards = GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>())
			Rewards->ResetDeveloperPreview();
#endif
	if (ApplicationForegroundHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(ApplicationForegroundHandle);
		ApplicationForegroundHandle.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

#if WITH_EDITOR && !UE_BUILD_SHIPPING
void ADominoPlayerController::DominoPreview()
{
	if (!IsLocalController() || !GetGameInstance()) return;
	auto* Rewards = GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>();
	if (!Rewards || !Rewards->OpenDeveloperPreviewPanel())
		UE_LOG(LogTemp, Warning, TEXT("GAME-001 preview is available only in standalone PIE from the main menu, with no real reward screen active."));
}

void ADominoPlayerController::DominoQA()
{
	if (!IsLocalController() || !GetWorld() || GetWorld()->WorldType != EWorldType::PIE || GetNetMode() != NM_Standalone)
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINONLINE QA is available only from a local Standalone PIE game."));
		return;
	}
	if (QAControlCenter && QAControlCenter->IsInViewport())
	{
		QAControlCenter->CloseControlCenter();
		QAControlCenter = nullptr;
		return;
	}
	QAControlCenter = CreateWidget<UDominonlineQAControlCenter>(this, UDominonlineQAControlCenter::StaticClass());
	if (!QAControlCenter)
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not create the DOMINONLINE QA Control Center."));
		return;
	}
	QAControlCenter->InitializeForController(this);
	QAControlCenter->AddToViewport(2000);
}
#endif

void ADominoPlayerController::SetViewMode(EDominoViewMode NewMode)
{
	if (NewMode != EDominoViewMode::ClassicTable && NewMode != EDominoViewMode::ImmersiveSeated)
	{
		return;
	}
	ViewMode = NewMode;
	if (ViewRig)
	{
		ViewRig->ApplyViewMode(NewMode);
		ApplyCombinedCameraOrbit();
	}
	CaptureGyroscopeNeutral();
	UpdateLocalHandPresentation();
}

void ADominoPlayerController::ToggleViewMode()
{
	SetViewMode(ViewMode == EDominoViewMode::ClassicTable
		? EDominoViewMode::ImmersiveSeated : EDominoViewMode::ClassicTable);
}

void ADominoPlayerController::AddImmersiveLookInput(float YawDelta)
{
	bIsRecenteringLook = false;
	SetImmersiveLookYaw(CurrentImmersiveYaw + YawDelta);
}

void ADominoPlayerController::LookLeft()
{
	AddImmersiveLookInput(-DominoPresentation::LookKeyStepDegrees);
}

void ADominoPlayerController::LookRight()
{
	AddImmersiveLookInput(DominoPresentation::LookKeyStepDegrees);
}

void ADominoPlayerController::ResetImmersiveLook()
{
	bIsRecenteringLook = true;
	TouchOrbitVelocity = 0.f;
	CaptureGyroscopeNeutral();
}

void ADominoPlayerController::SetImmersiveLookYaw(float Yaw)
{
	const float LookLimit = CafeEnvironmentV2 ? 30.f : 65.f;
	CurrentImmersiveYaw = FMath::Clamp(Yaw, -LookLimit, LookLimit);
	ApplyCombinedCameraOrbit();
}

void ADominoPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsLocalController())
	{
		if (VariantWidget)
		{
			int32 Width = 0, Height = 0;
			GetViewportSize(Width, Height);
			ApplyPresentationViewport(FIntPoint(Width, Height));
			return;
		}
		TickUdpReconnect();
		auto* Transport=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
		if(Transport)
		{
			Transport->TickOnlineRecovery();
			if(Transport->ConsumeOnlineLobbyLeaveConfirmed())
			{
				ReturnToMainMenu();
				return;
			}
		}
		if(IsCloudOnline() && bInMainMenu && Transport && Transport->GetRemoteMatchView().bValid)EnterPlayerHostedLobby();
		int32 ViewportWidth = 0, ViewportHeight = 0;
		GetViewportSize(ViewportWidth, ViewportHeight);
		ApplyPresentationViewport(FIntPoint(ViewportWidth, ViewportHeight));
		const auto* LobbyState=GetPresentationState();
		if (LobbyState && !bInMainMenu) RecordFinishedHandStats(*LobbyState);
		if(!IsCloudOnline() && !bLobbyNameSent && LobbyState && LobbyState->bSeatSelectionLobby && GetPresentationPlayer())
			if(auto* Accounts=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>():nullptr; Accounts && Accounts->IsReady())
			{
				const auto& Profile=Accounts->GetProfile();
				ServerSetLobbyDisplayName(Profile.Username.IsEmpty()?Profile.DisplayName:Profile.Username);
				bLobbyNameSent=true;
			}
		TickCameraControls(DeltaTime);
		if(LobbyState && LobbyState->bSeatSelectionLobby && !bInMainMenu)
		{
			const int32 Phase=int32(LobbyState->GameplayPhase);
			if(IsCloudOnline()&&ShufflePresentation&&LastBrandPhase==int32(EDominoGameplayPhase::WaitingForPlayers)&&LobbyState->bHandActive)
				ShufflePresentation->StartInitial(2);
			if(LastBrandPhase!=INDEX_NONE && Phase!=LastBrandPhase)
				if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)
				{
					if(Phase==int32(EDominoGameplayPhase::WaitingForPlayers))Brand->Begin(EDominoBrandDestination::Lobby);
					else if(LastBrandPhase==int32(EDominoGameplayPhase::WaitingForPlayers))Brand->Begin(EDominoBrandDestination::Gameplay);
				}
			LastBrandPhase=Phase;
		}
		if (bIsRecenteringLook)
		{
			float NewYaw = FMath::FInterpTo(CurrentImmersiveYaw, 0.f, DeltaTime, 6.f);
			if (FMath::IsNearlyZero(NewYaw, 0.1f))
			{
				NewYaw = 0.f;
				bIsRecenteringLook = false;
			}
			SetImmersiveLookYaw(NewYaw);
		}

		if (ShufflePresentation)
		{
			if (const auto* GS = GetPresentationState()) ShufflePresentation->Observe(*GS);
			if (bPendingVsComputerAfterShuffle && !ShufflePresentation->IsPresenting())
			{ bPendingVsComputerAfterShuffle = false; RequestStartVsComputerFromHUD(DominoMatchOptions::LoadSetTarget(GGameUserSettingsIni)); }
			if (BoardVisualizer)
			{
				const bool bResult = ShufflePresentation->GetStage() == EDominoShuffleStage::ResultHold;
				const TArray<FDominoPublicBoardTile>* ShownBoard = bResult ? &ShufflePresentation->GetResult().FinalBoard : nullptr;
				if (!bResult) HandReplayStart = -1.0;
				else if (IsHandReplaying())
				{
					const TArray<FDominoPublicBoardTile>& Final = ShufflePresentation->GetResult().FinalBoard;
					const double Elapsed = FPlatformTime::Seconds() - HandReplayStart;
					if (DominoHandReplay::IsFinished(Final.Num(), Elapsed)) HandReplayStart = -1.0;
					else
					{
						HandReplayBoard = DominoHandReplay::Prefix(Final, DominoHandReplay::VisibleTiles(Final.Num(), Elapsed));
						ShownBoard = &HandReplayBoard;
					}
				}
				BoardVisualizer->SetPresentationHistory(ShownBoard,
					ShufflePresentation->GetStage() == EDominoShuffleStage::Mixing || ShufflePresentation->GetStage() == EDominoShuffleStage::AwaitingDeal);
			}
			if (LocalShuffleBody) LocalShuffleBody->SetPresentationHidden(ShufflePresentation->GetStage() != EDominoShuffleStage::Mixing
				|| !GetPresentationPlayer() || ShufflePresentation->GetShuffleSeat() != GetPresentationPlayer()->SeatIndex);
		}
		RefreshLocalHandVisuals();
		UpdateCharacterPresentation();
	}
}

void ADominoPlayerController::TickCameraControls(float DeltaTime)
{
	// The 1v1 variant modes reuse the normal table camera, gestures and gyroscope.
	if ((bInMainMenu && !VariantWidget) || !ViewRig || DeltaTime < 0.f) return;
	if(auto* Brand=GetGameInstance()?GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr:nullptr; Brand && Brand->IsActive())
	{bTouchCandidate=false;bTouchOrbitActive=false;bTwoFingerGesture=false;TableDoubleTap.Cancel();TouchOrbitVelocity=0;bTouchSuppressedUntilRelease=true;return;}
	const bool bSettingsOpen = PrototypeHUDWidget && PrototypeHUDWidget->IsSettingsVisible();

	bool bPrimaryPressed = false;
	float TouchX = 0.f, TouchY = 0.f;
	GetInputTouchState(ETouchIndex::Touch1, TouchX, TouchY, bPrimaryPressed);
	bool bMultiTouch = false;
	int32 FingerCount=bPrimaryPressed?1:0;
	for (int32 Finger = static_cast<int32>(ETouchIndex::Touch2); Finger < static_cast<int32>(ETouchIndex::CursorPointerIndex); ++Finger)
	{
		float OtherX = 0.f, OtherY = 0.f;
		bool bOtherPressed = false;
		GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), OtherX, OtherY, bOtherPressed);
		bMultiTouch |= bOtherPressed;
		if (bOtherPressed) ++FingerCount;
	}

	const FVector2D TouchPosition(TouchX, TouchY);
	float SecondX=0, SecondY=0; bool bSecondPressed=false;
	GetInputTouchState(ETouchIndex::Touch2, SecondX, SecondY, bSecondPressed);
	const double InputNow = GetWorld()->GetRealTimeSeconds();
	if (bSettingsOpen)
	{
		bTouchCandidate = false;
		bTouchOrbitActive = false;
		TouchOrbitVelocity = 0.f;
		bTouchSuppressedUntilRelease = bPrimaryPressed || bMultiTouch;
		bTwoFingerGesture = false; TableDoubleTap.Cancel();
	}
	else if (bMultiTouch)
	{
		if(FingerCount!=2){bTwoFingerGesture=false;bTouchCandidate=false;}
		const FVector2D Second(SecondX,SecondY);
		const FVector2D Center=(TouchPosition+Second)*.5f;
		const float Distance=FVector2D::Distance(TouchPosition,Second);
		if (!bTwoFingerGesture && FingerCount==2 && bPrimaryPressed && bSecondPressed &&
			(bTouchCandidate || (!bTouchWasDown && CanStartCameraOrbitAt(TouchPosition)))
			&& CanStartCameraOrbitAt(Second))
		{
			bTwoFingerGesture=true; TwoFingerCenter=Center; TwoFingerDistance=Distance;
		}
		else if (bTwoFingerGesture && FingerCount==2 && bPrimaryPressed && bSecondPressed)
		{
			if (Distance>20.f && TwoFingerDistance>20.f) ViewRig->ZoomCamera(TwoFingerDistance/Distance);
			ViewRig->PanCamera(Center-TwoFingerCenter);
			TwoFingerCenter=Center; TwoFingerDistance=Distance;
		}
		bTouchSuppressedUntilRelease=true; bTouchOrbitActive=false; TouchOrbitVelocity=0;
		TableDoubleTap.Cancel();
	}
	else if (bPrimaryPressed)
	{
		if (!bTouchWasDown && !bTouchSuppressedUntilRelease)
		{
			bTouchCandidate = CanStartCameraOrbitAt(TouchPosition);
			if(!bTouchCandidate) TableDoubleTap.Cancel();
			TouchStartPosition = TouchPosition;
			LastTouchPosition = TouchPosition;
			TouchOrbitVelocity = 0.f;
			TouchPressTime = InputNow;
		}
		else if (!bTouchSuppressedUntilRelease && (bTouchCandidate || bTouchOrbitActive))
		{
			const FVector2D Travel = TouchPosition - TouchStartPosition;
			if (bTouchCandidate && Travel.Size() >= 14.f)
			{
				TableDoubleTap.Cancel();
				if (FMath::Abs(Travel.X) > FMath::Abs(Travel.Y) * 1.15f)
				{
					bTouchCandidate = false;
					bTouchOrbitActive = true;
				}
				else if (FMath::Abs(Travel.Y) > FMath::Abs(Travel.X))
				{
					bTouchCandidate = false;
				}
			}
			if (bTouchOrbitActive)
			{
				ApplyCameraPointerDelta(TouchPosition.X - LastTouchPosition.X, DeltaTime);
			}
			LastTouchPosition = TouchPosition;
		}
	}
	else
	{
		if (bTouchWasDown && bTouchCandidate && !bTouchSuppressedUntilRelease
			&& InputNow-TouchPressTime < .25 && FVector2D::Distance(LastTouchPosition,TouchStartPosition)<12.f)
			HandleEmptyTableTap(LastTouchPosition);
		bTouchCandidate = false;
		bTouchOrbitActive = false;
		bTwoFingerGesture=false; bTouchSuppressedUntilRelease=false;
		if (!bIsRecenteringLook && FMath::Abs(TouchOrbitVelocity) > 0.05f)
		{
			SetImmersiveLookYaw(CurrentImmersiveYaw + TouchOrbitVelocity * DeltaTime);
			TouchOrbitVelocity *= FMath::Exp(-8.f * DeltaTime);
		}
		else
		{
			TouchOrbitVelocity = 0.f;
		}
	}
	bTouchWasDown=bPrimaryPressed;

	// Preserve the existing desktop right-drag path. Left mouse remains entirely
	// available for tiles and HUD controls.
	if (!bSettingsOpen && IsInputKeyDown(EKeys::RightMouseButton))
	{
		float MouseX = 0.f, MouseY = 0.f;
		GetInputMouseDelta(MouseX, MouseY);
		if (!FMath::IsNearlyZero(MouseX)) ApplyCameraPointerDelta(MouseX, DeltaTime);
	}

	float TargetGyroscopeYaw = 0.f;
#if PLATFORM_ANDROID
	if (CameraControlPreference.bGyroscopeEnabled && !IsCameraGestureActive() && !bSettingsOpen)
	{
		FVector Tilt, RotationRate, Gravity, Acceleration;
		GetInputMotionState(Tilt, RotationRate, Gravity, Acceleration);
		const bool bMotionAvailable = Gravity.SizeSquared() > 0.01f || RotationRate.SizeSquared() > KINDA_SMALL_NUMBER;
		if (bMotionAvailable)
		{
			const bool bLandscapeRight = FPlatformMisc::GetDeviceOrientation() == EDeviceScreenOrientation::LandscapeRight;
			const float HorizontalTilt = DominoMobilePresentation::HorizontalTiltRadians(
				Tilt, IsPortraitPresentation(), bLandscapeRight);
			if (bGyroscopeNeedsNeutral)
			{
				GyroscopeNeutralRadians = HorizontalTilt;
				bGyroscopeNeedsNeutral = false;
			}
			const float RelativeTilt = FMath::FindDeltaAngleRadians(GyroscopeNeutralRadians, HorizontalTilt);
			const float FilteredTilt = DominoMobilePresentation::ApplyAngularDeadZone(RelativeTilt, FMath::DegreesToRadians(1.5f));
			TargetGyroscopeYaw = FMath::Clamp(
				FMath::RadiansToDegrees(FilteredTilt) * CameraControlPreference.GyroscopeSensitivity,
				-12.f, 12.f);
		}
	}
#endif
	CurrentGyroscopeYaw = FMath::FInterpTo(CurrentGyroscopeYaw, TargetGyroscopeYaw, DeltaTime, 5.f);
	ApplyCombinedCameraOrbit();
}

void ADominoPlayerController::ApplyCameraPointerDelta(float HorizontalPixels, float DeltaTime)
{
	const float Width = FMath::Max(1, PresentationViewport.X);
	const float YawDelta = (HorizontalPixels / Width) * 100.f * CameraControlPreference.TouchSensitivity;
	bIsRecenteringLook = false;
	SetImmersiveLookYaw(CurrentImmersiveYaw + YawDelta);
	TouchOrbitVelocity = FMath::Clamp(YawDelta / FMath::Max(DeltaTime, 1.f / 120.f), -100.f, 100.f);
}

bool ADominoPlayerController::CanStartCameraOrbitAt(const FVector2D& ScreenPosition) const
{
	if (VariantWidget)
	{
		if (!VariantWidget->IsCameraOrbitStartAllowed(ScreenPosition)) return false;
	}
	else if (bInMainMenu || !PrototypeHUDWidget ||
		!PrototypeHUDWidget->IsCameraOrbitStartAllowed(ScreenPosition, PresentationViewport)) return false;
	FHitResult Hit;
	if (GetHitResultAtScreenPosition(ScreenPosition, ECC_Visibility, true, Hit) && Cast<ADominoTileActor>(Hit.GetActor()))
	{
		return false;
	}
	return true;
}

void ADominoPlayerController::ApplyCombinedCameraOrbit()
{
	if (ViewRig) ViewRig->SetCameraOrbitYaw(CurrentImmersiveYaw + CurrentGyroscopeYaw);
}

void ADominoPlayerController::CaptureGyroscopeNeutral()
{
	bGyroscopeNeedsNeutral = true;
	CurrentGyroscopeYaw = 0.f;
	ApplyCombinedCameraOrbit();
}

void ADominoPlayerController::HandleBackKey()
{
	if (VariantWidget)
	{
		CloseVariant();
		return;
	}
	if (UDominoPrototypeHUDWidget* HUD = GetPrototypeHUDWidget()) HUD->HandleBackRequest();
}

void ADominoPlayerController::HandleApplicationEnteredForeground()
{
	bTouchCandidate = false;
	bTouchOrbitActive = false;
	TouchOrbitVelocity = 0.f;
	bTwoFingerGesture=false; bTouchWasDown=false; bTouchSuppressedUntilRelease=true; TableDoubleTap.Cancel();
	CaptureGyroscopeNeutral();
}

void ADominoPlayerController::SetGyroscopeCameraEnabled(bool bEnabled)
{
	CameraControlPreference.bGyroscopeEnabled = bEnabled;
	SetMotionControlsEnabled(bEnabled);
	CaptureGyroscopeNeutral();
	SaveCameraControlPreference();
}

namespace
{
	float NextCameraSensitivity(float Current, const float Low, const float Medium, const float High)
	{
		if (Current < (Low + Medium) * .5f) return Medium;
		if (Current < (Medium + High) * .5f) return High;
		return Low;
	}
}

void ADominoPlayerController::CycleGyroscopeCameraSensitivity()
{
	CameraControlPreference.GyroscopeSensitivity = NextCameraSensitivity(
		CameraControlPreference.GyroscopeSensitivity, .35f, .55f, .85f);
	CaptureGyroscopeNeutral();
	SaveCameraControlPreference();
}

void ADominoPlayerController::CycleTouchCameraSensitivity()
{
	CameraControlPreference.TouchSensitivity = NextCameraSensitivity(
		CameraControlPreference.TouchSensitivity, .60f, .85f, 1.15f);
	SaveCameraControlPreference();
}

void ADominoPlayerController::ResetCameraOrbit()
{
	bIsRecenteringLook = false;
	TouchOrbitVelocity = 0.f;
	CurrentImmersiveYaw = 0.f;
	CaptureGyroscopeNeutral();
	if (ViewRig) ViewRig->ResetNavigation();
}

void ADominoPlayerController::FitTableCamera()
{
	if (!ViewRig || !BoardVisualizer) return;
	const auto* State = GetPresentationState();
	if (!State) return;
	FBox Bounds(ForceInit);
	TArray<FDominoBoardTileLayout> Layout;
	if (FDominoBoardLayout::Calculate(State->PublicPlayedTiles,Layout,ADominoBoardVisualizer::GetV2ReadabilitySettings()))
		for (const auto& T:Layout)
			for (float X:{-1.f,1.f}) for(float Y:{-1.f,1.f})
				Bounds += ViewRig->GetActorTransform().InverseTransformPosition(BoardVisualizer->GetActorTransform().TransformPosition(
					T.Position+FVector(X*T.HalfExtent.X,Y*T.HalfExtent.Y,75.8f)));
	if (!Bounds.IsValid) { Bounds+=FVector(-48,-48,76); Bounds+=FVector(48,48,78); }
	// Fit the playable chain. The protected hand rack is framed separately by
	// the normal camera composition, and must not shrink board endpoints.
	ResetCameraOrbit(); ViewRig->FitLocalBounds(Bounds.ExpandBy(9.f));
}

bool ADominoPlayerController::IsEligiblePassTablePoint(const FVector2D& Position) const
{
	if (!CanStartCameraOrbitAt(Position) || IsGameplayPresentationBusy() || !BoardVisualizer) return false;
	FVector Origin,Direction;
	if (!DeprojectScreenPositionToWorld(Position.X,Position.Y,Origin,Direction)) return false;
	const FTransform Table=BoardVisualizer->GetActorTransform();
	const FVector O=Table.InverseTransformPosition(Origin), D=Table.InverseTransformVectorNoScale(Direction);
	if (D.Z>=-.001f) return false;
	const float Distance=(75.8f-O.Z)/D.Z;
	const FVector P=O+D*Distance;
	return Distance>0 && FMath::Abs(P.X)<48.f && FMath::Abs(P.Y)<48.f;
}

void ADominoPlayerController::HandleEmptyTableTap(const FVector2D& Position)
{
	const auto* State=GetPresentationState();
	const auto* SeatState=GetPresentationPlayer();
	if (!State || !SeatState || !State->bHandActive || State->CurrentPlayerIndex!=SeatState->SeatIndex
		|| !IsEligiblePassTablePoint(Position)) { TableDoubleTap.Cancel(); return; }
	const double Now=GetWorld()->GetRealTimeSeconds();
	if(TableDoubleTap.Tap(Position,Now,State->CurrentPlayerIndex,State->ServerTimerEndTime)) RequestPassFromHUD();
}

float ADominoPlayerController::GetCameraOrbitYaw() const
{
	return ViewRig ? ViewRig->GetCameraOrbitYaw() : CurrentImmersiveYaw + CurrentGyroscopeYaw;
}

void ADominoPlayerController::SaveCameraControlPreference()
{
	DominoMobilePresentation::SaveCameraControlPreference(CameraControlPreference, GGameUserSettingsIni);
}

void ADominoPlayerController::RefreshLocalHandVisuals()
{
	const FDominoPresentationPlayer* PS = GetPresentationPlayer();
	if (!PS) return;

	if (PS->PrivateHand.Num() != LastRenderedHandCount)
	{
		LastRenderedHandCount = PS->PrivateHand.Num();
		for (AActor* A : LocalHandVisuals) { if (A) A->Destroy(); }
		LocalHandVisuals.Empty();

		for (int32 i = 0; i < PS->PrivateHand.Num(); ++i)
		{
			ADominoTileActor* NewTile = GetWorld()->SpawnActor<ADominoTileActor>();
			NewTile->SetPips(PS->PrivateHand[i].Left, PS->PrivateHand[i].Right);
			NewTile->SetAsHandTile();
			NewTile->HandIndex = i;
			LocalHandVisuals.Add(NewTile);
		}
		UpdateLocalHandPresentation();
	}

	int32 SelectedIndex = INDEX_NONE;
	if (PrototypeHUDWidget)
	{
		SelectedIndex = PrototypeHUDWidget->GetSelectedHandIndex();
	}

	for (int32 i = 0; i < LocalHandVisuals.Num(); ++i)
	{
		if (LocalHandVisuals[i])
		{
			// A new hand or correction can keep the same count. Refresh identity,
			// not only actor count, before displaying selection on a pooled tile.
			if (PS->PrivateHand.IsValidIndex(i))
			{
				const FDominoTile& Current = LocalHandVisuals[i]->GetDisplayedTile();
				const FDominoTile& Expected = PS->PrivateHand[i];
				if (Current.Left != Expected.Left || Current.Right != Expected.Right)
					LocalHandVisuals[i]->SetPips(Expected.Left, Expected.Right);
			}
			LocalHandVisuals[i]->SetSelected(i == SelectedIndex);
		}
	}
	// Reapply the active view's absolute anchor transforms after any selection
	// transition so the raised hand tile cannot accumulate positional drift.
	UpdateLocalHandPresentation();
}

void ADominoPlayerController::UpdateLocalHandPresentation()
{
	if (!ViewRig)
	{
		return;
	}

	for (int32 Index = 0; Index < LocalHandVisuals.Num(); ++Index)
	{
		ADominoTileActor* Tile = LocalHandVisuals[Index];
		if (!IsValid(Tile)) continue;
		const int32 PresentationSlot = PrototypeHUDWidget ? PrototypeHUDWidget->GetPresentationSlotForHandIndex(Index) : INDEX_NONE;
		Tile->SetActorTransform(ViewRig->GetHandTileTransform(
			ViewMode,
			PresentationSlot != INDEX_NONE ? PresentationSlot : Index,
			LocalHandVisuals.Num(),
			Tile->bIsSelected));
		Tile->SetActorHiddenInGame(IsGameplayPresentationBusy());
	}
}

void ADominoPlayerController::UpdateCharacterPresentation()
{
	if (!ViewRig) return;

	const FDominoPresentationPlayer* PS = GetPresentationPlayer();
	const FDominoPresentationState* GS = GetWorld() ? GetPresentationState() : nullptr;

	if (!PS || !PS->HasValidSeat() || !GS)
	{
		UpdateTablePropPresentation(INDEX_NONE, nullptr);
		// Clean up if no longer seated or missing state
		for (auto& KVP : OpponentCharacters)
		{
			if (KVP.Value) KVP.Value->Destroy();
		}
		OpponentCharacters.Empty();
		return;
	}

	const int32 LocalSeat = PS->SeatIndex;
	const bool bV2Presentation = GetWorld()->GetMapName().Contains(TEXT("V2"));
	const bool bHiddenMode = !bV2Presentation && ViewMode == EDominoViewMode::ClassicTable;

	// The V2 board is a fixed local presentation. Reassign character roles
	// relative to the authoritative seat without rotating the rectangular
	// table or camera into a narrow side-on view.
	const FQuat SeatRotation = FRotator(0.f, bV2Presentation ? 0.f : LocalSeat * -90.f, 0.f).Quaternion();
	ViewRig->SetActorRotation(CafeEnvironmentV2
		? CafeEnvironmentV2->GetActorQuat() * SeatRotation : SeatRotation);
	if (bV2Presentation)
	{
		ViewRig->LocalSeatAnchor->SetRelativeLocation(FVector(-DominoTablePresentation::SeatX, 0.f, 45.f));
		ViewRig->AcrossOpponentAnchor->SetRelativeLocation(FVector(DominoTablePresentation::SeatX, 0.f, 45.f));
		ViewRig->LeftOpponentAnchor->SetRelativeLocation(FVector(0.f, -DominoTablePresentation::SeatY, 45.f));
		ViewRig->RightOpponentAnchor->SetRelativeLocation(FVector(0.f, DominoTablePresentation::SeatY, 45.f));
	}


	for (int32 i = 0; i < 4; ++i)
	{
		if (i == LocalSeat) continue;

		EDominoCharacterRole VisualRole = GetRelativeCharacterRole(LocalSeat, i, bV2Presentation);
		if (VisualRole == EDominoCharacterRole::Invalid) continue;

		ADominoCharacterPresentation* CharAct = OpponentCharacters.FindRef(i);
		if (!CharAct)
		{
			CharAct = GetWorld()->SpawnActor<ADominoCharacterPresentation>();
			OpponentCharacters.Add(i, CharAct);
		}

		if (CharAct)
		{
			CharAct->SetPresentationRole(VisualRole, i);
			if (bV2Presentation && CafeEnvironmentV2 && !CharAct->HasSeatChair())
			{
				// Physical chair slots: local, across, left, right.
				TArray<UStaticMeshComponent*> Chairs;
				CafeEnvironmentV2->GetPremiumChairVisuals(Chairs);
				const int32 ChairSlot = VisualRole == EDominoCharacterRole::Across ? 1
					: VisualRole == EDominoCharacterRole::Left ? 2 : VisualRole == EDominoCharacterRole::Right ? 3 : INDEX_NONE;
				if (Chairs.Num() == 4 && Chairs.IsValidIndex(ChairSlot)) CharAct->SetSeatChair(Chairs[ChairSlot]);
			}
			if (bV2Presentation && TablePropPresenter)
			{
				// The drink at this seat (the sitter's right) is the glass the tea-sip gesture lifts.
				const EDominoTableSeat PropSeat = VisualRole == EDominoCharacterRole::Left ? EDominoTableSeat::Left
					: VisualRole == EDominoCharacterRole::Across ? EDominoTableSeat::Across : EDominoTableSeat::Right;
				CharAct->SetSeatDrink(TablePropPresenter->GetSlotComponent(PropSeat, EDominoTablePropSlot::Drink));
			}

			const bool bIsBot = GS->PublicSeatBotControlled.IsValidIndex(i) && GS->PublicSeatBotControlled[i];
			const bool bActiveTurn = (GS->CurrentPlayerIndex == i);
			CharAct->UpdateState(bIsBot, bActiveTurn);
			if (GS->PublicSeatHandCounts.IsValidIndex(i)) CharAct->SetPublicHandCount(GS->PublicSeatHandCounts[i]);

			CharAct->SetPresentationHidden(bHiddenMode || (bV2Presentation && bInMainMenu));
			if (bV2Presentation) CharAct->SetTableViewPresentation(ViewMode == EDominoViewMode::ClassicTable
				&& !(ShufflePresentation && ShufflePresentation->GetStage() == EDominoShuffleStage::Mixing && ShufflePresentation->GetShuffleSeat() == i));
			if (IsGameplayPresentationBusy()) CharAct->SetPublicHandCount(0);

			// Map to correct anchor
			USceneComponent* Anchor = nullptr;
			switch (VisualRole)
			{
			case EDominoCharacterRole::Left: Anchor = ViewRig->LeftOpponentAnchor; break;
			case EDominoCharacterRole::Across: Anchor = ViewRig->AcrossOpponentAnchor; break;
			case EDominoCharacterRole::Right: Anchor = ViewRig->RightOpponentAnchor; break;
			default: break;
			}

			if (Anchor)
			{
				CharAct->SetActorTransform(Anchor->GetComponentTransform());
				// Face the board center (0,0,0 relative to presentation root, which is BoardFocusAnchor)
				if (ViewRig->BoardFocusAnchor)
				{
					FVector Dir = ViewRig->BoardFocusAnchor->GetComponentLocation() - CharAct->GetActorLocation();
					Dir.Z = 0;
					CharAct->SetActorRotation(Dir.Rotation());
				}
			}
		}
	}

	UpdateTablePropPresentation(LocalSeat, GS);
	DispatchCharacterPresentationEvents(*GS);
}

void ADominoPlayerController::UpdateTablePropPresentation(int32 LocalSeat, const FDominoPresentationState* GS)
{
	FDominoPresentationState SocialView;
	if (GS) { SocialView = *GS; SocialView.ApplySocial(GetGameInstance()); GS = &SocialView; }
	if (!TablePropPresenter || !CafeEnvironmentV2) return;
	// Seat props replace the environment's two built-in tea glasses during play;
	// the main-menu table keeps them.
	const bool bShow = GS && LocalSeat != INDEX_NONE && !bInMainMenu;
	TablePropPresenter->SetPresentationHidden(!bShow);
	FDominoTablePropLoadout LocalLoadout;
	if (const UGameInstance* GameInstance = GetGameInstance())
		if (const UDominonlineInventorySubsystem* Inventory = GameInstance->GetSubsystem<UDominonlineInventorySubsystem>())
			LocalLoadout = DominoTableProps::FromInventory(Inventory->GetSnapshot(), /*bOwnSeasonArt*/ true);
	TArray<UStaticMeshComponent*> EnvironmentMeshes;
	CafeEnvironmentV2->GetComponents(EnvironmentMeshes);
	for (UStaticMeshComponent* Mesh : EnvironmentMeshes)
	{
		const FString Name = Mesh->GetName();
		if (Name == TEXT("HeroTea_Armudu") || Name == TEXT("LocalTea_Armudu")) Mesh->SetHiddenInGame(bShow);
		// The house sugar dish shares the local snack spot.
		else if (Name == TEXT("LocalSugarDish")) Mesh->SetHiddenInGame(bShow && !LocalLoadout.Snack.IsEmpty());
	}
	if (!bShow) return;
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		const EDominoTableSeat Relative = DominoTableProps::RelativeSeat(LocalSeat, Seat);
		if (Relative == EDominoTableSeat::Count) continue;
		const bool bBot = GS->PublicSeatBotControlled.IsValidIndex(Seat) && GS->PublicSeatBotControlled[Seat];
		// Remote humans show the house tea until their loadout is shared over the network.
		FDominoTablePropLoadout Loadout = Seat == LocalSeat ? LocalLoadout
			: bBot ? DominoTableProps::ForBot(Seat, TablePropBotSeed) : GS->PublicSeatTableProps[Seat];
		if (!GS->GiftedDrinkKey[Seat].IsEmpty()) Loadout.Drink = GS->GiftedDrinkKey[Seat];
		TablePropPresenter->ApplySeat(Relative, Loadout);
	}
}

void ADominoPlayerController::DispatchCharacterPresentationEvents(const FDominoPresentationState& GameState)
{
	if (IsGameplayPresentationBusy()) { bHasCharacterEventSnapshot = false; return; }
	const int32 CurrentSeat = GameState.CurrentPlayerIndex;
	const int32 PlayedCount = GameState.PlayedTileCount;
	if (bHasCharacterEventSnapshot)
	{
		if (PlayedCount > LastCharacterPlayedTileCount)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(LastCharacterActiveSeat))
			{
				FTransform Placement;
				int32 LeftPip, RightPip, Sequence;
				// Animate only one observed confirmed move, not a replication catch-up
				// batch where the identity of the last player is ambiguous.
				if (PlayedCount == LastCharacterPlayedTileCount + 1 && BoardVisualizer &&
					BoardVisualizer->GetLatestTilePresentation(GameState.PublicPlayedTiles, Placement, LeftPip, RightPip, Sequence) &&
					Presentation->TriggerConfirmedTilePlay(LeftPip, RightPip, Placement))
				{
					BoardVisualizer->DeferTileReveal(Sequence, DominoPresentationTiming::TileLanding);
				}
				else Presentation->TriggerPlayReaction();
			}
		}
		else if (PlayedCount == LastCharacterPlayedTileCount && CurrentSeat != LastCharacterActiveSeat && LastCharacterActiveSeat != INDEX_NONE)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(LastCharacterActiveSeat))
			{
				Presentation->TriggerPassReaction();
			}
		}
		if (CurrentSeat != LastCharacterActiveSeat)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(CurrentSeat))
			{
				Presentation->TriggerTurnAwareness();
			}
		}
	}
	else if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(CurrentSeat))
	{
		Presentation->TriggerTurnAwareness();
	}

	// A hand can score and immediately redeal without retaining WinningTeamIndex.
	// Observe only the replicated score delta; never inspect server/private hands.
	int32 ResultTeam = GameState.WinningTeamIndex;
	bool bScoredHand = false;
	if (CafeEnvironmentV2 && bHasCharacterEventSnapshot && PlayedCount < LastCharacterPlayedTileCount)
	{
		const bool bAScored = GameState.TeamASetScore > LastCharacterTeamAScore;
		const bool bBScored = GameState.TeamBSetScore > LastCharacterTeamBScore;
		if (bAScored != bBScored)
		{
			ResultTeam = bAScored ? 0 : 1;
			bScoredHand = true;
		}
	}
	if (ResultTeam != INDEX_NONE && (bScoredHand || !bCharacterResultHandled))
	{
		for (const TPair<int32, TObjectPtr<ADominoCharacterPresentation>>& Pair : OpponentCharacters)
		{
			const int32 Team = GameState.PublicSeatTeamIndices.IsValidIndex(Pair.Key)
				? GameState.PublicSeatTeamIndices[Pair.Key] : Pair.Key % 2;
			if (Pair.Value) Pair.Value->TriggerResultReaction(Team == ResultTeam,
				GameState.LastHandResult.Summary.Reason == EDominoHandEndReason::BlockedWin);
		}
		bCharacterResultHandled = true;
	}
	if (GameState.WinningTeamIndex == INDEX_NONE) bCharacterResultHandled = false;

	bHasCharacterEventSnapshot = true;
	LastCharacterActiveSeat = CurrentSeat;
	LastCharacterPlayedTileCount = PlayedCount;
	LastCharacterTeamAScore = GameState.TeamASetScore;
	LastCharacterTeamBScore = GameState.TeamBSetScore;
}

void ADominoPlayerController::ServerRequestPlayTile_Implementation(
	int32 HandTileIndex,
	int32 BoardSide)
{
	if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();M&&M->UsesUdpReconnect())
	{ClientReceiveDominoActionFeedback(TEXT("RECONNECT_FENCED_ACTION_REQUIRED"),false);return;}
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryPlayTileForController(this, HandTileIndex, BoardSide),
			TEXT("Move accepted"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestPass_Implementation()
{
	if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();M&&M->UsesUdpReconnect())
	{ClientReceiveDominoActionFeedback(TEXT("RECONNECT_FENCED_ACTION_REQUIRED"),false);return;}
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryPassForController(this),
			TEXT("Pass accepted"),
			true);
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestPassForTurn_Implementation(int32 ExpectedSeat, int32 ExpectedPlayedCount, float ExpectedDeadline)
{
	if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();M&&M->UsesUdpReconnect())
	{ClientReceiveDominoActionFeedback(TEXT("RECONNECT_FENCED_ACTION_REQUIRED"),false);return;}
	auto* Mode=GetWorld()->GetAuthGameMode<ADominoGameMode>();
	const auto* State=GetWorld()->GetGameState<ADominoGameState>();
	if (!Mode || !State || !IsPassTurnSnapshotCurrent(ExpectedSeat,ExpectedPlayedCount,ExpectedDeadline))
	{ ClientReceiveDominoActionFeedback(TEXT("The turn has changed. Try again on your turn."),false); return; }
	const auto Result=Mode->TryPassForController(this);
	SendGameFlowFeedback(Result,TEXT("Pass accepted"),true);
}

bool ADominoPlayerController::IsPassTurnSnapshotCurrent(int32 Seat,int32 Played,float Deadline) const
{
	const auto* State=GetWorld()?GetWorld()->GetGameState<ADominoGameState>():nullptr;
	return State && State->bHandActive && FMath::IsFinite(Deadline) && Seat==State->CurrentPlayerIndex
		&& Played==State->PlayedTileCount && Deadline==State->ServerTimerEndTime;
}

void ADominoPlayerController::ServerRequestLobbySeat_Implementation(int32 SeatIndex)
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("select_seat"));A->SetNumberField(TEXT("seat"),SeatIndex);SubmitCloudAction(A);return;}
	auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>();
	const bool bAccepted = Mode && Mode->RequestLobbySeat(this, SeatIndex);
	ClientReceiveDominoActionFeedback(bAccepted ? TEXT("Seat updated") : TEXT("Seat unavailable. Choose an empty seat before the match starts."), bAccepted);
}
void ADominoPlayerController::ServerSetLobbyReady_Implementation(bool bReady)
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("set_ready"));A->SetBoolField(TEXT("ready"),bReady);SubmitCloudAction(A);return;}
	auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>();
	const bool bAccepted = Mode && Mode->SetLobbyReady(this, bReady);
	ClientReceiveDominoActionFeedback(bAccepted ? TEXT("Ready status updated") : TEXT("Choose a seat first"), bAccepted);
}
void ADominoPlayerController::ServerSetLobbyDisplayName_Implementation(const FString& DisplayName)
{
	auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>();
	if (!Mode || !Mode->UsesSeatSelectionLobby() || Mode->GetGameplayPhase() != EDominoGameplayPhase::WaitingForPlayers) return;
	FString Name = DisplayName.TrimStartAndEnd().Left(32).Replace(TEXT("\n"), TEXT(" ")).Replace(TEXT("\r"), TEXT(" "));
	if (Name.IsEmpty()) return;
	if (auto* State = GetPlayerState<ADominoPlayerState>()) { State->SetPlayerName(Name); State->ForceNetUpdate(); }
}

void ADominoPlayerController::ServerSubmitExtensionVote_Implementation(int32 Vote)
{
	if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();M&&M->UsesUdpReconnect())
	{ClientReceiveDominoActionFeedback(TEXT("RECONNECT_FENCED_ACTION_REQUIRED"),false);return;}
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->SubmitExtensionVoteForController(
				this,
				static_cast<EDominoExtensionVote>(Vote)),
			TEXT("Vote submitted"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestStartMatch_Implementation(
	int32 InitialMatchTarget)
{
	if (!IsLocalController())
	{
		ClientReceiveDominoActionFeedback(TEXT("Only the host can start the match"), false);
		return;
	}

	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryStartMatchForController(this,
				InitialMatchTarget,
				FRandomStream([&]() { int32 Seed=FMath::Rand();
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
                    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Network")))FParse::Value(FCommandLine::Get(),TEXT("DominoFixtureSeed="),Seed);
#endif
                    return Seed; }())),
			TEXT("Match started"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestStartVsComputer_Implementation(
	int32 InitialMatchTarget, int32 ComputerLevel, bool bBlitz)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		// Set before the start so the first turn timer is already short.
		DominoMode->SetBlitzTurns(bBlitz);
		const FDominoGameFlowResult Result = DominoMode->TryStartVsComputerFromLobby(
			this,
			InitialMatchTarget,
			FRandomStream(FMath::Rand()));
		if (Result.IsSuccess()) DominoMode->SetOfflineBotLevel(ComputerLevel);
		SendGameFlowFeedback(Result, TEXT("Starting match against computers"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ClientReceiveDominoActionFeedback_Implementation(
	const FString& Message,
	bool bSuccess)
{
	LatestActionFeedback = Message;
	bUdpActionPending = false;
	bLatestActionSuccessful = bSuccess;
	++ActionFeedbackRevision;
	if(!bSuccess)
		if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr;
			Brand && Brand->GetDestination()==EDominoBrandDestination::Gameplay)
			if(const auto* State=GetWorld()?GetWorld()->GetGameState<ADominoGameState>():nullptr; !State || !State->bHandActive)Brand->Cancel();
	if (PrototypeHUDWidget)
	{
		PrototypeHUDWidget->SetFeedbackText(LatestActionFeedback, bSuccess);
	}
}

void ADominoPlayerController::RequestPlayTileFromHUD(
	int32 HandTileIndex,
	int32 BoardSide)
{
	if(IsCloudOnline())
    {
        auto* T=GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();const auto& V=T->GetRemoteMatchView();
        if(!V.PrivateHand.IsValidIndex(HandTileIndex))return;
        auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("play_tile"));A->SetNumberField(TEXT("tileId"),V.PrivateHand[HandTileIndex]);
        A->SetStringField(TEXT("side"),BoardSide==0?TEXT("left"):TEXT("right"));SubmitCloudAction(A);return;
    }
    LastHUDHandTileIndex = HandTileIndex;
	LastHUDBoardSide = BoardSide;
	++HUDRequestRevision;
	if(!SubmitOwnedAction(0,HandTileIndex,BoardSide))ServerRequestPlayTile(HandTileIndex, BoardSide);
}

void ADominoPlayerController::RequestPassFromHUD()
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("pass_turn"));SubmitCloudAction(A);return;}
	if(SubmitOwnedAction(1))return;
	LastHUDHandTileIndex = INDEX_NONE;
	LastHUDBoardSide = INDEX_NONE;
	++HUDRequestRevision;
	const auto* State=GetWorld()?GetWorld()->GetGameState<ADominoGameState>():nullptr;
	if (State) ServerRequestPassForTurn(State->CurrentPlayerIndex,State->PlayedTileCount,State->ServerTimerEndTime);
}

void ADominoPlayerController::RequestContinueHandFromHUD(int32 ResultSerial)
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("start_next_round"));SubmitCloudAction(A);return;}
	if(!SubmitOwnedAction(2,ResultSerial))ServerContinueHand(ResultSerial);
}

void ADominoPlayerController::ServerContinueHand_Implementation(int32 ResultSerial)
{
	if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();M&&M->UsesUdpReconnect())
	{ClientReceiveDominoActionFeedback(TEXT("RECONNECT_FENCED_ACTION_REQUIRED"),false);return;}
	if (auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>())
		SendGameFlowFeedback(Mode->TryContinueHandForController(this, ResultSerial), TEXT("Hand review confirmed"));
}

void ADominoPlayerController::RequestExtensionVoteFromHUD(int32 Vote)
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("vote_extension"));A->SetBoolField(TEXT("vote"),Vote==0);SubmitCloudAction(A);return;}
	LastHUDVote = Vote;
	++HUDRequestRevision;
	if(!SubmitOwnedAction(3,Vote))ServerSubmitExtensionVote(Vote);
}

void ADominoPlayerController::RequestStartMatchFromHUD(int32 InitialMatchTarget)
{
	if(IsCloudOnline()){auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("start_match"));A->SetNumberField(TEXT("target"),InitialMatchTarget);SubmitCloudAction(A);return;}
	if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)Brand->Begin(EDominoBrandDestination::Gameplay);
	++HUDRequestRevision;
	ServerRequestStartMatch(InitialMatchTarget);
}

void ADominoPlayerController::RequestLeaveCloudLobbyFromHUD()
{
	auto* Transport=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
	FString Error;
	// The room is already gone (host left, room expired, session replaced): there is
	// nothing to leave on the server, so go straight back to the menu.
	if(Transport&&Transport->GetTransportState()==EDominoTransportState::ConnectionFailed&&!Transport->CanRetryOnlineConnection())
	{
		ReturnToMainMenu();
		return;
	}
	if(!IsCloudOnline()||!Transport||!Transport->RequestOnlineLobbyLeave(Error))
	{
		ClientReceiveDominoActionFeedback(TEXT("Could not leave online room. Try again."),false);
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Leaving online room…"),true);
}

void ADominoPlayerController::RequestStartVsComputerFromHUD(int32 InitialMatchTarget)
{
	++HUDRequestRevision;
	ActiveComputerLevel = DominoComputerLevels::LoadSelected(GGameUserSettingsIni);
	bComputerResultRecorded = false;
	UnlockedByComputerResult = INDEX_NONE;
	bActiveBlitz = DominoMatchOptions::LoadBlitz(GGameUserSettingsIni);
	ServerRequestStartVsComputer(InitialMatchTarget, ActiveComputerLevel, bActiveBlitz);
	if (IsLocalController() && GetNetMode() == NM_Standalone && GetGameInstance())
	{
		DominoTelemetry::Log(TEXT("match_start:computer"));
		DominoTelemetry::LogMatchStart(TEXT("computer"));
		if (auto* Rewards = GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>())
			Rewards->BeginOfflineMatch(ActiveComputerLevel);
	}
	if (PrototypeHUDWidget)
		PrototypeHUDWidget->SetFeedbackText(DominoText::Format(TEXT("%s: today you play %s."), DominoText::String(DominoComputerLevels::Venue(ActiveComputerLevel)),
			DominoText::String(DominoComputerLevels::Opponents(ActiveComputerLevel))), true);
}

bool ADominoPlayerController::StartVariantFromMainMenu(EDominoVariant Mode)
{
	if (!IsLocalController() || GetNetMode() != NM_Standalone || !IsShowingMainMenu() || IsCloudOnline()
		|| !BoardVisualizer) return false;
	VariantWidget = CreateWidget<UDominoVariantWidget>(this, UDominoVariantWidget::StaticClass());
	if (!VariantWidget) return false;
	VariantWidget->AddToViewport(100);
	if (!VariantWidget->IsInViewport())
	{
		VariantWidget = nullptr;
		return false;
	}

	MainMenuWidget->SuspendForExternalSheet();
	if (ViewRig) ViewRig->SetFrontEndComposition(false);
	if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(false);
	RequestPresentationOrientation(false);
	ResetCameraOrbit();
	VariantWidget->BeginMatch(Mode, FMath::Rand());
	// Game and UI, like a normal match, so table touches reach the camera controls.
	FInputModeGameAndUI ModeInput;
	ModeInput.SetHideCursorDuringCapture(false);
	ModeInput.SetWidgetToFocus(VariantWidget->TakeWidget());
	SetInputMode(ModeInput);
	return true;
}

void ADominoPlayerController::CloseVariant()
{
	if (!VariantWidget) return;
	VariantWidget->StopMatch();
	VariantWidget->RemoveFromParent();
	VariantWidget = nullptr;
	ResetCameraOrbit();
	if (BoardVisualizer) BoardVisualizer->SetPresentationHistory(nullptr, false);
	if (ViewRig) ViewRig->SetFrontEndComposition(true);
	if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(true);
	RequestPresentationOrientation(true);
	if (MainMenuWidget)
	{
		MainMenuWidget->ResumeFromExternalSheet();
		FInputModeUIOnly ModeInput;
		ModeInput.SetWidgetToFocus(MainMenuWidget->TakeWidget());
		SetInputMode(ModeInput);
	}
}

void ADominoPlayerController::StartVsComputerFromMainMenu()
{
	if (!bInMainMenu || VariantWidget)
	{
		return;
	}

	if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)Brand->Begin(EDominoBrandDestination::Gameplay);
	bInMainMenu = false;
	RequestPresentationOrientation(false);
	if (ViewRig) ViewRig->SetFrontEndComposition(false);
	CaptureGyroscopeNeutral();
	if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(false);
	if (MainMenuWidget)
	{
		MainMenuWidget->RemoveFromParent();
		MainMenuWidget = nullptr;
	}
	if (PrototypeHUDWidget)
	{
		PrototypeHUDWidget->SetVisibility(ESlateVisibility::Visible);
	}
	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	if (CafeEnvironmentV2)
	{
		ShufflePresentation = GetWorld()->SpawnActor<ADominoShufflePresentation>();
		ShufflePresentation->SetOwner(this);
		AddTickPrerequisiteActor(ShufflePresentation);
		ShufflePresentation->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
		if (BoardVisualizer) BoardVisualizer->AddTickPrerequisiteActor(this);
		const auto* PS = GetPlayerState<ADominoPlayerState>();
		bPendingVsComputerAfterShuffle = true;
		ShufflePresentation->StartInitial(PS ? (PS->SeatIndex + 2) % 4 : 2);
	}
	else RequestStartVsComputerFromHUD(DominoMatchOptions::LoadSetTarget(GGameUserSettingsIni));
}

bool ADominoPlayerController::PreparePlayerHostedRoomFromMainMenu(FString& OutHostAddress, FString& OutError)
{
	OutHostAddress.Empty();
	OutError.Empty();
	if (!IsLocalController() || !bInMainMenu || GetNetMode() != NM_Standalone)
	{
		OutError = TEXT("Host otağı yalnız əsas menyudan açıla bilər.");
		return false;
	}
	auto* Accounts = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (!Accounts || (!Accounts->IsReady() && !Accounts->HasGuestFriendSession()))
	{
		OutError = TEXT("Əvvəlcə oyunçu hesabına daxil olun.");
		return false;
	}
	ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!Sockets)
	{
		OutError = TEXT("Şəbəkə adapteri tapılmadı.");
		return false;
	}
	bool bCanBindAllInterfaces = false;
	FString HostAddress = Sockets->GetLocalHostAddr(*GLog, bCanBindAllInterfaces)->ToString(false);
	// Room invitations currently use IPv4 or a hostname. Android adapters can
	// list IPv6 first, so select a usable IPv4 address before creating the code.
	if (HostAddress.Contains(TEXT(":")) || HostAddress.StartsWith(TEXT("127.")) || HostAddress == TEXT("0.0.0.0"))
	{
		TArray<TSharedPtr<FInternetAddr>> AdapterAddresses;
		if (Sockets->GetLocalAdapterAddresses(AdapterAddresses))
		{
			for (const auto& Adapter : AdapterAddresses)
			{
				if (!Adapter.IsValid()) continue;
				const FString Address = Adapter->ToString(false);
				if (!Address.Contains(TEXT(":")) && !Address.StartsWith(TEXT("127.")) && Address != TEXT("0.0.0.0"))
				{
					HostAddress = Address;
					break;
				}
			}
		}
	}
	if (HostAddress.IsEmpty() || HostAddress.Contains(TEXT(":")) || HostAddress.StartsWith(TEXT("127.")) || HostAddress == TEXT("0.0.0.0"))
	{
		OutError = TEXT("Host otağı üçün IPv4 ünvanı tapılmadı. Wi-Fi şəbəkəsinə qoşulun.");
		return false;
	}
	auto* SecureGameInstance = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
	if (!SecureGameInstance || !SecureGameInstance->CreatePlayerHostedRoom(HostAddress, 7777))
	{
		OutError = TEXT("Şifrəli test otağını yaratmaq mümkün olmadı.");
		return false;
	}
	OutHostAddress = HostAddress;
	return true;
}

bool ADominoPlayerController::StartPreparedPlayerHostedRoom(FString& OutError)
{
	OutError.Empty();
	auto* SecureGameInstance = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
	if (!IsLocalController() || !bInMainMenu || GetNetMode() != NM_Standalone || !SecureGameInstance
		|| !SecureGameInstance->IsHostingPlayerRoom() || SecureGameInstance->GetPlayerHostedRoomCode().Len() != 6)
	{
		OutError = TEXT("Otaq hazır deyil. Əsas menyudan yenidən açın.");
		return false;
	}
	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(this, true);
	if (CurrentMap.IsEmpty())
	{
		SecureGameInstance->ClearPlayerHostedRoom();
		OutError = TEXT("Cari oyun xəritəsi tapılmadı.");
		return false;
	}
	if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)Brand->Begin(EDominoBrandDestination::Lobby,true);
	UGameplayStatics::OpenLevel(this, FName(*CurrentMap), true, TEXT("listen?Port=7777?MaxPlayers=4"));
	return true;
}

void ADominoPlayerController::PreClientTravel(const FString& PendingURL,ETravelType TravelType,bool bIsSeamlessTravel)
{
	if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)
		Brand->Begin(Brand->IsActive()?Brand->GetDestination():EDominoBrandDestination::Automatic,true);
	Super::PreClientTravel(PendingURL,TravelType,bIsSeamlessTravel);
}

void ADominoPlayerController::EnterPlayerHostedLobby()
{
	if(IsCloudOnline()&&CafeEnvironmentV2&&!ShufflePresentation)
	{
		ShufflePresentation=GetWorld()->SpawnActor<ADominoShufflePresentation>();ShufflePresentation->SetOwner(this);
		AddTickPrerequisiteActor(ShufflePresentation);ShufflePresentation->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
	}
	bInMainMenu = false;
	RequestPresentationOrientation(false);
	if (ViewRig) ViewRig->SetFrontEndComposition(false);
	CaptureGyroscopeNeutral();
	if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(false);
	if (MainMenuWidget)
	{
		MainMenuWidget->RemoveFromParent();
		MainMenuWidget = nullptr;
	}
	if (PrototypeHUDWidget) PrototypeHUDWidget->SetVisibility(ESlateVisibility::Visible);
	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

void ADominoPlayerController::SetGameplayOrientation(EDominoGameplayOrientation /*NewOrientation*/, bool /*bPersistPreference*/)
{
	GameplayOrientation = EDominoGameplayOrientation::Landscape;
	if (!bInMainMenu) RequestPresentationOrientation(false);
}

void ADominoPlayerController::RequestPresentationOrientation(bool /*bFrontEnd*/)
{
#if PLATFORM_ANDROID
	UBlueprintPlatformLibrary::SetAllowedDeviceOrientation(EScreenOrientation::LandscapeSensor);
#endif
}

void ADominoPlayerController::ApplyPresentationViewport(FIntPoint Viewport)
{
	if (Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == PresentationViewport) return;
	const bool bOrientationChanged = DominoMobilePresentation::IsPortrait(PresentationViewport) !=
		DominoMobilePresentation::IsPortrait(Viewport);
	PresentationViewport = Viewport;
	if (ViewRig) ViewRig->SetPresentationViewport(Viewport);
	if (bOrientationChanged) HandleApplicationEnteredForeground();
}

bool ADominoPlayerController::IsGameplayPresentationBusy() const
{ return ShufflePresentation && ShufflePresentation->IsPresenting(); }

ADominoCharacterPresentation* ADominoPlayerController::GetCharacterForShuffle(int32 Seat)
{
	if (ADominoCharacterPresentation* Existing = OpponentCharacters.FindRef(Seat)) return Existing;
	const auto* PS = GetPresentationPlayer();
	if (!ViewRig || !PS || Seat != PS->SeatIndex) return nullptr;
	if (!LocalShuffleBody)
	{
		LocalShuffleBody = GetWorld()->SpawnActor<ADominoCharacterPresentation>();
		LocalShuffleBody->SetPresentationRole(EDominoCharacterRole::Left, Seat);
		LocalShuffleBody->SetOwnerShuffleArmsOnly();
		// The local camera sees the owner's arms, without a second head blocking
		// the mixing pool. Opponent meshes retain all of their head bones.
		if (auto* Mesh = LocalShuffleBody->FindComponentByClass<USkeletalMeshComponent>())
		{
			Mesh->HideBoneByName(TEXT("CC_Base_Head"), EPhysBodyOp::PBO_None);
			// The raised board camera can start with the resting arms below frame.
			// They must advance into view even before their first rendered frame.
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
	}
	LocalShuffleBody->SetActorTransform(ViewRig->LocalSeatAnchor->GetComponentTransform());
	LocalShuffleBody->SetActorRotation(ViewRig->GetActorRotation());
	LocalShuffleBody->SetPresentationHidden(false);
	LocalShuffleBody->SetTableViewPresentation(false);
	LocalShuffleBody->SetPublicHandCount(0);
	return LocalShuffleBody;
}

UDominoPrototypeHUDWidget* ADominoPlayerController::GetPrototypeHUDWidget() const
{
	return PrototypeHUDWidget;
}

bool ADominoPlayerController::IsInitialShuffleReady() const
{
	return bPendingVsComputerAfterShuffle && ShufflePresentation &&
		ShufflePresentation->GetStage()==EDominoShuffleStage::Mixing && ShufflePresentation->GetPoolCount()>0;
}

void ADominoPlayerController::ReturnToMainMenu()
{
	const auto* LocalRuntime=Cast<UDominonlineSecureGameInstance>(GetGameInstance());
	if (IsLocalController() && GetGameInstance() && (GetNetMode()==NM_Standalone || GetNetMode()==NM_Client ||
		(LocalRuntime && LocalRuntime->IsPlayerHostedRoom())))
	{
		if (auto* Transport=GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()) Transport->DisconnectTransport();
		if (auto* Routing=GetGameInstance()->GetSubsystem<UDominonlineMatchRoutingSubsystem>()) Routing->ClearLocalRouting();
	}
	if (IsLocalController() && GetNetMode() != NM_DedicatedServer)
	{
		if (auto* SecureGameInstance = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
			SecureGameInstance && SecureGameInstance->IsPlayerHostedRoom())
		{
			if (auto* FriendRooms = GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>()) FriendRooms->LeaveRoom();
			SecureGameInstance->ClearPlayerHostedRoom();
			if(auto* Brand=GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>())Brand->Begin(EDominoBrandDestination::MainMenu,true);
			UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
			return;
		}
	}
	// Reload the standalone shell so every match actor and widget is owned by a
	// fresh world. Never use this local route to travel an authoritative server.
	if (IsLocalController() && (GetNetMode() == NM_Standalone || GetNetMode() == NM_Client))
	{
		if (auto* Runtime=Cast<UDominonlineSecureGameInstance>(GetGameInstance())) Runtime->ClearEncryptionMaterial();
		if(auto* Brand=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>():nullptr)Brand->Begin(EDominoBrandDestination::MainMenu,true);
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
	}
}

void ADominoPlayerController::RematchVsComputer()
{
	if (!IsLocalController() || GetNetMode() != NM_Standalone) { ReturnToMainMenu(); return; }
	if (auto* Runtime = Cast<UDominonlineSecureGameInstance>(GetGameInstance())) Runtime->bRematchVsComputerPending = true;
	ReturnToMainMenu();
}

void ADominoPlayerController::PlayComputerLevel(int32 Level)
{
	DominoComputerLevels::Select(Level, GGameUserSettingsIni);
	RematchVsComputer();
}

void ADominoPlayerController::StartHandReplay()
{
	if (ShufflePresentation && ShufflePresentation->GetStage() == EDominoShuffleStage::ResultHold
		&& ShufflePresentation->GetResult().FinalBoard.Num() > 1)
		HandReplayStart = FPlatformTime::Seconds();
}

void ADominoPlayerController::RefreshTableCloth()
{
	if (!CafeEnvironmentV2) return;
	FLinearColor Cloth;
	const bool bTinted = DominoTableCloth::Color(DominoTableCloth::Load(GGameUserSettingsIni), DominoSeasonalEvents::ActiveToday(), Cloth);
	CafeEnvironmentV2->ApplyTableCloth(bTinted ? &Cloth : nullptr);
}

void ADominoPlayerController::RecordFinishedHandStats(const FDominoPresentationState& State)
{
	const int32 Serial = State.LastHandResult.Serial;
	if (Serial == LastStatsHandSerial) return;
	// The first result seen after joining or reconnecting ended before we watched; only later ones count.
	const bool bWatched = LastStatsHandSerial != INDEX_NONE;
	const FDominoPresentationPlayer* Seated = GetPresentationPlayer();
	if (Serial > 0 && (!Seated || !Seated->HasValidSeat())) return;
	LastStatsHandSerial = Serial;
	if (!bWatched || Serial == 0) return;
	const FDominoHandFacts Facts = DominoPlayerStats::ReadHand(State.LastHandResult.Summary, Seated->SeatIndex);
	if (!Facts.bValid) return;
	FDominoPlayerStats Stats = DominoPlayerStats::Load(GGameUserSettingsIni);
	DominoPlayerStats::RecordHand(Stats, Facts);
	if (Facts.bMatchComplete)
	{
		const bool bComputer = ActiveComputerLevel > 0 && GetNetMode() == NM_Standalone;
		DominoPlayerStats::RecordMatch(Stats, Facts.bMatchWon, bComputer ? EDominoStatsMode::Computer : EDominoStatsMode::Online,
			bComputer ? ActiveComputerLevel : 0, bComputer && bActiveBlitz);
	}
	DominoPlayerStats::Save(Stats, GGameUserSettingsIni);
	for (const int32 Badge : DominoAchievements::UnlockReached(Stats, GGameUserSettingsIni))
		if (PrototypeHUDWidget)
			PrototypeHUDWidget->SetFeedbackText(DominoText::Format(TEXT("Achievement unlocked: %s"), DominoText::String(DominoAchievements::Get(Badge).Title)), true);
}

int32 ADominoPlayerController::RecordComputerMatchResult(bool bLocalTeamWon)
{
	if (bComputerResultRecorded || ActiveComputerLevel < 1 || !IsLocalController() || GetNetMode() != NM_Standalone)
		return UnlockedByComputerResult;
	bComputerResultRecorded = true;
	if (bLocalTeamWon) UnlockedByComputerResult = DominoComputerLevels::RecordWin(ActiveComputerLevel, GGameUserSettingsIni);
	DominoTelemetry::Log(FString::Printf(TEXT("match_end:computer:won=%d"), bLocalTeamWon ? 1 : 0));
	DominoTelemetry::LogMatchEnd(TEXT("computer"), bLocalTeamWon);
	if (GetGameInstance())
		if (auto* Rewards = GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>())
			Rewards->FinishOfflineMatch(bLocalTeamWon);
	return UnlockedByComputerResult;
}

const FString& ADominoPlayerController::GetLatestActionFeedback() const
{
	return LatestActionFeedback;
}

int32 ADominoPlayerController::GetActionFeedbackRevision() const
{
	return ActionFeedbackRevision;
}

bool ADominoPlayerController::WasLatestActionSuccessful() const
{
	return bLatestActionSuccessful;
}

int32 ADominoPlayerController::GetHUDRequestRevision() const
{
	return HUDRequestRevision;
}

int32 ADominoPlayerController::GetLastHUDHandTileIndex() const
{
	return LastHUDHandTileIndex;
}

int32 ADominoPlayerController::GetLastHUDBoardSide() const
{
	return LastHUDBoardSide;
}

int32 ADominoPlayerController::GetLastHUDVote() const
{
	return LastHUDVote;
}

void ADominoPlayerController::SendGameFlowFeedback(
	const FDominoGameFlowResult& Result,
	const FString& SuccessMessage,
	bool bPassRequest)
{
	if (Result.IsSuccess())
	{
		ClientReceiveDominoActionFeedback(SuccessMessage, true);
		return;
	}

	FString Message = TEXT("Action rejected");
	switch (Result.Failure)
	{
	case EDominoGameFlowFailure::NotCurrentPlayer:
		Message = TEXT("Not your turn");
		break;
	case EDominoGameFlowFailure::InvalidTileIndex:
		Message = TEXT("Select a valid tile");
		break;
	case EDominoGameFlowFailure::MandatoryStartingDoubleRequired:
		Message = TEXT("Required starting double must be played");
		break;
	case EDominoGameFlowFailure::ImmediateLockMoveForbidden:
	case EDominoGameFlowFailure::InvalidBoardSide:
		Message = TEXT("Illegal move");
		break;
	case EDominoGameFlowFailure::TurnActionFailed:
		Message = bPassRequest || Result.TurnFailure == EDominoTurnActionFailure::LegalMoveAvailable
			? TEXT("Cannot pass: you have a playable tile")
			: TEXT("Illegal move");
		break;
	case EDominoGameFlowFailure::LobbyNotFull:
		Message = TEXT("Four seated players are required");
		break;
	case EDominoGameFlowFailure::InvalidVsComputerLobby:
		Message = TEXT("VS COMPUTER requires exactly one human in the lobby");
		break;
	case EDominoGameFlowFailure::MatchAlreadyStarted:
		Message = TEXT("Match already started");
		break;
	case EDominoGameFlowFailure::ExtensionVoteOperationFailed:
		Message = TEXT("Vote unavailable or already submitted");
		break;
	case EDominoGameFlowFailure::InvalidPhase:
		Message = TEXT("Action unavailable in the current phase");
		break;
	case EDominoGameFlowFailure::InvalidPlayerIndex:
		Message = TEXT("No gameplay seat assigned");
		break;
	default:
		break;
	}
	ClientReceiveDominoActionFeedback(Message, false);
}
