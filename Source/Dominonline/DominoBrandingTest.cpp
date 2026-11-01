#include "DominoBranding.h"
#include "DominoText.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandFadeTest,"Dominonline.Branding.FadeLifecycle",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandFadeTest::RunTest(const FString&)
{
    FDominoBrandFade Fade;Fade.Begin(10);
    TestEqual(TEXT("Fade begins transparent"),Fade.Opacity(10),0.f);
    TestTrue(TEXT("Fade in is smooth"),Fade.Opacity(10.06)>0 && Fade.Opacity(10.06)<1);
    TestEqual(TEXT("Pending destination stays covered indefinitely"),Fade.Opacity(600),1.f);
    TestFalse(TEXT("A timer alone never dismisses an unready destination"),Fade.Finished(600));
    Fade.DestinationReady(600);TestEqual(TEXT("Ready starts from opaque hold"),Fade.Opacity(600),1.f);
    TestTrue(TEXT("Fade out is smooth"),Fade.Opacity(600.09)>0 && Fade.Opacity(600.09)<1);
    TestTrue(TEXT("Ready destination completes promptly"),Fade.Finished(600.2));
    Fade.Begin(700);TestFalse(TEXT("New transition does not inherit the previous ready signal"),Fade.Finished(700.3));
    Fade.DestinationReady(700);TestTrue(TEXT("Instant readiness still permits the short fade-in"),Fade.Opacity(700.06)>0 && Fade.Opacity(700.06)<1);
    Fade.Cancel();TestFalse(TEXT("Failure/cancel releases input blocker"),Fade.Active);TestEqual(TEXT("Cancelled overlay is invisible"),Fade.Opacity(800),0.f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBrandAssetTest,"Dominonline.Branding.AssetAndLocalization",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBrandAssetTest::RunTest(const FString&)
{
    auto* Logo=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Branding/T_Official_Dominonline.T_Official_Dominonline"));
    if(!TestNotNull(TEXT("Exact supplied official logo derivative exists"),Logo))return false;
#if WITH_EDITORONLY_DATA
    TestEqual(TEXT("Logo is square and maintains supplied proportions"),Logo->Source.GetSizeX(),Logo->Source.GetSizeY());
    TestEqual(TEXT("Optimized UI source size (also valid under NullRHI)"),int32(Logo->Source.GetSizeX()),1024);
    TestFalse(TEXT("Logo alpha is not stripped"),bool(Logo->CompressionNoAlpha));
#else
    if(Logo->GetSizeX()>0)TestEqual(TEXT("Runtime logo preserves aspect ratio"),Logo->GetSizeX(),Logo->GetSizeY());
#endif
    TestEqual(TEXT("UI texture group"),int32(Logo->LODGroup),int32(TEXTUREGROUP_UI));
    TestEqual(TEXT("Bilinear UI filtering"),int32(Logo->Filter),int32(TF_Bilinear));
    for(const auto* Caption:{TEXT("Loading…"),TEXT("Opening your table…"),TEXT("Returning to main menu…"),TEXT("Cancel loading and return to menu")})
        TestTrue(TEXT("Transition captions use bilingual catalogue"),DominoText::HasTranslation(Caption));
    return true;
}
#endif
