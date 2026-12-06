// Sit-down intro and alternative tile-place gesture for the three seated opponents.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoCharacterPresentation.h"
#include "DominoGameState.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

namespace DominoSitPlaceTest
{
const TCHAR* AnimRoot = TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/");

UAnimSequence* LoadClip(const FString& Name)
{
	return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s%s.%s"), AnimRoot, *Name, *Name));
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

void DestroyWorld(UWorld* World)
{
	World->EndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
}

UAnimationAsset* Current(USkeletalMeshComponent* Mesh)
{
	return Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetSingleNodeInstance()->GetCurrentAsset() : nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSitPlaceAssetsTest, "Dominonline.CharacterPresentation.SitPlace.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSitPlaceAssetsTest::RunTest(const FString&)
{
	using namespace DominoSitPlaceTest;
	UAnimSequence* PlayA = LoadClip(TEXT("A_V2_PlayDomino"));
	UAnimSequence* PlayB = LoadClip(TEXT("A_V2_PlayDomino_B"));
	if (!TestNotNull(TEXT("Existing play clip loads"), PlayA) || !TestNotNull(TEXT("Variant play clip loads"), PlayB)) return false;
	TestEqual(TEXT("Variant shares the opponent skeleton"), PlayB->GetSkeleton(), PlayA->GetSkeleton());
	TestTrue(TEXT("Variant stays a short gesture (< 1.2 s)"), PlayB->GetPlayLength() > .9f && PlayB->GetPlayLength() < 1.2f);
	AddInfo(FString::Printf(TEXT("A_V2_PlayDomino %.2fs ~%d bytes; A_V2_PlayDomino_B %.2fs ~%d bytes"),
		PlayA->GetPlayLength(), PlayA->GetApproxCompressedSize(), PlayB->GetPlayLength(), PlayB->GetApproxCompressedSize()));
	TestTrue(TEXT("Variant compressed size stays within the mobile budget"), PlayB->GetApproxCompressedSize() <= 96 * 1024);
	for (const TCHAR* Identity : {TEXT("Young"), TEXT("Mature"), TEXT("Elder")})
	{
		UAnimSequence* Sit = LoadClip(FString::Printf(TEXT("A_V2_SitDown_%s"), Identity));
		UAnimSequence* Idle = LoadClip(FString::Printf(TEXT("A_V2_Idle_%s"), Identity));
		if (!TestNotNull(*FString::Printf(TEXT("%s sit-down loads"), Identity), Sit) || !Idle) continue;
		TestEqual(TEXT("Sit-down shares the opponent skeleton"), Sit->GetSkeleton(), PlayA->GetSkeleton());
		TestTrue(TEXT("Sit-down lasts 3.2 s"), FMath::IsNearlyEqual(Sit->GetPlayLength(), 3.2f, .05f));
		TestTrue(TEXT("Sit-down compressed size stays within the mobile budget"), Sit->GetApproxCompressedSize() <= 160 * 1024);
		AddInfo(FString::Printf(TEXT("A_V2_SitDown_%s ~%d bytes (idle ~%d bytes)"), Identity, Sit->GetApproxCompressedSize(), Idle->GetApproxCompressedSize()));
	}
	TestTrue(TEXT("Chair starts fully pulled out"), FMath::IsNearlyEqual(ADominoCharacterPresentation::SitChairPullback(0.f), 30.f));
	TestTrue(TEXT("Chair stays out until the body is seated"), FMath::IsNearlyEqual(ADominoCharacterPresentation::SitChairPullback(1.4f), 30.f));
	TestTrue(TEXT("Chair is home when the clip ends"), FMath::IsNearlyZero(ADominoCharacterPresentation::SitChairPullback(3.2f)));
	float Previous = 31.f;
	bool bMonotonic = true;
	for (float T = 0.f; T <= 3.2f; T += 1.f / 30.f)
	{
		const float Value = ADominoCharacterPresentation::SitChairPullback(T);
		bMonotonic &= Value <= Previous + KINDA_SMALL_NUMBER;
		Previous = Value;
	}
	TestTrue(TEXT("Chair only ever moves toward the table"), bMonotonic);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSitPlaceFlowTest, "Dominonline.CharacterPresentation.SitPlace.Flow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSitPlaceFlowTest::RunTest(const FString&)
{
	using namespace DominoSitPlaceTest;
	UWorld* World = MakeV2World(TEXT("CafeGameplay_V2_SitPlaceTest"));
	ADominoGameState* GS = World->SpawnActor<ADominoGameState>();
	World->SetGameState(GS);
	ADominoCharacterPresentation* Character = World->SpawnActor<ADominoCharacterPresentation>();
	ADominoCharacterPresentation* Shuffler = World->SpawnActor<ADominoCharacterPresentation>();
	AStaticMeshActor* ChairActor = World->SpawnActor<AStaticMeshActor>();
	AStaticMeshActor* ShufflerChairActor = World->SpawnActor<AStaticMeshActor>();
	GS->HandleBeginPlay();
	UStaticMeshComponent* Chair = ChairActor->GetStaticMeshComponent();
	UStaticMeshComponent* ShufflerChair = ShufflerChairActor->GetStaticMeshComponent();
	Chair->SetMobility(EComponentMobility::Movable);
	ShufflerChair->SetMobility(EComponentMobility::Movable);
	const FVector Rest(109.76f, 0.f, 0.f);
	Chair->SetRelativeLocation(Rest);
	ShufflerChair->SetRelativeLocation(FVector(0.f, -125.9f, 0.f));
	USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();

	Character->SetPresentationRole(EDominoCharacterRole::Across, 1);
	Character->SetSeatChair(Chair);
	TestTrue(TEXT("Identity opponent waits to sit down"), Character->IsSitDownPending());
	TestTrue(TEXT("Chair stays home until the opponent is shown"), Chair->GetRelativeLocation().Equals(Rest, .01f));
	Character->Tick(0.f);
	TestTrue(TEXT("First visible tick starts the sit-down"), Character->IsSittingDown());
	TestEqual(TEXT("Mature identity plays its own sit-down"), Current(Mesh), static_cast<UAnimationAsset*>(LoadClip(TEXT("A_V2_SitDown_Mature"))));
	TestTrue(TEXT("Chair is pulled out 30 cm straight away from the table"), Chair->GetRelativeLocation().Equals(Rest + FVector(30.f, 0.f, 0.f), .01f));
	Character->Tick(1.f);
	TestTrue(TEXT("Chair stays out while the body lowers"), Chair->GetRelativeLocation().Equals(Rest + FVector(30.f, 0.f, 0.f), .01f));
	Character->Tick(.9f);
	const float Mid = Chair->GetRelativeLocation().X - Rest.X;
	TestTrue(TEXT("Chair is pushed in with the seated body"), Mid > 5.f && Mid < 25.f);
	Character->Tick(1.4f);
	TestFalse(TEXT("Sit-down finishes after its clip"), Character->IsSittingDown());
	TestTrue(TEXT("Chair returns exactly to its slot"), Chair->GetRelativeLocation().Equals(Rest, .001f));
	TestFalse(TEXT("Sit-down never repeats"), Character->IsSitDownPending());

	// A shuffle or tile gesture that claims the body first cancels the intro.
	Shuffler->SetPresentationRole(EDominoCharacterRole::Left, 2);
	Shuffler->SetSeatChair(ShufflerChair);
	Shuffler->TriggerSitDown();
	Shuffler->Tick(.5f);
	Shuffler->TriggerShuffleReaction();
	TestFalse(TEXT("Shuffle interrupts the sit-down"), Shuffler->IsSittingDown());
	TestTrue(TEXT("Interrupted chair snaps home"), ShufflerChair->GetRelativeLocation().Equals(FVector(0.f, -125.9f, 0.f), .001f));

	IConsoleVariable* Variant = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.PlayVariant"));
	if (TestNotNull(TEXT("Play variant cvar exists"), Variant))
	{
		TestEqual(TEXT("Play variant defaults to random"), Variant->GetDefaultValue(), FString(TEXT("-1")));
		for (int32 Forced : {0, 1})
		{
			Variant->Set(Forced, ECVF_SetByCode);
			TestTrue(TEXT("Confirmed play starts"), Character->TriggerConfirmedTilePlay(3, 5, FTransform(FVector(0, 0, 75))));
			TestEqual(TEXT("Forced variant is used"), Character->GetLastPlayVariant(), Forced);
			TestEqual(TEXT("Mesh plays the chosen gesture"), Current(Mesh), static_cast<UAnimationAsset*>(LoadClip(Forced ? TEXT("A_V2_PlayDomino_B") : TEXT("A_V2_PlayDomino"))));
			Character->Tick(.7f);
			TestFalse(TEXT("Tile lands on the shared .42/.65 s timing"), Character->IsPresentingTile());
		}
		Variant->Set(-1, ECVF_SetByCode);
		int32 Counts[2] = {0, 0}, Run = 0, Longest = 0, Last = INDEX_NONE;
		for (int32 Index = 0; Index < 60; ++Index)
		{
			Character->TriggerConfirmedTilePlay(1, 2, FTransform(FVector(0, 0, 75)));
			const int32 Chosen = Character->GetLastPlayVariant();
			++Counts[FMath::Clamp(Chosen, 0, 1)];
			Run = Chosen == Last ? Run + 1 : 1;
			Longest = FMath::Max(Longest, Run);
			Last = Chosen;
			Character->Tick(.7f);
		}
		TestTrue(TEXT("Random plays use both gestures"), Counts[0] > 0 && Counts[1] > 0);
		TestTrue(TEXT("Never more than two identical gestures in a row"), Longest <= 2);
	}
	Character->Destroy();
	Shuffler->Destroy();
	DestroyWorld(World);
	return true;
}
#endif
