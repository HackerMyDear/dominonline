#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironmentV2.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "DominoCafeBackgroundActivity.h"
#include "Rendering/SkeletalMeshRenderData.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCafePatronAssetTest, "Dominonline.CafeV2.LivingPatrons",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCafePatronAssetTest::RunTest(const FString& Parameters)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage());
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(false).RequiresHitProxies(false).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	auto* Environment = World->SpawnActor<ADominoCafeEnvironmentV2>();
	TestEqual(TEXT("Four live seated patrons replace the four static fallbacks"), Environment->GetAnimatedBackgroundPatronCount(), 4);
	USkeleton* SharedSkeleton = nullptr;
	for (USkeletalMeshComponent* Component : Environment->AnimatedBackgroundPatrons)
	{
		auto* Mesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
		TestNotNull(TEXT("Every patron has its budget rig"), Mesh);
		if (!Mesh) continue;
		TestEqual(TEXT("Sixteen authored bones rather than the main 101-bone rig"), Mesh->GetRefSkeleton().GetNum(), 16);
		if (!SharedSkeleton) SharedSkeleton = Mesh->GetSkeleton();
		TestEqual(TEXT("Patrons share one compatible seated skeleton"), Mesh->GetSkeleton(), SharedSkeleton);
		TestFalse(TEXT("Background actors add no small shadow casters"), Component->CastShadow);
		TestEqual(TEXT("Background has no physics collision"), Component->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const FSkeletalMeshRenderData* Render = Mesh->GetResourceForRendering();
		TestTrue(TEXT("Each lightweight patron has two rendered LODs"), Render && Render->LODRenderData.Num() >= 2);
		if (Render && Render->LODRenderData.Num() >= 2)
		{
			uint32 Triangles[2] = { 0, 0 };
			for (int32 LOD = 0; LOD < 2; ++LOD)
				for (const FSkelMeshRenderSection& Section : Render->LODRenderData[LOD].RenderSections)
					Triangles[LOD] += Section.NumTriangles;
			TestTrue(TEXT("LOD0 stays below ten thousand triangles"), Triangles[0] > 0 && Triangles[0] < 10000);
			TestTrue(TEXT("LOD1 halves the background geometry"), Triangles[1] > 0 && Triangles[1] < Triangles[0] * .5f);
			AddInfo(FString::Printf(TEXT("%s rendered triangles: %u / %u; bones: %d; slots: %d"),
				*Mesh->GetName(), Triangles[0], Triangles[1], Mesh->GetRefSkeleton().GetNum(), Mesh->GetMaterials().Num()));
		}
	}
	for (const TCHAR* Name : { TEXT("Breath"), TEXT("Look"), TEXT("Conversation"), TEXT("TeaReach"), TEXT("DominoTouch") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/FinalMaxVisual/Background/Animations/A_FMV_Cafe_%s.A_FMV_Cafe_%s"), Name, Name);
		auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		TestNotNull(TEXT("All five calm café activities load"), Clip);
		if (Clip) TestEqual(TEXT("Each activity uses the small shared rig"), Clip->GetSkeleton(), SharedSkeleton);
	}
	TestEqual(TEXT("Near on-screen poses update at 20 Hz"), Environment->GetPatronAnimationInterval(400.f, true), .05f);
	TestEqual(TEXT("Mid-distance poses update at 8 Hz"), Environment->GetPatronAnimationInterval(800.f, true), .125f);
	TestTrue(TEXT("Far poses update at 3 Hz"), FMath::IsNearlyEqual(Environment->GetPatronAnimationInterval(1200.f, true), 1.f / 3.f));
	TestEqual(TEXT("Very distant patrons pause"), Environment->GetPatronAnimationInterval(1700.f, true), 0.f);
	TestEqual(TEXT("Off-screen patrons pause"), Environment->GetPatronAnimationInterval(400.f, false), 0.f);
	FDominoCafePatronSchedule First, Second;
	First.Initialize(19483, 0, 7.4f); Second.Initialize(29847, 1, 7.4f);
	TestTrue(TEXT("Adjacent patrons have different idle phases"), !FMath::IsNearlyEqual(First.InitialIdlePhase, Second.InitialIdlePhase));
	TestTrue(TEXT("Independent patrons have distinct first action delays"), !FMath::IsNearlyEqual(First.UntilAction, Second.UntilAction));
	for (int32 Action = 0; Action < 20; ++Action)
	{
		TestTrue(TEXT("Activity selection stays inside the authored gestures"), First.ChooseAction(0) >= 1 && First.ActiveClip <= 4);
		First.FinishAction();
		TestTrue(TEXT("A calm randomized pause follows each action"), First.UntilAction >= 6.f && First.UntilAction <= 15.f);
	}
	World->DestroyWorld(false);
	return true;
}
#endif
