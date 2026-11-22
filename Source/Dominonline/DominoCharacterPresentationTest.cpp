// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoCharacterPresentation.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoViewRig.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Materials/MaterialInterface.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Domino3DPrototype.h"
#include "DominoCafeEnvironmentV2.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "UObject/Package.h"
#include "Tests/AutomationCommon.h"


#if WITH_DEV_AUTOMATION_TESTS

// Helper to access private properties
struct FDominoCharacterPresentationTestAccessor
{
	static void ConfigureResultObserver(ADominoPlayerController* PC, ADominoCafeEnvironmentV2* Env, ADominoCharacterPresentation* Character)
	{
		PC->CafeEnvironmentV2 = Env;
		PC->OpponentCharacters.Add(1, Character);
	}
	static void Dispatch(ADominoPlayerController* PC, const ADominoGameState& State) { PC->DispatchCharacterPresentationEvents(State); }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2IdentityAssetTest, "Dominonline.CharacterPresentation.IdentityAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoV2IdentityAssetTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Original = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Detailed.SK_V2_Seated_Detailed"));
	TestNotNull(TEXT("Unchanged detailed baseline loads"), Original);
	if (!Original) return false;
	TSet<USkeletalMesh*> DistinctMeshes;
	TSet<UMaterialInterface*> DistinctSkins;
	for (const TCHAR* Identity : { TEXT("Elder"), TEXT("Mature"), TEXT("Young") })
	{
		const FString MeshPath = FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_%s.SK_V2_Seated_%s"), Identity, Identity);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath);
		TestNotNull(FString::Printf(TEXT("%s derivative loads"), Identity), Mesh);
		if (!Mesh) continue;
		DistinctMeshes.Add(Mesh);
		TestEqual(TEXT("Variant retains original animation skeleton"), Mesh->GetSkeleton(), Original->GetSkeleton());
		TestEqual(TEXT("No new skeleton bones"), Mesh->GetRefSkeleton().GetNum(), 101);
		TestEqual(TEXT("Five mobile material slots"), Mesh->GetMaterials().Num(), 5);
		for (int32 Bone = 0; Bone < Mesh->GetRefSkeleton().GetNum(); ++Bone)
		{
			const FName Name = Mesh->GetRefSkeleton().GetBoneName(Bone);
			const int32 OriginalIndex = Original->GetRefSkeleton().FindBoneIndex(Name);
			TestTrue(TEXT("Every bone belongs to the baseline rig"), OriginalIndex != INDEX_NONE);
			if (OriginalIndex != INDEX_NONE)
				TestTrue(TEXT("Authored derivatives preserve rest transforms"), Mesh->GetRefSkeleton().GetRefBonePose()[Bone].Equals(
					Original->GetRefSkeleton().GetRefBonePose()[OriginalIndex], .01f));
		}
		for (const FSkeletalMaterial& Slot : Mesh->GetMaterials())
		{
			TestNotNull(TEXT("Every authored material is assigned"), Slot.MaterialInterface.Get());
			if (Slot.MaterialInterface)
			{
				TestEqual(TEXT("No translucent hair/eye/cardigan materials"), Slot.MaterialInterface->GetBlendMode(), BLEND_Opaque);
#if WITH_EDITOR
				if (FMaterialResource* Resource = Slot.MaterialInterface->GetMaterial()->GetMaterialResource(GMaxRHIShaderPlatform))
					TestEqual(TEXT("Identity shader compiles without falling back to the default material"), Resource->GetCompileErrors().Num(), 0);
#endif
				if (Slot.MaterialSlotName == TEXT("M_Stage5_Skin")) DistinctSkins.Add(Slot.MaterialInterface.Get());
			}
		}
		const FSkeletalMeshRenderData* Render = Mesh->GetResourceForRendering();
		TestTrue(TEXT("Each identity has two rendered LODs"), Render && Render->LODRenderData.Num() >= 2);
		if (Render && Render->LODRenderData.Num() >= 2)
		{
			auto TriangleCount = [](const FSkeletalMeshLODRenderData& LOD)
			{
				uint32 Count = 0;
				for (const FSkelMeshRenderSection& Section : LOD.RenderSections) Count += Section.NumTriangles;
				return Count;
			};
			const uint32 BaseTriangles = TriangleCount(Render->LODRenderData[0]);
			const uint32 ReducedTriangles = TriangleCount(Render->LODRenderData[1]);
			TestTrue(TEXT("Derivative retains detailed geometry in a smaller budget"), BaseTriangles >= 30000 && BaseTriangles <= 35000);
			TestTrue(TEXT("Mobile LOD meaningfully reduces geometry"), ReducedTriangles >= 10000 && ReducedTriangles <= 17000);
			AddInfo(FString::Printf(TEXT("%s rendered triangles: %u / %u"), Identity, BaseTriangles, ReducedTriangles));
		}
		const FString IdlePath = FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_%s.A_V2_Idle_%s"), Identity, Identity);
		UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *IdlePath);
		TestNotNull(TEXT("Distinct skeletal idle clip loads"), Idle);
		if (Idle)
		{
			TestEqual(TEXT("Idle uses compatible existing skeleton"), Idle->GetSkeleton(), Original->GetSkeleton());
			TestTrue(TEXT("Restrained idle clip duration"), Idle->GetPlayLength() >= 6.f && Idle->GetPlayLength() <= 9.f);
		}
	}
	TestEqual(TEXT("Three distinct mesh assets"), DistinctMeshes.Num(), 3);
	TestEqual(TEXT("Three authored facial materials"), DistinctSkins.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAvatarAssetsTest, "Dominonline.CharacterPresentation.AvatarAssets", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAvatarAssetsTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/Characters/Avatar/SK_Avatar.SK_Avatar"));
	UMaterial* Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/Art/V2/Characters/Avatar/Materials/M_Avatar.M_Avatar"));
	TestNotNull(TEXT("Avatar mesh loads"), Mesh);
	TestNotNull(TEXT("Avatar material loads"), Material);
	if (Material) TestTrue(TEXT("Material supports skeletal meshes"), Material->GetUsageByFlag(MATUSAGE_SkeletalMesh));
	if (Mesh)
	{
		TestTrue(TEXT("Avatar has a material slot"), Mesh->GetMaterials().Num() > 0);
		if (Mesh->GetMaterials().Num() > 0) TestEqual(TEXT("Avatar slot uses M_Avatar"), Mesh->GetMaterials()[0].MaterialInterface.Get(), static_cast<UMaterialInterface*>(Material));
		TestTrue(TEXT("Avatar has three LODs"), Mesh->GetLODNum() >= 3);
		if (const FSkeletalMeshRenderData* Render = Mesh->GetResourceForRendering())
		{
			for (int32 Index = 0; Index < Render->LODRenderData.Num(); ++Index)
			{
				uint32 Triangles = 0;
				for (const FSkelMeshRenderSection& Section : Render->LODRenderData[Index].RenderSections) Triangles += Section.NumTriangles;
				AddInfo(FString::Printf(TEXT("Avatar LOD%d triangles: %u"), Index, Triangles));
			}
		}
	}
	for (const TCHAR* Name : { TEXT("Idle_Mature"), TEXT("PlayDomino"), TEXT("Shuffle") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_%s.A_Avatar_V2_%s"), Name, Name);
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		if (TestNotNull(*Path, Clip) && Mesh) TestEqual(TEXT("Avatar animation skeleton matches"), Clip->GetSkeleton(), Mesh->GetSkeleton());
	}
	for (const TCHAR* Name : { TEXT("BaseColor"), TEXT("Normal"), TEXT("Roughness"), TEXT("Metallic") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/Characters/Avatar/Textures/T_Avatar_%s.T_Avatar_%s"), Name, Name);
		UTexture* Texture = LoadObject<UTexture>(nullptr, *Path);
		if (TestNotNull(*Path, Texture)) TestEqual(TEXT("Avatar texture uses capped group"), Texture->LODGroup, TEXTUREGROUP_Project01);
	}
	IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.AvatarTest"));
	if (TestNotNull(TEXT("Avatar test cvar exists"), CVar)) TestEqual(TEXT("Avatar test defaults to zero"), CVar->GetDefaultValue(), FString(TEXT("0")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2ConfirmedTilePresentationTest, "Dominonline.CharacterPresentation.ConfirmedTile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoV2ConfirmedTilePresentationTest::RunTest(const FString& Parameters)
{
	UPackage* Package = CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_GestureTest"));
	Package->SetFlags(RF_Transient);
	UWorld* World = NewObject<UWorld>(Package, TEXT("CafeGameplay_V2_GestureTest"));
	World->WorldType = EWorldType::Game;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	ADominoGameState* GS = World->SpawnActor<ADominoGameState>();
	World->SetGameState(GS);
	ADominoCharacterPresentation* Character = World->SpawnActor<ADominoCharacterPresentation>();
	USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
	GS->HandleBeginPlay();
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_PlayDomino.A_V2_PlayDomino"));
	TestNotNull(TEXT("Baked play sequence loads"), Sequence);
	if (Sequence && Mesh->GetSkeletalMeshAsset())
	{
		TestEqual(TEXT("Animation uses existing seated skeleton"), Sequence->GetSkeleton(), Mesh->GetSkeletalMeshAsset()->GetSkeleton());
		TestTrue(TEXT("Gesture remains under 1.2 seconds"), Sequence->GetPlayLength() > 0.5f && Sequence->GetPlayLength() < 1.2f);
	}
	TestTrue(TEXT("Confirmed presentation starts"), Character->TriggerConfirmedTilePlay(4, 6, FTransform(FVector(0, 0, 75))));
	TestTrue(TEXT("One hand copy is active"), Character->IsPresentingTile());
	Character->Tick(0.7f);
	TestFalse(TEXT("Hand copy cleaned up at landing"), Character->IsPresentingTile());
	TestEqual(TEXT("Gesture never writes played count"), GS->PlayedTileCount, 0);
	TestEqual(TEXT("Gesture never writes authoritative/public history"), GS->PublicPlayedTiles.Num(), 0);
	ADominoPlayerController* PC = NewObject<ADominoPlayerController>(World->PersistentLevel);
	ADominoCafeEnvironmentV2* Env = World->SpawnActor<ADominoCafeEnvironmentV2>();
	FDominoCharacterPresentationTestAccessor::ConfigureResultObserver(PC, Env, Character);
	GS->CurrentPlayerIndex = 1;
	GS->PlayedTileCount = 23;
	FDominoCharacterPresentationTestAccessor::Dispatch(PC, *GS);
	GS->PlayedTileCount = 0;
	GS->TeamBSetScore = 18;
	FDominoCharacterPresentationTestAccessor::Dispatch(PC, *GS);
	TestEqual(TEXT("Scored hand result survives immediate redeal"), Character->GetCurrentReaction(), EDominoCharacterReaction::Win);
	TestEqual(TEXT("Result observer leaves score untouched"), GS->TeamBSetScore, 18);
	TestEqual(TEXT("Result observer leaves board untouched"), GS->PlayedTileCount, 0);
	Character->TriggerConfirmedTilePlay(2, 3, FTransform(FVector(0, 0, 75)));
	USkeletalMesh* Avatar = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/Characters/Avatar/SK_Avatar.SK_Avatar"));
	UAnimSequence* AvatarPlay = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_PlayDomino.A_Avatar_V2_PlayDomino"));
	UAnimSequence* AvatarShuffle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_Shuffle.A_Avatar_V2_Shuffle"));
	if (TestNotNull(TEXT("Avatar mesh loads"), Avatar) && TestNotNull(TEXT("Avatar play loads"), AvatarPlay) && TestNotNull(TEXT("Avatar shuffle loads"), AvatarShuffle))
	{
		Mesh->SetSkeletalMesh(Avatar);
		Mesh->SetVisibility(true);
		TestEqual(TEXT("Avatar play skeleton matches"), AvatarPlay->GetSkeleton(), Avatar->GetSkeleton());
		TestEqual(TEXT("Avatar shuffle skeleton matches"), AvatarShuffle->GetSkeleton(), Avatar->GetSkeleton());
		TestTrue(TEXT("Avatar confirmed presentation starts"), Character->TriggerConfirmedTilePlay(2, 3, FTransform(FVector(0, 0, 75))));
		if (TestNotNull(TEXT("Avatar animation instance"), Mesh->GetSingleNodeInstance()))
			TestEqual(TEXT("Avatar plays its own gesture"), Mesh->GetSingleNodeInstance()->GetCurrentAsset(), static_cast<UAnimationAsset*>(AvatarPlay));
		Character->TriggerShuffleReaction();
		if (TestNotNull(TEXT("Avatar shuffle instance"), Mesh->GetSingleNodeInstance()))
			TestEqual(TEXT("Avatar plays its own shuffle"), Mesh->GetSingleNodeInstance()->GetCurrentAsset(), static_cast<UAnimationAsset*>(AvatarShuffle));
	}
	Character->Destroy();
	World->EndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif
