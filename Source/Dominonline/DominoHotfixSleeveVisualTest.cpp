#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoCharacterPresentation.h"
#include "DominoViewRig.h"
#include "DominoPrototypeHUDWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace
{
	struct FSleeveCaptureState
	{
		FAutomationTestBase* Test = nullptr;
		ADominoPlayerController* PC = nullptr;
		ADominoCharacterPresentation* Owner = nullptr;
		USkeletalMeshComponent* Mesh = nullptr;
		TStrongObjectPtr<USkeletalMesh> Original;
		TStrongObjectPtr<USkeletalMesh> Fixed;
		TMap<FName, UMaterialInterface*> Materials;
		TMap<FString, TPair<FVector, FVector>> BeforeHands;
		FString Inventory = TEXT("Variant,Pose,ClipTime,LOD,Width,LeftHand,RightHand\n");
		bool WasPaused = false;
		bool PCTicked = false;
		EDominoViewMode View = EDominoViewMode::ClassicTable;
	};
	struct FSleeveCaptureStep
	{
		bool After;
		FString Pose;
		const TCHAR* Clip;
		float Position;
		int32 LOD;
		int32 Width;
		int32 Height;
		FString Filename() const
		{
			return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AndroidTestBuild/Hotfix/Sleeve/Native"),
				FString::Printf(TEXT("%s_%s_LOD%d_%d.png"), After ? TEXT("After") : TEXT("Before"), *Pose, LOD, Width));
		}
	};
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FPrepareSleeveCapture,
	TSharedPtr<FSleeveCaptureState>, State, FSleeveCaptureStep, Step);
bool FPrepareSleeveCapture::Update()
{
	if (!State->PC)
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		State->PC = World ? Cast<ADominoPlayerController>(UGameplayStatics::GetPlayerController(World, 0)) : nullptr;
		if (!State->Test->TestNotNull(TEXT("Native rendered V2 player controller"), State->PC)) return true;
		const auto* PS = State->PC->GetPlayerState<ADominoPlayerState>();
		if (!State->Test->TestTrue(TEXT("Existing local seat assigned"), PS && PS->SeatIndex >= 0)) return true;
		State->Original.Reset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.SK_Ref_ShuffleArms")));
		State->Fixed.Reset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/AndroidHotfix/Sleeve/SK_AH_OwnerArms.SK_AH_OwnerArms")));
		if (!State->Test->TestTrue(TEXT("Original and derivative available"), State->Original && State->Fixed)) return true;
		State->View = State->PC->GetViewMode();
		State->PC->SetViewMode(EDominoViewMode::ImmersiveSeated);
		State->PC->SetImmersiveLookYaw(0.f);
		if (State->PC->GetViewRig()) State->PC->GetViewRig()->CompleteCameraBlendForTest();
		State->Owner = State->PC->GetCharacterForShuffle(PS->SeatIndex);
		State->Mesh = State->Owner ? State->Owner->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
		if (!State->Test->TestNotNull(TEXT("Real production owner component at native seat anchor"), State->Mesh)) return true;
		for (int32 I = 0; I < State->Mesh->GetNumMaterials(); ++I)
			State->Materials.Add(State->Mesh->GetMaterialSlotNames()[I], State->Mesh->GetMaterial(I));
		State->WasPaused = UGameplayStatics::IsGamePaused(World);
		State->PCTicked = State->PC->IsActorTickEnabled();
		UGameplayStatics::SetGamePaused(World, true);
		// Prevent the normal controller visibility policy hiding local arms when
		// this disposable fixture freezes them outside the Mixing stage.
		State->PC->SetActorTickEnabled(false);
		State->Owner->SetActorTickEnabled(false);
		State->Owner->SetActorHiddenInGame(false);
		State->Mesh->SetVisibility(true);
		State->Mesh->SetComponentTickEnabled(false);
		if (State->PC->GetPrototypeHUDWidget()) State->PC->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Collapsed);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Step.Filename()), true);
	}
	if (!State->Mesh) return true;
	State->PC->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), Step.Width, Step.Height), false);
	State->PC->ApplyPresentationViewport(FIntPoint(Step.Width, Step.Height));
	if (State->PC->GetViewRig()) State->PC->GetViewRig()->CompleteCameraBlendForTest();
	State->Mesh->SetSkeletalMesh(Step.After ? State->Fixed.Get() : State->Original.Get());
	for (const auto& Pair : State->Materials)
		State->Mesh->SetMaterial(State->Mesh->GetMaterialIndex(Pair.Key), Pair.Value);
	State->Mesh->SetForcedLOD(Step.LOD + 1);
	State->Mesh->UpdateLODStatus();
	const FString ClipPath = FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_%s.A_V2_%s"), Step.Clip, Step.Clip);
	State->Mesh->PlayAnimation(LoadObject<UAnimSequence>(nullptr, *ClipPath), false);
	State->Mesh->SetPosition(Step.Position, false);
	State->Mesh->SetPlayRate(0.f);
	State->Mesh->TickAnimation(0.f, false);
	State->Mesh->RefreshBoneTransforms();
	State->Mesh->UpdateComponentToWorld();
	State->PC->SetViewTarget(State->PC->GetViewRig());
	if (State->PC->PlayerCameraManager) State->PC->PlayerCameraManager->UpdateCamera(0.f);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FRequestSleeveCapture,
	TSharedPtr<FSleeveCaptureState>, State, FSleeveCaptureStep, Step);
bool FRequestSleeveCapture::Update()
{
	if (!State->Mesh) return true;
	int32 Width = 0, Height = 0; State->PC->GetViewportSize(Width, Height);
	State->Test->TestEqual(TEXT("Native sleeve render width"), Width, Step.Width);
	State->Test->TestEqual(TEXT("Native sleeve render height"), Height, Step.Height);
	State->Mesh->UpdateLODStatus();
	State->Test->TestEqual(TEXT("Evaluated skeletal LOD matches requested capture LOD"), State->Mesh->GetPredictedLODLevel(), Step.LOD);
	// Evaluate again after the viewport/forced LOD has settled, before reading
	// anchors and rendering. This avoids paused component animation cache reuse.
	State->Mesh->TickAnimation(0.f, false);
	State->Mesh->RefreshBoneTransforms();
	const FVector Left = State->Mesh->GetBoneLocation(TEXT("CC_Base_L_Hand"));
	const FVector Right = State->Mesh->GetBoneLocation(TEXT("CC_Base_R_Hand"));
	const FString Key = FString::Printf(TEXT("%s_%d_%d"), *Step.Pose, Step.LOD, Step.Width);
	if (Step.After)
	{
		const auto* Hands = State->BeforeHands.Find(Key);
		State->Test->TestTrue(TEXT("Corrected sleeves preserve both interaction anchors"), Hands && Hands->Key.Equals(Left, .001f) && Hands->Value.Equals(Right, .001f));
	}
	else State->BeforeHands.Add(Key, TPair<FVector, FVector>(Left, Right));
	State->Inventory += FString::Printf(TEXT("%s,%s,%.3f,%d,%d,\"%s\",\"%s\"\n"),
		Step.After ? TEXT("After") : TEXT("Before"), *Step.Pose, Step.Position, Step.LOD, Step.Width, *Left.ToString(), *Right.ToString());
	// Include the window render surface to obtain the full current dimensions;
	// all game widgets are collapsed for these native owner-arm comparisons.
	FScreenshotRequest::RequestScreenshot(Step.Filename(), true, false);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FVerifySleeveCapture,
	TSharedPtr<FSleeveCaptureState>, State, FSleeveCaptureStep, Step);
bool FVerifySleeveCapture::Update()
{
	State->Test->TestTrue(TEXT("Genuine native Unreal sleeve PNG written"), IFileManager::Get().FileSize(*Step.Filename()) > 0);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FFinishSleeveCapture, TSharedPtr<FSleeveCaptureState>, State);
bool FFinishSleeveCapture::Update()
{
	FFileHelper::SaveStringToFile(State->Inventory, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AndroidTestBuild/Hotfix/Sleeve/Native/NativePoseInventory.csv")));
	if (State->Mesh)
	{
		State->Mesh->SetSkeletalMesh(State->Fixed.Get());
		State->Mesh->SetForcedLOD(0);
		State->Mesh->SetPlayRate(1.f);
		State->Mesh->SetComponentTickEnabled(true);
		State->Owner->SetPresentationHidden(true);
		State->Owner->SetActorTickEnabled(true);
	}
	if (State->PC)
	{
		State->PC->SetActorTickEnabled(State->PCTicked);
		State->PC->SetViewMode(State->View);
		UGameplayStatics::SetGamePaused(State->PC->GetWorld(), State->WasPaused);
		if (State->PC->GetPrototypeHUDWidget()) State->PC->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHotfixSleeveVisualTest, "Dominonline.AndroidHotfix.Visual.Sleeve",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoHotfixSleeveVisualTest::RunTest(const FString&)
{
	// Run after AndroidHotfix.Visual.Runtime in a rendered CafeGameplay_V2
	// process. It supplies the normal local match with an assigned human seat.
	const auto State = MakeShared<FSleeveCaptureState>(); State->Test = this;
	for (bool After : {false, true})
		for (int32 Width : {1280, 854})
			for (const auto& Pose : {TPair<const TCHAR*, float>(TEXT("Neutral"), 0.f), {TEXT("Shuffle"), .9f}, {TEXT("Reach"), .42f}, {TEXT("Placement"), .65f}, {TEXT("Return"), .9f}})
				for (int32 LOD : {0, 1})
				{
					const FSleeveCaptureStep Step{After, Pose.Key,
						FCString::Strcmp(Pose.Key, TEXT("Neutral")) == 0 || FCString::Strcmp(Pose.Key, TEXT("Shuffle")) == 0 ? TEXT("Shuffle") : TEXT("PlayDomino"),
						Pose.Value, LOD, Width, Width == 1280 ? 720 : 480};
					ADD_LATENT_AUTOMATION_COMMAND(FPrepareSleeveCapture(State, Step));
					ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(.5f));
					ADD_LATENT_AUTOMATION_COMMAND(FRequestSleeveCapture(State, Step));
					ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(.4f));
					ADD_LATENT_AUTOMATION_COMMAND(FVerifySleeveCapture(State, Step));
				}
	ADD_LATENT_AUTOMATION_COMMAND(FFinishSleeveCapture(State));
	return true;
}
#endif
