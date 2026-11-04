// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHotfixSleeveAssetTest, "Dominonline.AndroidHotfix.Unit.SleeveDerivative",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHotfixSleeveAssetTest::RunTest(const FString&)
{
	auto* Original = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.SK_Ref_ShuffleArms"));
	auto* Fixed = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/AndroidHotfix/Sleeve/SK_AH_OwnerArms.SK_AH_OwnerArms"));
	if (!TestNotNull(TEXT("Original fallback remains present"), Original) || !TestNotNull(TEXT("Owner-only corrected sleeve derivative"), Fixed)) return false;
	TestEqual(TEXT("Existing animation skeleton reused"), Fixed->GetSkeleton(), Original->GetSkeleton());
	TestEqual(TEXT("No new bones"), Fixed->GetRefSkeleton().GetNum(), Original->GetRefSkeleton().GetNum());
	for (int32 I = 0; I < Fixed->GetRefSkeleton().GetNum(); ++I)
	{
		const int32 J = Original->GetRefSkeleton().FindBoneIndex(Fixed->GetRefSkeleton().GetBoneName(I));
		if (!TestTrue(TEXT("Original bone retained"), J != INDEX_NONE)) return false;
		TestTrue(TEXT("Original arm proportions and rest anchors"), Fixed->GetRefSkeleton().GetRefBonePose()[I].Equals(Original->GetRefSkeleton().GetRefBonePose()[J], .001f));
	}
	TestEqual(TEXT("Two existing material slots only"), Fixed->GetMaterials().Num(), 2);
	for (const FSkeletalMaterial& Slot : Fixed->GetMaterials())
	{
		const FSkeletalMaterial* Old = Original->GetMaterials().FindByPredicate([&](const FSkeletalMaterial& M) { return M.MaterialSlotName == Slot.MaterialSlotName; });
		TestTrue(TEXT("Existing skin and red cloth parents unchanged"), Old && Old->MaterialInterface == Slot.MaterialInterface);
		TestTrue(TEXT("Opaque Android material path"), Slot.MaterialInterface && Slot.MaterialInterface->GetBlendMode() == BLEND_Opaque);
	}
	const auto* Render = Fixed->GetResourceForRendering();
	const auto* OldRender = Original->GetResourceForRendering();
	if (!TestTrue(TEXT("Both authored LODs available"), Render && OldRender && Render->LODRenderData.Num() == 2 && OldRender->LODRenderData.Num() >= 2)) return false;
	for (int32 L = 0; L < 2; ++L)
	{
		uint32 Triangles = 0, OldTriangles = 0;
		for (const auto& S : Render->LODRenderData[L].RenderSections) Triangles += S.NumTriangles;
		for (const auto& S : OldRender->LODRenderData[L].RenderSections) OldTriangles += S.NumTriangles;
		TestEqual(TEXT("No extra material sections"), Render->LODRenderData[L].RenderSections.Num(), 2);
		TestTrue(TEXT("Hidden under-sleeve skin eliminated at both LODs"), Triangles > 2500 && Triangles < OldTriangles);
		TestTrue(TEXT("Existing LOD transition threshold preserved"), FMath::IsNearlyEqual(Fixed->GetLODInfo(L)->ScreenSize.Default, Original->GetLODInfo(L)->ScreenSize.Default));
		AddInfo(FString::Printf(TEXT("Owner sleeve LOD%d triangles %u (original %u), screen size %.3f"), L, Triangles, OldTriangles, Fixed->GetLODInfo(L)->ScreenSize.Default));
	}
	for (const TCHAR* Name : {TEXT("Shuffle"), TEXT("PlayDomino")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_%s.A_V2_%s"), Name, Name);
		auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		if (!TestNotNull(TEXT("Approved interaction clip preserved"), Clip)) return false;
		TestEqual(TEXT("Approved clips require no retargeting"), Clip->GetSkeleton(), Fixed->GetSkeleton());
	}
	return true;
}
#endif
