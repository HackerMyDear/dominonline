// Seated "sip tea while waiting" gesture: clips, timer rule, glass attach/restore and cancellation.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoCharacterPresentation.h"
#include "DominoGameState.h"
#include "DominoTablePresentation.h"
#include "DominoTableProps.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

namespace DominoTeaSipTest
{
UAnimSequence* LoadClip(const FString& Folder, const FString& Name)
{
	return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Art/V2/Characters/%s/Animations/%s.%s"), *Folder, *Name, *Name));
}

UWorld* MakeV2World(const TCHAR* Name)
{
	UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Engine/Transient/%s"), Name));
	Package->SetFlags(RF_Transient);
	UWorld* World = NewObject<UWorld>(Package, Name);
	World->WorldType = EWorldType::Game;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	return World;
}

UAnimationAsset* Current(USkeletalMeshComponent* Mesh)
{
	return Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetSingleNodeInstance()->GetCurrentAsset() : nullptr;
}

/** Largest bone translation (cm) / rotation (rad) difference between two clip times. */
void PoseDifference(const UAnimSequence* A, double TimeA, const UAnimSequence* B, double TimeB, float& OutMove, float& OutTurn)
{
	OutMove = OutTurn = 0.f;
	const int32 Bones = A->GetSkeleton()->GetReferenceSkeleton().GetNum();
	for (int32 Bone = 0; Bone < Bones; ++Bone)
	{
		FTransform X, Y;
		A->GetBoneTransform(X, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(TimeA), false);
		B->GetBoneTransform(Y, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(TimeB), false);
		OutMove = FMath::Max(OutMove, float(FVector::Dist(X.GetTranslation(), Y.GetTranslation())));
		OutTurn = FMath::Max(OutTurn, float(X.GetRotation().AngularDistance(Y.GetRotation())));
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTeaSipAssetsTest, "Dominonline.CharacterPresentation.TeaSip.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTeaSipAssetsTest::RunTest(const FString&)
{
	using namespace DominoTeaSipTest;
	for (const TCHAR* Identity : {TEXT("Young"), TEXT("Mature"), TEXT("Elder")})
	{
		UAnimSequence* Tea = LoadClip(TEXT("MainOpponents"), FString::Printf(TEXT("A_V2_TeaSip_%s"), Identity));
		UAnimSequence* Idle = LoadClip(TEXT("MainOpponents"), FString::Printf(TEXT("A_V2_Idle_%s"), Identity));
		if (!TestNotNull(*FString::Printf(TEXT("%s tea sip loads"), Identity), Tea) || !TestNotNull(TEXT("Idle loads"), Idle)) continue;
		TestEqual(TEXT("Tea sip shares the opponent skeleton"), Tea->GetSkeleton(), Idle->GetSkeleton());
		TestTrue(TEXT("Tea sip lasts about 3 s"), FMath::IsNearlyEqual(Tea->GetPlayLength(), 3.2f, .05f));
		TestTrue(TEXT("Tea sip compressed size stays within the mobile budget"), Tea->GetApproxCompressedSize() <= 160 * 1024);
		float Move = 0.f, Turn = 0.f;
		PoseDifference(Tea, 0.0, Idle, 0.0, Move, Turn);
		AddInfo(FString::Printf(TEXT("A_V2_TeaSip_%s ~%d bytes; first frame vs idle frame 0: %.3f cm / %.4f rad"), Identity, Tea->GetApproxCompressedSize(), Move, Turn));
		TestTrue(TEXT("Tea sip starts on the idle's first frame"), Move < .3f && Turn < .02f);
		PoseDifference(Tea, Tea->GetPlayLength(), Idle, 0.0, Move, Turn);
		AddInfo(FString::Printf(TEXT("A_V2_TeaSip_%s last frame vs idle frame 0: %.3f cm / %.4f rad"), Identity, Move, Turn));
		TestTrue(TEXT("Tea sip ends on the idle's first frame"), Move < .3f && Turn < .02f);
	}
	UAnimSequence* Avatar = LoadClip(TEXT("Avatar"), TEXT("A_Avatar_V2_TeaSip"));
	if (TestNotNull(TEXT("Avatar tea sip loads"), Avatar))
	{
		UAnimSequence* AvatarIdle = LoadClip(TEXT("Avatar"), TEXT("A_Avatar_V2_Idle_Mature"));
		TestEqual(TEXT("Avatar tea sip uses the avatar skeleton"), Avatar->GetSkeleton(), AvatarIdle ? AvatarIdle->GetSkeleton() : nullptr);
		TestTrue(TEXT("Avatar tea sip keeps the Mature timing"), FMath::IsNearlyEqual(Avatar->GetPlayLength(), 3.2f, .05f));
	}
	IConsoleVariable* TeaSip = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.TeaSip"));
	if (TestNotNull(TEXT("dom.TeaSip exists"), TeaSip)) TestEqual(TEXT("dom.TeaSip defaults to on"), TeaSip->GetDefaultValue(), FString(TEXT("1")));
	using C = ADominoCharacterPresentation;
	TestTrue(TEXT("Grab comes before release, both inside the clip"), C::TeaSipGrabSeconds > .5f && C::TeaSipGrabSeconds < C::TeaSipReleaseSeconds && C::TeaSipReleaseSeconds < 3.2f);
	TestTrue(TEXT("Starts after 12 s without the turn"), C::ShouldStartTeaSip(12.f, 30.f, false, false));
	TestFalse(TEXT("Not before 12 s"), C::ShouldStartTeaSip(11.9f, 30.f, false, false));
	TestFalse(TEXT("At most once every 25 s"), C::ShouldStartTeaSip(40.f, 24.9f, false, false));
	TestFalse(TEXT("Not while the body is busy (tile, shuffle, sit-down)"), C::ShouldStartTeaSip(40.f, 30.f, true, false));
	TestFalse(TEXT("Not while nervous on the last tile"), C::ShouldStartTeaSip(40.f, 30.f, false, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTeaSipFlowTest, "Dominonline.CharacterPresentation.TeaSip.Flow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTeaSipFlowTest::RunTest(const FString&)
{
	using namespace DominoTeaSipTest;
	IConsoleVariable* SitIntro = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.SitDownIntro"));
	if (SitIntro) SitIntro->Set(0, ECVF_SetByCode);
	UWorld* World = MakeV2World(TEXT("CafeGameplay_V2_TeaSipTest"));
	ADominoGameState* GS = World->SpawnActor<ADominoGameState>();
	World->SetGameState(GS);
	ADominoTablePropPresenter* Props = World->SpawnActor<ADominoTablePropPresenter>();
	// Real V2 layout: the Across opponent at (SeatX, 0, 45) facing the table centre.
	ADominoCharacterPresentation* Character = World->SpawnActor<ADominoCharacterPresentation>(
		FVector(DominoTablePresentation::SeatX, 0.f, 45.f), FRotator(0.f, 180.f, 0.f));
	GS->HandleBeginPlay();
	Props->ApplySeat(EDominoTableSeat::Across, FDominoTablePropLoadout());
	UStaticMeshComponent* Glass = Props->GetSlotComponent(EDominoTableSeat::Across, EDominoTablePropSlot::Drink);
	USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
	if (!TestNotNull(TEXT("Across drink slot exists"), Glass) || !TestNotNull(TEXT("Seated mesh exists"), Mesh)) return false;
	TestTrue(TEXT("Default drink is the armudu tea"), Glass->GetStaticMesh() != nullptr);
	const FTransform Rest = Glass->GetRelativeTransform();
	USceneComponent* RestParent = Glass->GetAttachParent();

	Character->SetPresentationRole(EDominoCharacterRole::Across, 2);
	Character->UpdateState(true, false);
	TestFalse(TEXT("No drink assigned yet: no sip"), Character->TriggerTeaSip());
	Character->SetSeatDrink(Glass);
	TestTrue(TEXT("The seat drink sits where the clip's hand closes"), Character->IsSeatDrinkReachable());
	UAnimationAsset* Idle = Current(Mesh);

	// Automatic start: needs 12 s without the turn and the idle wrapping to frame 0.
	Mesh->SetPosition(3.f, false);
	Character->Tick(5.f);
	Mesh->SetPosition(.02f, false);
	Character->Tick(.03f);
	TestFalse(TEXT("No automatic sip before 12 s of waiting"), Character->IsSippingTea());
	Mesh->SetPosition(3.f, false);
	Character->Tick(8.f);
	TestTrue(TEXT("Waiting time accumulates while it is not his turn"), Character->GetTurnWaitSeconds() >= 12.f);
	Character->Tick(.03f);
	TestFalse(TEXT("Mid-idle, the sip waits for the loop point"), Character->IsSippingTea());
	Mesh->SetPosition(.02f, false);
	Character->Tick(.03f);
	TestTrue(TEXT("After 12 s the sip starts at the idle loop point"), Character->IsSippingTea());
	TestEqual(TEXT("Mature identity plays its own tea sip"), Current(Mesh), static_cast<UAnimationAsset*>(LoadClip(TEXT("MainOpponents"), TEXT("A_V2_TeaSip_Mature"))));

	// Grab, hold, release.
	Mesh->SetPosition(.5f, false);
	Character->Tick(.03f);
	TestFalse(TEXT("Glass stays on the table while the hand reaches"), Character->IsHoldingTeaGlass());
	Mesh->SetPosition(1.4f, false);
	Character->Tick(.03f);
	TestTrue(TEXT("Glass is held after the grab"), Character->IsHoldingTeaGlass());
	TestEqual(TEXT("Glass rides the right hand"), Glass->GetAttachParent(), static_cast<USceneComponent*>(Mesh));
	TestEqual(TEXT("Glass is attached at CC_Base_R_Hand"), Glass->GetAttachSocketName(), FName(TEXT("CC_Base_R_Hand")));
	Mesh->SetPosition(2.8f, false);
	Character->Tick(.03f);
	TestFalse(TEXT("Glass is let go after the release"), Character->IsHoldingTeaGlass());
	TestEqual(TEXT("Glass returns to the table props"), Glass->GetAttachParent(), RestParent);
	TestTrue(TEXT("Glass is back exactly where it was"), Glass->GetRelativeTransform().Equals(Rest, .001f));

	// His turn starts mid-sip: glass straight back, idle from frame 0.
	Character->UpdateState(true, true);
	TestFalse(TEXT("Turn start ends the sip"), Character->IsSippingTea());
	Character->UpdateState(true, false);
	TestTrue(TEXT("Sip can start again by hand"), Character->TriggerTeaSip());
	Mesh->SetPosition(1.6f, false);
	Character->Tick(.03f);
	TestTrue(TEXT("Glass held mid-sip"), Character->IsHoldingTeaGlass());
	Character->UpdateState(true, true);
	TestFalse(TEXT("Turn start cancels the sip"), Character->IsSippingTea());
	TestFalse(TEXT("Turn start lets go of the glass"), Character->IsHoldingTeaGlass());
	TestTrue(TEXT("Cancelled glass is back exactly where it was"), Glass->GetRelativeTransform().Equals(Rest, .001f) && Glass->GetAttachParent() == RestParent);
	TestEqual(TEXT("Body returns to its idle"), Current(Mesh), Idle);
	TestTrue(TEXT("Idle resumes at frame 0, where the sip started"), Mesh->GetPosition() < .01f);
	TestEqual(TEXT("Turn resets the waiting time"), Character->GetTurnWaitSeconds(), 0.f);

	// No sip on his turn, while nervous, while busy, when hidden or with the drink out of reach.
	TestFalse(TEXT("No sip on his own turn"), Character->TriggerTeaSip());
	Character->UpdateState(true, false);
	Character->SetNervous(true);
	TestFalse(TEXT("No sip while nervous"), Character->TriggerTeaSip());
	Character->SetNervous(false);
	Character->SetPresentationHidden(true);
	TestFalse(TEXT("No sip while hidden"), Character->TriggerTeaSip());
	Character->SetPresentationHidden(false);
	Glass->SetRelativeLocation(Rest.GetLocation() + FVector(0.f, 40.f, 0.f));
	TestFalse(TEXT("No grab at thin air when the drink is elsewhere"), Character->TriggerTeaSip());
	Glass->SetRelativeTransform(Rest);
	// Nervous mid-sip (last tile) also cancels cleanly.
	TestTrue(TEXT("Sip starts again"), Character->TriggerTeaSip());
	Mesh->SetPosition(1.2f, false);
	Character->Tick(.03f);
	Character->SetNervous(true);
	TestFalse(TEXT("Going nervous ends the sip"), Character->IsSippingTea() || Character->IsHoldingTeaGlass());
	TestTrue(TEXT("Glass back after the nervous cancel"), Glass->GetRelativeTransform().Equals(Rest, .001f));
	Character->SetNervous(false);
	// A tile play takes the body.
	TestTrue(TEXT("Sip starts for the tile interrupt"), Character->TriggerTeaSip());
	Mesh->SetPosition(1.2f, false);
	Character->Tick(.03f);
	TestTrue(TEXT("Confirmed tile play starts over the sip"), Character->TriggerConfirmedTilePlay(3, 5, FTransform(FVector(0, 0, 75))));
	TestFalse(TEXT("Tile play ends the sip and frees the glass"), Character->IsSippingTea() || Character->IsHoldingTeaGlass());
	TestFalse(TEXT("No sip while a tile is in hand"), Character->TriggerTeaSip());
	TestTrue(TEXT("Glass back after the tile interrupt"), Glass->GetRelativeTransform().Equals(Rest, .001f));

	IConsoleVariable* TeaSip = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.TeaSip"));
	Character->Destroy();
	Props->Destroy();
	World->EndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	if (SitIntro) SitIntro->Set(1, ECVF_SetByCode);
	return TeaSip != nullptr;
}
#endif
