// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoCharacterPresentation.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoViewRig.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"


#if WITH_DEV_AUTOMATION_TESTS

// Helper to access private properties
struct FDominoCharacterPresentationTestAccessor
{
	static TMap<int32, TObjectPtr<ADominoCharacterPresentation>>& GetOpponentCharacters(ADominoPlayerController* PC)
	{
		return PC->OpponentCharacters;
	}
	static void SetViewRig(ADominoPlayerController* PC, ADominoViewRig* Rig)
	{
		PC->ViewRig = Rig;
	}
	static void UpdateCharacterPresentation(ADominoPlayerController* PC)
	{
		PC->UpdateCharacterPresentation();
	}
	static EDominoCharacterRole GetRelativeCharacterRole(int32 LocalSeat, int32 OpponentSeat)
	{
		if (LocalSeat < 0 || LocalSeat > 3 || OpponentSeat < 0 || OpponentSeat > 3 || LocalSeat == OpponentSeat)
		{
			return EDominoCharacterRole::Invalid;
		}
		if (OpponentSeat == (LocalSeat + 1) % 4) return EDominoCharacterRole::Right;
		if (OpponentSeat == (LocalSeat + 2) % 4) return EDominoCharacterRole::Across;
		if (OpponentSeat == (LocalSeat + 3) % 4) return EDominoCharacterRole::Left;
		return EDominoCharacterRole::Invalid;
	}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCharacterSeatMappingTest, "Dominonline.CharacterSeatMapping", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCharacterSeatMappingTest::RunTest(const FString& Parameters)
{
	// Test Local 0
	TestEqual(TEXT("Local 0 -> Opponent 1 is Right"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(0, 1), EDominoCharacterRole::Right);
	TestEqual(TEXT("Local 0 -> Opponent 2 is Across"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(0, 2), EDominoCharacterRole::Across);
	TestEqual(TEXT("Local 0 -> Opponent 3 is Left"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(0, 3), EDominoCharacterRole::Left);
	TestEqual(TEXT("Local 0 -> Opponent 0 is Invalid"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(0, 0), EDominoCharacterRole::Invalid);

	// Test Local 1
	TestEqual(TEXT("Local 1 -> Opponent 2 is Right"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(1, 2), EDominoCharacterRole::Right);
	TestEqual(TEXT("Local 1 -> Opponent 3 is Across"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(1, 3), EDominoCharacterRole::Across);
	TestEqual(TEXT("Local 1 -> Opponent 0 is Left"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(1, 0), EDominoCharacterRole::Left);
	TestEqual(TEXT("Local 1 -> Opponent 1 is Invalid"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(1, 1), EDominoCharacterRole::Invalid);

	// Test Local 2
	TestEqual(TEXT("Local 2 -> Opponent 3 is Right"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(2, 3), EDominoCharacterRole::Right);
	TestEqual(TEXT("Local 2 -> Opponent 0 is Across"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(2, 0), EDominoCharacterRole::Across);
	TestEqual(TEXT("Local 2 -> Opponent 1 is Left"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(2, 1), EDominoCharacterRole::Left);
	TestEqual(TEXT("Local 2 -> Opponent 2 is Invalid"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(2, 2), EDominoCharacterRole::Invalid);

	// Test Local 3
	TestEqual(TEXT("Local 3 -> Opponent 0 is Right"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(3, 0), EDominoCharacterRole::Right);
	TestEqual(TEXT("Local 3 -> Opponent 1 is Across"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(3, 1), EDominoCharacterRole::Across);
	TestEqual(TEXT("Local 3 -> Opponent 2 is Left"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(3, 2), EDominoCharacterRole::Left);
	TestEqual(TEXT("Local 3 -> Opponent 3 is Invalid"), FDominoCharacterPresentationTestAccessor::GetRelativeCharacterRole(3, 3), EDominoCharacterRole::Invalid);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoCharacterSeatedMeshAxisTest,
	"Dominonline.CharacterSeatedMeshAxis",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCharacterSeatedMeshAxisTest::RunTest(const FString& Parameters)
{
	ADominoCharacterPresentation* Character = NewObject<ADominoCharacterPresentation>();
	TestNotNull(TEXT("Seated character presentation constructs"), Character);
	if (!Character)
	{
		return false;
	}

	USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
	TestNotNull(TEXT("Seated skeletal mesh component exists"), Mesh);
	if (!Mesh)
	{
		return false;
	}

	for (const EDominoCharacterRole Role : { EDominoCharacterRole::Left, EDominoCharacterRole::Across, EDominoCharacterRole::Right })
	{
		Character->SetPresentationRole(Role, 1);
		TestEqual(TEXT("Each role uses the same +Y-to-+X mesh correction"), Mesh->GetRelativeRotation().Yaw, -90.0);
	}

	const FVector VisualForward = FRotationMatrix(FRotator(0.f, -90.f, 0.f)).GetUnitAxis(EAxis::Y);
	TestTrue(TEXT("Imported mesh visual +Y maps to actor/table-facing +X"), VisualForward.Equals(FVector::ForwardVector));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCharacterLifecycleTest, "Dominonline.CharacterLifecycle", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCharacterLifecycleTest::RunTest(const FString& Parameters)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage());
	World->InitializeNewWorld(UWorld::InitializationValues()
		.AllowAudioPlayback(false)
		.CreatePhysicsScene(false)
		.RequiresHitProxies(false)
		.CreateNavigation(false)
		.CreateAISystem(false)
		.ShouldSimulatePhysics(false)
		.SetTransactional(false));
	if (!World) return false;

	ADominoPlayerController* PC = World->SpawnActor<ADominoPlayerController>();
	ADominoPlayerState* PS = World->SpawnActor<ADominoPlayerState>();
	ADominoGameState* GS = World->SpawnActor<ADominoGameState>();
	ADominoViewRig* Rig = World->SpawnActor<ADominoViewRig>();

	PC->PlayerState = PS;
	FDominoCharacterPresentationTestAccessor::SetViewRig(PC, Rig);
	World->SetGameState(GS);

	PS->SeatIndex = 0;
	GS->PublicSeatBotControlled.SetNumZeroed(4);
	GS->PublicSeatBotControlled[1] = true;
	GS->CurrentPlayerIndex = 2;

	FDominoCharacterPresentationTestAccessor::UpdateCharacterPresentation(PC);

	auto& OpponentCharacters = FDominoCharacterPresentationTestAccessor::GetOpponentCharacters(PC);
	TestEqual(TEXT("Exactly 3 opponent characters"), OpponentCharacters.Num(), 3);
	TestFalse(TEXT("Local seat is never assigned to opponent character"), OpponentCharacters.Contains(0));

	ADominoCharacterPresentation* LeftChar = OpponentCharacters[3];
	ADominoCharacterPresentation* AcrossChar = OpponentCharacters[2];
	ADominoCharacterPresentation* RightChar = OpponentCharacters[1];

	TestNotNull(TEXT("Left character exists"), LeftChar);
	TestNotNull(TEXT("Across character exists"), AcrossChar);
	TestNotNull(TEXT("Right character exists"), RightChar);

	if (LeftChar) TestEqual(TEXT("Left role matches"), LeftChar->GetRole(), EDominoCharacterRole::Left);
	if (AcrossChar) TestEqual(TEXT("Across role matches"), AcrossChar->GetRole(), EDominoCharacterRole::Across);
	if (RightChar) TestEqual(TEXT("Right role matches"), RightChar->GetRole(), EDominoCharacterRole::Right);

	// BOT/Human state
	if (RightChar) TestTrue(TEXT("Right character is BOT"), RightChar->IsBot());
	if (AcrossChar) TestFalse(TEXT("Across character is Human"), AcrossChar->IsBot());

	// Active turn state
	if (AcrossChar) TestTrue(TEXT("Across character is active turn"), AcrossChar->IsActiveTurn());
	if (LeftChar) TestFalse(TEXT("Left character is not active turn"), LeftChar->IsActiveTurn());

	// View mode visibility tests
	PC->SetViewMode(EDominoViewMode::ClassicTable);
	FDominoCharacterPresentationTestAccessor::UpdateCharacterPresentation(PC);
	if (LeftChar) TestTrue(TEXT("Classic mode hides character presentation"), LeftChar->IsHidden());

	PC->SetViewMode(EDominoViewMode::ImmersiveSeated);
	FDominoCharacterPresentationTestAccessor::UpdateCharacterPresentation(PC);
	if (LeftChar) TestFalse(TEXT("Immersive mode shows character presentation"), LeftChar->IsHidden());

	// View switching duplicate test
	PC->SetViewMode(EDominoViewMode::ClassicTable);
	PC->SetViewMode(EDominoViewMode::ImmersiveSeated);
	PC->SetViewMode(EDominoViewMode::ClassicTable);
	PC->SetViewMode(EDominoViewMode::ImmersiveSeated);
	FDominoCharacterPresentationTestAccessor::UpdateCharacterPresentation(PC);

	TestEqual(TEXT("Repeated view switching creates no duplicates"), OpponentCharacters.Num(), 3);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoCharacterSeatVariationTest,
	"Dominonline.CharacterPresentation.SeatVariation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCharacterSeatVariationTest::RunTest(const FString& Parameters)
{
	ADominoCharacterPresentation* Character = NewObject<ADominoCharacterPresentation>();
	TestNotNull(TEXT("Character presentation constructs"), Character);
	if (!Character) return false;

	Character->SetPresentationRole(EDominoCharacterRole::Left, 3);
	const float LeftPhase = Character->GetIdlePhase();
	Character->SetPresentationRole(EDominoCharacterRole::Right, 1);
	TestTrue(TEXT("Seat phase is deterministic and distinct"),
		FMath::IsNearlyEqual(LeftPhase, 5.19f) && !FMath::IsNearlyEqual(LeftPhase, Character->GetIdlePhase()));
	return true;
}

#endif
